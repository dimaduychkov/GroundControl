import QtQuick 2.0
import Sailfish.Silica 1.0
import "pages"


ApplicationWindow {
    id: appWindow
    objectName: "applicationWindow"

    property var mainPageInstance: null

    function openMainPage(params) {
        if (!mainPageInstance) {
            var component = Qt.createComponent(Qt.resolvedUrl("pages/MainPage.qml"))
            if (component.status !== Component.Ready) {
                console.log("Failed to create MainPage:", component.errorString())
                return
            }

            mainPageInstance = component.createObject(appWindow, params || {})
            if (!mainPageInstance) {
                console.log("Failed to instantiate MainPage")
                return
            }
        } else if (params) {
            if (params.connectionMode !== undefined)
                mainPageInstance.connectionMode = params.connectionMode
            if (params.host !== undefined)
                mainPageInstance.host = params.host
            if (params.remotePort !== undefined)
                mainPageInstance.remotePort = params.remotePort
            if (params.localPort !== undefined)
                mainPageInstance.localPort = params.localPort
        }

        if (pageStack.currentPage !== mainPageInstance)
            pageStack.push(mainPageInstance)
    }

    initialPage: Component {
        StartPage {
            appWindowRef: appWindow
        }
    }
    cover: Qt.resolvedUrl("cover/DefaultCoverPage.qml")
    allowedOrientations: Qt.LandscapeOrientation
}
