import QtQuick
import Quickshell.Io
import qs.Commons

Item {
    id: root
    property var shell: null
    property var manifest: null

    Process {
        id: clearLaunchProc
        command: ["omarchy-shell", "westfarthing.bar", "clearLaunch"]
        onExited: function(exitCode) {
            if (exitCode !== 0) osdFallback.restart()
        }
    }

    Timer {
        id: osdFallback
        interval: 2050
        repeat: false
        onTriggered: Util.execArgv(["omarchy-shell", "-q", "osd", "close"])
    }

    ShellIpc {
        target: "westfarthing.firefly"
        function open(): void {
            if (root.shell) {
                const library = root.shell.appLibrary
                if (library && typeof library.closeLaunchFeedback === "function") {
                    library.closeLaunchFeedback(library.launchSerial)
                }
                const dock = typeof root.shell.serviceFor === "function"
                    ? root.shell.serviceFor("omarchy.dock")
                    : null
                if (dock && dock.launches) {
                    const launches = Object.assign({}, dock.launches)
                    delete launches["westfarthing-ost-in-edhil"]
                    dock.launches = launches
                }
            }
            // Pulse activePopout via westfarthing.bar (when present on the bar) so
            // AppLibrary and Dock cancel their 2s/15s launch OSD and pulsing dot
            // immediately; otherwise fall back to closing the 2s OSD toast.
            osdFallback.stop()
            if (!clearLaunchProc.running) clearLaunchProc.running = true
            Util.execArgv(["omarchy-shell", "omarchy.dock", "apps"])
        }
    }
}
