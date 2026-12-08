#include "presentationtools.h"
#include <QLineF>
#include <QMutexLocker>
#include <QPainter>
#include <QPainterPath>
#include <cmath>

QImage PresentationInkProvider::requestImage(const QString &, QSize *size,
                                             const QSize &requested) {
  const QImage image = m_tools ? m_tools->overlayImage() : QImage();
  if (size)
    *size = image.size();
  return requested.isValid() && !image.isNull()
             ? image.scaled(requested, Qt::KeepAspectRatio,
                            Qt::FastTransformation)
             : image;
}

PresentationTools::PresentationTools(QObject *parent)
    : QObject(parent),
      m_capture(this, "dragonfly", CropPreview::Role::Presentation) {
  connect(&m_capture, &CropPreview::changed, this, &PresentationTools::changed);
  connect(&m_capture, &CropPreview::imageAccepted, this,
          [this](const QSize &previous, const QSize &current, bool fromLoader) {
            if (fromLoader || previous != current)
              resetAnnotations();
          });
  connect(&m_capture, &CropPreview::captureCleared, this,
          &PresentationTools::resetAnnotations);
}

PresentationTools::~PresentationTools() { stop(); }

QString PresentationTools::overlaySource() const {
  QMutexLocker lock(&m_inkMutex);
  if ((m_strokes.isEmpty() && !m_drawing) || m_capture.imageWidth() <= 0 ||
      m_capture.imageHeight() <= 0)
    return {};
  return QString("image://dragonfly-ink/%1").arg(m_annotationRevision);
}

void PresentationTools::setTool(const QString &tool) {
  static const QStringList allowed{"pen",  "highlighter", "arrow",
                                   "line", "rectangle",   "pan"};
  if (!allowed.contains(tool) || m_tool == tool)
    return;
  cancelStroke();
  m_tool = tool;
  emit toolChanged();
}

void PresentationTools::setColor(const QString &color) {
  const QColor parsed(color);
  if (!parsed.isValid())
    return;
  const QString normalized = parsed.name(QColor::HexRgb);
  if (m_color == normalized)
    return;
  m_color = normalized;
  emit toolChanged();
}

void PresentationTools::setStrokeWidth(int width) {
  const int bounded = qBound(1, width, 32);
  if (m_strokeWidth == bounded)
    return;
  m_strokeWidth = bounded;
  emit toolChanged();
}

int PresentationTools::strokeCount() const {
  QMutexLocker lock(&m_inkMutex);
  return m_strokes.size();
}

bool PresentationTools::canUndo() const {
  QMutexLocker lock(&m_inkMutex);
  return !m_strokes.isEmpty();
}

bool PresentationTools::canRedo() const {
  QMutexLocker lock(&m_inkMutex);
  return !m_redo.isEmpty();
}

bool PresentationTools::hasAnnotations() const {
  QMutexLocker lock(&m_inkMutex);
  return !m_strokes.isEmpty() || m_drawing;
}

QPointF PresentationTools::clampPoint(double x, double y) const {
  return {qBound(0.0, x, double(m_capture.imageWidth())),
          qBound(0.0, y, double(m_capture.imageHeight()))};
}

