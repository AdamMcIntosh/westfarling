import QtQuick
import Quickshell.Io
import qs.Commons

Item {
    id: root
    property var shell: null
    property var manifest: null

    IpcHandler {
        target: "westfarthing.firefly"
        function open(): void {
            if (!root.shell) return
            const library = root.shell.appLibrary
            if (library) library.closeLaunchFeedback(library.launchSerial)
            const dock = root.shell.serviceFor("omarchy.dock")
            if (dock) {
                const launches = Object.assign({}, dock.launches)
                delete launches["westfarthing-ost-in-edhil"]
                dock.launches = launches
            }
            Util.execArgv(["omarchy-shell", "omarchy.dock", "apps"])
        }
    }
}
