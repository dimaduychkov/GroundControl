import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: startPage
    allowedOrientations: Orientation.All

    property var appWindowRef: null
    property string transientMessage: ""
    property color transientMessageColor: "#323232"

    property string lanHost: "192.168.1.105"
    property int lanRemotePort: 14551
    property int lanLocalPort: 14550

    function showTransientMessage(message, isError) {
        transientMessage = message
        transientMessageColor = isError ? "#b00020" : "#323232"
        transientMessageTimer.restart()
    }

    Connections {
        target: linkManager
        onLastErrorChanged: showTransientMessage(message, true)
        onInfoMessage: showTransientMessage(message, false)
    }

    Rectangle {
        id: transientMessageBox
        visible: transientMessage !== ""
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.paddingLarge
        width: Math.min(parent.width * 0.8, transientMessageText.paintedWidth + Theme.paddingLarge * 2)
        height: transientMessageText.paintedHeight + Theme.paddingMedium * 2
        radius: 12
        color: transientMessageColor
        opacity: visible ? 0.92 : 0.0
        z: 100

        Text {
            id: transientMessageText
            anchors.centerIn: parent
            width: parent.width - Theme.paddingLarge * 2
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
            color: "white"
            text: transientMessage
            font.pixelSize: Theme.fontSizeSmall
        }
    }

    Timer {
        id: transientMessageTimer
        interval: 3000
        repeat: false
        onTriggered: transientMessage = ""
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: col.height + Theme.paddingLarge

        Column {
            id: col
            width: parent.width
            spacing: Theme.paddingLarge
            anchors.top: parent.top
            anchors.topMargin: Theme.paddingLarge

            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "GroundControl"
                font.pixelSize: Theme.fontSizeExtraLarge
            }

            Column {
                width: parent.width
                spacing: Theme.paddingMedium

                TextField { width: parent.width; label: "IP дрона"; text: lanHost; onTextChanged: lanHost = text }
                TextField { width: parent.width; label: "Порт дрона"; text: String(lanRemotePort); inputMethodHints: Qt.ImhDigitsOnly; onTextChanged: lanRemotePort = parseInt(text) }
                TextField { width: parent.width; label: "Локальный порт (слушать)"; text: String(lanLocalPort); inputMethodHints: Qt.ImhDigitsOnly; onTextChanged: lanLocalPort = parseInt(text) }
            }

            Row {
                width: parent.width
                spacing: Theme.paddingLarge

                Button {
                    text: linkManager.connected ? "Отключить дрон" : "Подключить дрон"
                    onClicked: {
                        if (linkManager.connected)
                            linkManager.disconnectLink()
                        else
                            linkManager.connectUdp(lanHost, lanRemotePort, lanLocalPort)
                    }
                }

                Button {
                    text: "О приложении"
                    onClicked: pageStack.push(Qt.resolvedUrl("AboutPage.qml"))
                }

                Button {
                    text: "Перейти к карте"
                    onClicked: {
                        var p = { connectionMode: 0 }
                        p.host = lanHost
                        p.remotePort = lanRemotePort
                        p.localPort = lanLocalPort
                        if (appWindowRef)
                            appWindowRef.openMainPage(p)
                        else
                            pageStack.push(Qt.resolvedUrl("MainPage.qml"), p)
                    }
                }
            }
        }
    }
}
