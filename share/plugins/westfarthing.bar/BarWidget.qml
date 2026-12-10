import QtQuick
import Quickshell.Io
import qs.Commons
import qs.Commons as Commons
import qs.Ui
import "BarModel.js" as BarModel

BarWidget {
  id: root
  moduleName: "westfarthing.bar"
  implicitWidth: button.implicitWidth
  implicitHeight: button.implicitHeight

  property bool popupOpen: false
  property bool owlRequested: false
  property bool owlStarting: false
  property bool owlActive: false
  property bool stoppingIntentionally: false
  property int owlDurationSeconds: 0
  property double owlEndsAtMs: 0
  property int owlRemainingMinutes: 0
  property string owlError: ""
  property string selectedCategory: "clipboard"
  property bool suiteInstalled: true
  property bool suiteChecked: false
  property string westfarthingBin: ""

  readonly property string owlGlyph: "\u{F03D2}"
  readonly property string searchGlyph: "\u{F0349}"
  readonly property string helperPath: Qt.resolvedUrl("inhibit.py").toString().replace(/^file:\/\//, "")
  readonly property string installerPath: Qt.resolvedUrl("install-suite.sh").toString().replace(/^file:\/\//, "")
  readonly property string barText: {
    if (root.owlActive && !root.vertical && root.owlRemainingMinutes > 0)
      return root.owlGlyph + " " + Commons.I18n.formatNumber(root.owlRemainingMinutes) + "m"
    return root.owlGlyph
  }
  readonly property string statusLine: {
    if (root.owlStarting)
      return strings.t("owl.starting")
    if (root.owlActive) {
      if (root.owlEndsAtMs > 0) {
        const endStr = new Date(root.owlEndsAtMs).toLocaleTimeString(
          Qt.locale(Commons.I18n.formatLocale), Locale.ShortFormat)
        return strings.t("owl.activeUntil").arg(endStr)
      }
      return strings.t("owl.activeIndefinite")
    }
    return strings.t("owl.off")
  }
  readonly property string barTooltip: {
    var base = strings.t("title") + " — " + root.statusLine
    if (root.owlError !== "")
      base += " (" + root.owlError + ")"
    return BarModel.plain(base)
  }

  Commons.Translations {
    id: strings
    directory: Qt.resolvedUrl("i18n")
  }

  QtObject {
    id: launchClearToken
  }

  Commons.ShellIpc {
    target: "westfarthing.bar"
    function clearLaunch(): void {
      if (!root.bar || root.popupOpen) return
      root.bar.requestPopout(launchClearToken)
      Qt.callLater(function() {
        if (root.bar && root.bar.activePopout === launchClearToken)
          root.bar.releasePopout(launchClearToken)
      })
    }
  }

  onPopupOpenChanged: {
    if (root.popupOpen && !suiteProbe.running)
      suiteProbe.running = true
  }

  function close() {
    root.popupOpen = false
  }

  function installSuite() {
    root.close()
    Util.execArgv([
      "omarchy-launch-tui",
      "--title=Westfarthing Setup",
      "/bin/bash",
      root.installerPath
    ])
  }

  function startOwl(seconds) {
    if (seconds < 0 || seconds > 86400) return
    root.owlError = ""
    root.stoppingIntentionally = false
    root.owlDurationSeconds = seconds
    if (seconds > 0) {
      root.owlEndsAtMs = Date.now() + seconds * 1000
      root.owlRemainingMinutes = BarModel.remainingMinutes(Date.now(), root.owlEndsAtMs)
    } else {
      root.owlEndsAtMs = 0
      root.owlRemainingMinutes = 0
    }
    if (root.owlRequested && inhibitorProcess.running) {
      root.owlStarting = false
      root.owlActive = true
      return
    }
    root.owlStarting = true
    root.owlActive = false
    root.owlRequested = true
  }

  function stopOwl() {
    root.stoppingIntentionally = true
    root.owlRequested = false
    root.owlStarting = false
    root.owlActive = false
    root.owlDurationSeconds = 0
    root.owlEndsAtMs = 0
    root.owlRemainingMinutes = 0
  }

  function launchTool(tool) {
    if (!tool || !Array.isArray(tool.argv) || tool.argv.length === 0) return
    if (!root.suiteInstalled) {
      root.installSuite()
      return
    }
    var cmd = tool.argv.slice()
    if (cmd[0] === "westfarthing" && root.westfarthingBin !== "")
      cmd[0] = root.westfarthingBin
    root.close()
    Util.execArgv(cmd)
  }

  function handleHelperLine(line) {
    var data = null
    try {
      data = JSON.parse(String(line || ""))
    } catch (e) {
      return
    }
    if (!data || typeof data !== "object") return
    if (data.status === "active") {
      root.owlStarting = false
      root.owlActive = true
      if (root.owlEndsAtMs > 0)
        root.owlRemainingMinutes = BarModel.remainingMinutes(Date.now(), root.owlEndsAtMs)
    } else if (data.status === "restarted") {
      root.stoppingIntentionally = true
      root.owlRequested = false
      root.owlStarting = false
      root.owlActive = false
      root.owlEndsAtMs = 0
      root.owlRemainingMinutes = 0
      root.owlError = strings.t("owl.restarted")
    } else if (data.status === "error") {
      const detail = BarModel.plain(data.message || "")
      root.stoppingIntentionally = true
      root.owlRequested = false
      root.owlStarting = false
      root.owlActive = false
      root.owlEndsAtMs = 0
      root.owlRemainingMinutes = 0
      root.owlError = strings.t("owl.error").arg(detail !== "" ? detail : "D-Bus")
    }
  }

  // Runs only while a timed Owl session is actively counting down.
  Timer {
    id: countdownTimer
    interval: 1000
    repeat: true
    running: root.owlActive && root.owlEndsAtMs > 0
    onTriggered: {
      var now = Date.now()
      if (now >= root.owlEndsAtMs) {
        root.stopOwl()
      } else {
        root.owlRemainingMinutes = BarModel.remainingMinutes(now, root.owlEndsAtMs)
      }
    }
  }

  // Runs only while Owl is requested; idle widget starts zero processes.
  Process {
    id: inhibitorProcess
    command: ["/usr/bin/python3", root.helperPath]
    stdinEnabled: true
    running: root.owlRequested
    stdout: SplitParser {
      onRead: function(line) { root.handleHelperLine(line) }
    }
    onExited: function(exitCode) {
      var intentional = root.stoppingIntentionally
      root.stoppingIntentionally = false
      root.owlRequested = false
      root.owlStarting = false
      root.owlActive = false
      root.owlEndsAtMs = 0
      root.owlRemainingMinutes = 0
      if (!intentional && exitCode !== 0 && root.owlError === "")
        root.owlError = strings.t("owl.restarted")
    }
  }

  // One-shot check run only when the popup opens; zero idle processes.
  Process {
    id: suiteProbe
    command: [
      "/usr/bin/python3",
      "-c",
      "import os, shutil; p = os.environ.get('PATH', '') + ':' + os.path.expanduser('~/.local/bin'); print(shutil.which('westfarthing', path=p) or 'MISSING')"
    ]
    running: false
    stdout: SplitParser {
      onRead: function(line) {
        var found = String(line || "").trim()
        if (found !== "" && found !== "MISSING") {
          root.westfarthingBin = found
          root.suiteInstalled = true
        } else {
          root.westfarthingBin = ""
          root.suiteInstalled = false
        }
        root.suiteChecked = true
      }
    }
  }

  WidgetButton {
    id: button
    anchors.fill: parent
    bar: root.bar
    text: root.barText
    active: root.owlActive
    tooltipText: root.barTooltip
    onPressed: function(mouseButton) {
      if (mouseButton === Qt.RightButton) {
        if (root.owlActive || root.owlStarting) root.stopOwl()
        else root.startOwl(0)
      } else if (mouseButton === Qt.LeftButton) {
        root.popupOpen = !root.popupOpen
      }
    }
  }

  PopupCard {
    id: popup
    anchorItem: root
    bar: root.bar
    owner: root
    open: root.popupOpen
    contentWidth: popup.fittedContentWidth(Style.space(356))
    contentHeight: popup.fittedContentHeight(cardColumn.implicitHeight)

    Column {
      id: cardColumn
      width: parent.width
      spacing: Style.space(10)

      // Header row: Westfarthing title + Magpie command palette button
      Item {
        width: parent.width
        height: Math.max(headerTitle.implicitHeight, paletteBtn.implicitHeight)

        Row {
          anchors.left: parent.left
          anchors.verticalCenter: parent.verticalCenter
          spacing: Style.space(6)

          Text {
            textFormat: Text.PlainText
            text: root.owlGlyph
            color: root.owlActive ? Commons.Color.accent : Commons.Color.popups.text
            font.family: Style.font.family
            font.pixelSize: Style.font.subtitle
            anchors.verticalCenter: parent.verticalCenter
          }

          Text {
            id: headerTitle
            textFormat: Text.PlainText
            text: strings.t("title")
            color: Commons.Color.popups.text
            font.family: Style.font.family
            font.pixelSize: Style.font.subtitle
            font.bold: true
            anchors.verticalCenter: parent.verticalCenter
          }
        }

        Button {
          id: paletteBtn
          visible: root.suiteInstalled
          anchors.right: parent.right
          anchors.verticalCenter: parent.verticalCenter
          bordered: true
          iconText: root.searchGlyph
          text: BarModel.plain(strings.t("action.palette"))
          tooltipText: BarModel.plain(strings.t("tool.command-palette"))
          onClicked: root.launchTool({ argv: ["westfarthing", "--palette"] })
        }
      }

      // Owl — Keep Awake control card
      Rectangle {
        width: parent.width
        height: owlCol.implicitHeight + Style.space(16)
        radius: Style.cornerRadius
        color: Util.alpha(Commons.Color.popups.text, 0.05)
        border.width: 1
        border.color: root.owlActive
          ? Util.alpha(Commons.Color.accent, 0.45)
          : Util.alpha(Commons.Color.popups.text, 0.1)

        Column {
          id: owlCol
          x: Style.space(10)
          y: Style.space(8)
          width: parent.width - Style.space(20)
          spacing: Style.space(8)

          Row {
            width: parent.width
            spacing: Style.space(6)

            Rectangle {
              width: Style.space(8)
              height: Style.space(8)
              radius: width / 2
              anchors.verticalCenter: parent.verticalCenter
              color: root.owlError !== ""
                ? Commons.Color.urgent
                : (root.owlActive ? Commons.Color.accent : Util.alpha(Commons.Color.popups.text, 0.35))
            }

            Text {
              width: parent.width - Style.space(14)
              textFormat: Text.PlainText
              text: root.statusLine
              color: Commons.Color.popups.text
              font.family: Style.font.family
              font.pixelSize: Style.font.body
              elide: Text.ElideRight
            }
          }

          Text {
            visible: root.owlError !== ""
            width: parent.width
            textFormat: Text.PlainText
            text: root.owlError
            color: Commons.Color.urgent
            font.family: Style.font.family
            font.pixelSize: Style.font.caption || Math.max(11, Style.font.body - 2)
            wrapMode: Text.WordWrap
          }

          Row {
            spacing: Style.space(6)

            Repeater {
              model: [
                { secs: 1800, key: "owl.30m" },
                { secs: 3600, key: "owl.1h" },
                { secs: 7200, key: "owl.2h" },
                { secs: 0, key: "owl.indefinite" }
              ]

              delegate: Button {
                required property var modelData
                bordered: true
                selected: (root.owlActive || root.owlStarting) && root.owlDurationSeconds === modelData.secs
                text: BarModel.plain(strings.t(modelData.key))
                onClicked: root.startOwl(modelData.secs)
              }
            }

            Button {
              visible: root.owlActive || root.owlStarting
              bordered: true
              text: BarModel.plain(strings.t("owl.stop"))
              onClicked: root.stopOwl()
            }
          }
        }
      }

      // Guided one-click installer shown when westfarthing.bar was installed standalone
      Rectangle {
        visible: !root.suiteInstalled
        width: parent.width
        height: installCol.implicitHeight + Style.space(20)
        radius: Style.cornerRadius
        color: Util.alpha(Commons.Color.popups.text, 0.05)
        border.width: 1
        border.color: Util.alpha(Commons.Color.accent, 0.35)

        Column {
          id: installCol
          x: Style.space(10)
          y: Style.space(10)
          width: parent.width - Style.space(20)
          spacing: Style.space(8)

          Text {
            width: parent.width
            textFormat: Text.PlainText
            text: strings.t("suite.title")
            color: Commons.Color.popups.text
            font.family: Style.font.family
            font.pixelSize: Style.font.body
            font.bold: true
            wrapMode: Text.WordWrap
          }

          Text {
            width: parent.width
            textFormat: Text.PlainText
            text: strings.t("suite.missing")
            color: Util.alpha(Commons.Color.popups.text, 0.8)
            font.family: Style.font.family
            font.pixelSize: Style.font.caption || Math.max(11, Style.font.body - 2)
            wrapMode: Text.WordWrap
          }

          Button {
            bordered: true
            selected: true
            text: BarModel.plain(strings.t("suite.install"))
            onClicked: root.installSuite()
          }
        }
      }

      // 6-category 2x3 studio pill selector
      Grid {
        id: categoryGrid
        visible: root.suiteInstalled
        width: parent.width
        columns: 3
        columnSpacing: Style.space(6)
        rowSpacing: Style.space(6)

        readonly property real cellWidth: Math.floor((width - columnSpacing * 2) / 3)

        Repeater {
          model: BarModel.categories()

          delegate: Button {
            required property var modelData
            width: categoryGrid.cellWidth
            bordered: true
            selected: root.selectedCategory === modelData.id
            text: BarModel.plain(strings.t(modelData.key))
            onClicked: root.selectedCategory = modelData.id
          }
        }
      }

      // Active category tools list
      Column {
        visible: root.suiteInstalled
        width: parent.width
        spacing: Style.space(2)

        Repeater {
          model: BarModel.toolsForCategory(root.selectedCategory)

          delegate: PopupMenuRow {
            required property var modelData
            text: BarModel.plain(modelData.animal + " — " + strings.t(modelData.key))
            onTriggered: root.launchTool(modelData)
          }
        }
      }
    }
  }
}
