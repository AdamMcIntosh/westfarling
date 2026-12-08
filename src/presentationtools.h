#pragma once
#include "croppreview.h"
#include <QColor>
#include <QImage>
#include <QMutex>
#include <QPointF>
#include <QQuickImageProvider>
#include <QVector>

struct PresentationStroke {
  QString tool;
  QColor color;
  int width = 6;
  QVector<QPointF> points;
};

class PresentationTools;

class PresentationInkProvider : public QQuickImageProvider {
public:
  explicit PresentationInkProvider(PresentationTools *tools)
      : QQuickImageProvider(Image), m_tools(tools) {}
  QImage requestImage(const QString &, QSize *size,
                      const QSize &requested) override;

private:
  PresentationTools *m_tools;
};

class PresentationTools : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool live READ live NOTIFY changed)
  Q_PROPERTY(bool starting READ starting NOTIFY changed)
  Q_PROPERTY(QString message READ message NOTIFY changed)
  Q_PROPERTY(QString source READ source NOTIFY changed)
  Q_PROPERTY(QString overlaySource READ overlaySource NOTIFY annotationsChanged)
  Q_PROPERTY(int imageWidth READ imageWidth NOTIFY changed)
  Q_PROPERTY(int imageHeight READ imageHeight NOTIFY changed)
  Q_PROPERTY(QString tool READ tool WRITE setTool NOTIFY toolChanged)
  Q_PROPERTY(QString color READ color WRITE setColor NOTIFY toolChanged)
  Q_PROPERTY(int strokeWidth READ strokeWidth WRITE setStrokeWidth NOTIFY
                 toolChanged)
  Q_PROPERTY(int strokeCount READ strokeCount NOTIFY annotationsChanged)
  Q_PROPERTY(bool canUndo READ canUndo NOTIFY annotationsChanged)
  Q_PROPERTY(bool canRedo READ canRedo NOTIFY annotationsChanged)
  Q_PROPERTY(bool hasAnnotations READ hasAnnotations NOTIFY annotationsChanged)
public:
  static constexpr int MaxPointsPerStroke = 4096;
  static constexpr int MaxStrokes = 500;

  explicit PresentationTools(QObject *parent = nullptr);
  ~PresentationTools() override;

  bool live() const { return m_capture.live(); }
  bool starting() const { return m_capture.starting(); }
  QString message() const { return m_capture.message(); }
  QString source() const { return m_capture.source(); }
  QString overlaySource() const;
  int imageWidth() const { return m_capture.imageWidth(); }
  int imageHeight() const { return m_capture.imageHeight(); }

  QString tool() const { return m_tool; }
  void setTool(const QString &tool);
  QString color() const { return m_color; }
  void setColor(const QString &color);
  int strokeWidth() const { return m_strokeWidth; }
  void setStrokeWidth(int width);

  int strokeCount() const;
  bool canUndo() const;
  bool canRedo() const;
  bool hasAnnotations() const;

  CropPreview *capture() { return &m_capture; }
  ScreenRuler *loader() { return m_capture.loader(); }
  std::shared_ptr<RulerImage> fullData() const { return m_capture.fullData(); }

  void acceptImage(const QImage &image) { m_capture.acceptImage(image); }
  void reportError(const QString &message) { m_capture.reportError(message); }

  QImage overlayImage() const;
  QImage renderAnnotatedImage() const;
  static void paintStroke(QPainter &painter, const PresentationStroke &stroke);

  Q_INVOKABLE void start() { m_capture.start(); }
  Q_INVOKABLE void freeze() { m_capture.freeze(); }
  Q_INVOKABLE void stop();

  Q_INVOKABLE void beginStroke(double x, double y);
  Q_INVOKABLE void updateStroke(double x, double y);
  Q_INVOKABLE void finishStroke(double x, double y);
  Q_INVOKABLE void cancelStroke();
  Q_INVOKABLE void undo();
  Q_INVOKABLE void redo();
  Q_INVOKABLE void clearAnnotations();

signals:
  void changed();
  void toolChanged();
  void annotationsChanged();

private:
  friend class PresentationTests;
  QPointF clampPoint(double x, double y) const;
  void resetAnnotations();
  void rebuildCommittedLocked();

  CropPreview m_capture;
  mutable QMutex m_inkMutex;
  QImage m_committedInk;
  QVector<PresentationStroke> m_strokes;
  QVector<PresentationStroke> m_redo;
  PresentationStroke m_activeStroke;
  bool m_drawing = false;
  quint64 m_annotationRevision = 0;

  QString m_tool = "pen";
  QString m_color = "#ef4444";
  int m_strokeWidth = 6;
};