void PresentationTools::paintStroke(QPainter &painter,
                                    const PresentationStroke &stroke) {
  if (stroke.points.isEmpty())
    return;
  painter.save();
  painter.setRenderHint(QPainter::Antialiasing, true);

  if (stroke.tool == "pen" || stroke.tool == "highlighter") {
    QColor ink = stroke.color;
    const double penWidth =
        stroke.tool == "highlighter" ? stroke.width * 3.0 : stroke.width;
    if (stroke.tool == "highlighter")
      ink.setAlpha(96);
    painter.setPen(
        QPen(ink, penWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    if (stroke.points.size() == 1) {
      painter.setPen(Qt::NoPen);
      painter.setBrush(ink);
      painter.drawEllipse(stroke.points.first(), penWidth / 2.0,
                          penWidth / 2.0);
    } else {
      QPainterPath path(stroke.points.first());
      for (int i = 1; i < stroke.points.size(); ++i)
        path.lineTo(stroke.points[i]);
      painter.drawPath(path);
    }
    painter.restore();
    return;
  }

  const QPointF p0 = stroke.points.first();
  const QPointF p1 = stroke.points.last();
  painter.setPen(QPen(stroke.color, stroke.width, Qt::SolidLine, Qt::RoundCap,
                      Qt::RoundJoin));
  painter.setBrush(Qt::NoBrush);

  if (stroke.tool == "line") {
    painter.drawLine(p0, p1);
  } else if (stroke.tool == "arrow") {
    painter.drawLine(p0, p1);
    if (QLineF(p0, p1).length() >= 1.0) {
      const double headLen = std::max(14.0, stroke.width * 3.2);
      const double angle = std::atan2(p1.y() - p0.y(), p1.x() - p0.x());
      const double spread = 0.52;
      const QPointF w1(p1.x() - headLen * std::cos(angle - spread),
                       p1.y() - headLen * std::sin(angle - spread));
      const QPointF w2(p1.x() - headLen * std::cos(angle + spread),
                       p1.y() - headLen * std::sin(angle + spread));
      painter.drawLine(p1, w1);
      painter.drawLine(p1, w2);
    }
  } else if (stroke.tool == "rectangle") {
    painter.drawRect(QRectF(p0, p1).normalized());
  }
  painter.restore();
}

void PresentationTools::rebuildCommittedLocked() {
  const QSize size(m_capture.imageWidth(), m_capture.imageHeight());
  if (size.isEmpty() || m_strokes.isEmpty()) {
    m_committedInk = {};
    return;
  }
  m_committedInk = QImage(size, QImage::Format_ARGB32_Premultiplied);
  m_committedInk.fill(Qt::transparent);
  QPainter painter(&m_committedInk);
  for (const auto &stroke : m_strokes)
    paintStroke(painter, stroke);
}

QImage PresentationTools::overlayImage() const {
  const QSize size(m_capture.imageWidth(), m_capture.imageHeight());
  QMutexLocker lock(&m_inkMutex);
  if (size.isEmpty() || (m_strokes.isEmpty() && !m_drawing))
    return {};
  QImage result = m_committedInk.size() == size
                      ? m_committedInk.copy()
                      : QImage(size, QImage::Format_ARGB32_Premultiplied);
  if (m_committedInk.size() != size)
    result.fill(Qt::transparent);
  if (m_drawing) {
    QPainter painter(&result);
    paintStroke(painter, m_activeStroke);
  }
  return result;
}

QImage PresentationTools::renderAnnotatedImage() const {
  QImage base;
  {
    const auto data = m_capture.fullData();
    QMutexLocker lock(&data->mutex);
    base = data->image;
  }
  if (base.isNull())
    return {};
  QImage composed = base.convertToFormat(QImage::Format_ARGB32_Premultiplied);
  const QImage ink = overlayImage();
  if (!ink.isNull()) {
    QPainter painter(&composed);
    painter.drawImage(0, 0, ink);
  }
  return composed;
}

void PresentationTools::beginStroke(double x, double y) {
  if (m_tool == "pan" || m_capture.imageWidth() <= 0 ||
      m_capture.imageHeight() <= 0 || !std::isfinite(x) || !std::isfinite(y))
    return;
  const QPointF pt = clampPoint(x, y);
  {
    QMutexLocker lock(&m_inkMutex);
    m_activeStroke = PresentationStroke{m_tool, QColor(m_color), m_strokeWidth,
                                        QVector<QPointF>{pt}};
    m_drawing = true;
    ++m_annotationRevision;
  }
  emit annotationsChanged();
}

void PresentationTools::updateStroke(double x, double y) {
  if (!std::isfinite(x) || !std::isfinite(y) || m_capture.imageWidth() <= 0 ||
      m_capture.imageHeight() <= 0)
    return;
  const QPointF pt = clampPoint(x, y);
  {
    QMutexLocker lock(&m_inkMutex);
    if (!m_drawing || m_activeStroke.points.isEmpty())
      return;
    if (m_activeStroke.tool == "pen" || m_activeStroke.tool == "highlighter") {
      if (QLineF(m_activeStroke.points.last(), pt).length() < 0.5)
        return;
      if (m_activeStroke.points.size() < MaxPointsPerStroke)
        m_activeStroke.points.append(pt);
      else
        m_activeStroke.points.last() = pt;
    } else {
      if (m_activeStroke.points.size() == 1)
        m_activeStroke.points.append(pt);
      else
        m_activeStroke.points[1] = pt;
    }
    ++m_annotationRevision;
  }
  emit annotationsChanged();
}

void PresentationTools::finishStroke(double x, double y) {
  if (std::isfinite(x) && std::isfinite(y) && m_capture.imageWidth() > 0 &&
      m_capture.imageHeight() > 0) {
    const QPointF pt = clampPoint(x, y);
    QMutexLocker lock(&m_inkMutex);
    if (!m_drawing || m_activeStroke.points.isEmpty())
      return;
    if (m_activeStroke.tool == "pen" || m_activeStroke.tool == "highlighter") {
      if (QLineF(m_activeStroke.points.last(), pt).length() >= 0.5) {
        if (m_activeStroke.points.size() < MaxPointsPerStroke)
          m_activeStroke.points.append(pt);
        else
          m_activeStroke.points.last() = pt;
      }
    } else {
      if (m_activeStroke.points.size() == 1)
        m_activeStroke.points.append(pt);
      else
        m_activeStroke.points[1] = pt;
    }
    const bool keepShape =
        (m_activeStroke.tool == "pen" ||
         m_activeStroke.tool == "highlighter") ||
        (m_activeStroke.points.size() >= 2 &&
         QLineF(m_activeStroke.points.first(), m_activeStroke.points.last())
                 .length() >= 1.0);
    m_drawing = false;
    if (keepShape) {
      m_redo.clear();
      if (m_strokes.size() >= MaxStrokes) {
        m_strokes.removeFirst();
        rebuildCommittedLocked();
      }
      m_strokes.append(m_activeStroke);
      const QSize size(m_capture.imageWidth(), m_capture.imageHeight());
      if (m_committedInk.size() != size) {
        rebuildCommittedLocked();
      } else {
        QPainter painter(&m_committedInk);
        paintStroke(painter, m_activeStroke);
      }
    }
    m_activeStroke = {};
    ++m_annotationRevision;
  } else {
    cancelStroke();
    return;
  }
  emit annotationsChanged();
}

void PresentationTools::cancelStroke() {
  bool hadActive = false;
  {
    QMutexLocker lock(&m_inkMutex);
    if (m_drawing) {
      m_drawing = false;
      m_activeStroke = {};
      ++m_annotationRevision;
      hadActive = true;
    }
  }
  if (hadActive)
    emit annotationsChanged();
}

void PresentationTools::undo() {
  {
    QMutexLocker lock(&m_inkMutex);
    if (m_strokes.isEmpty())
      return;
    m_drawing = false;
    m_activeStroke = {};
    m_redo.append(m_strokes.takeLast());
    rebuildCommittedLocked();
    ++m_annotationRevision;
  }
  emit annotationsChanged();
}

void PresentationTools::redo() {
  {
    QMutexLocker lock(&m_inkMutex);
    if (m_redo.isEmpty())
      return;
    m_drawing = false;
    m_activeStroke = {};
    m_strokes.append(m_redo.takeLast());
    rebuildCommittedLocked();
    ++m_annotationRevision;
  }
  emit annotationsChanged();
}

void PresentationTools::clearAnnotations() {
  resetAnnotations();
}

void PresentationTools::resetAnnotations() {
  bool changedAny = false;
  {
    QMutexLocker lock(&m_inkMutex);
    if (!m_strokes.isEmpty() || !m_redo.isEmpty() || m_drawing ||
        !m_committedInk.isNull()) {
      m_strokes.clear();
      m_redo.clear();
      m_activeStroke = {};
      m_drawing = false;
      m_committedInk = {};
      ++m_annotationRevision;
      changedAny = true;
    }
  }
  if (changedAny)
    emit annotationsChanged();
}

void PresentationTools::stop() {
  resetAnnotations();
  m_capture.stop();
}
