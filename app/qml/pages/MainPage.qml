import QtQuick 2.0
import Sailfish.Silica 1.0
import QtPositioning 5.2
import QtMultimedia 5.6
import DroneVideo 1.0
import MfwMap 1.0

Page {
    id: mainPage
    objectName: "mainPage"
    allowedOrientations: Orientation.All

    property int connectionMode: 0
    property string host: ""
    property int remotePort: 14551
    property int localPort: 14550

    property bool videoIsMain: false
    property bool isConnected: linkManager.connected

    property real targetSpeed: 2.0
    property real targetAlt: 2.0

    property bool followDroneOnce: true

    property bool routeEditMode: false
    property var routePoints: (appState ? appState.routePoints : [])
    property int markerMenuIndex: -1
    property int movingMarkerIndex: -1

    property bool actionsMenuOpen: false
    property var routeScreenPoints: []
    property var droneScreenPoint: ({ x: -1000, y: -1000, valid: false })
    property int screenQueryRevision: 0
    property string transientMessage: ""
    property color transientMessageColor: "#323232"

    property bool saveRouteDialogOpen: false
    property bool loadRouteDialogOpen: false
    property string selectedRouteDirectory: ""
    property string selectedRouteFileName: "route.json"
    property string selectedRouteFilePath: ""
    property var routeDirectoryOptions: []
    property var routeFilesInSelectedDir: []

    property bool saveReportDialogOpen: false
    property string selectedReportDirectory: ""
    property string selectedReportFileName: "flight_report.txt"
    property var reportDirectoryOptions: []


    QtObject {
        id: pageController

        function handleMenuAction(action) {
            switch (action) {
            case "close":
                mainPage.actionsMenuOpen = false
                break
            case "toggleVideo":
                mainPage.videoIsMain = !mainPage.videoIsMain
                mainPage.actionsMenuOpen = false
                break
            case "toggleRoute":
                mainPage.routeEditMode = !mainPage.routeEditMode
                mainPage.movingMarkerIndex = -1
                mainPage.markerMenuIndex = -1
                mainPage.actionsMenuOpen = false
                break
            case "toggleConnection":
                if (linkManager.connected)
                    linkManager.disconnectLink()
                else if (mainPage.host !== "")
                    linkManager.connectUdp(mainPage.host, mainPage.remotePort, mainPage.localPort)
                mainPage.actionsMenuOpen = false
                break
            case "center":
                mainPage.centerOnDrone()
                mainPage.actionsMenuOpen = false
                break
            case "clear":
                mainPage.clearRoute()
                mainPage.actionsMenuOpen = false
                break
            case "sendRoute":
                linkManager.sendRoutePoints(mainPage.routePoints, mainPage.targetAlt)
                mainPage.actionsMenuOpen = false
                break
            case "saveRoute":
                mainPage.openSaveRouteDialog()
                break
            case "loadRoute":
                mainPage.openLoadRouteDialog()
                break
            case "takeoff":
                if (!mainPage.isConnected) {
                    mainPage.showTransientMessage("Сначала подключись к дрону", true)
                } else {
                    if (flightLogger.startFlight())
                        linkManager.sendTakeoff(mainPage.targetAlt)
                }
                mainPage.actionsMenuOpen = false
                break
            case "land":
                if (!mainPage.isConnected) {
                    mainPage.showTransientMessage("Нет связи с дроном", true)
                } else {
                    linkManager.sendLand()
                    flightLogger.finishFlight("Посадка")
                }
                mainPage.actionsMenuOpen = false
                break
            case "saveReport":
                mainPage.openSaveReportDialog()
                break
            case "altPlus":
                mainPage.targetAlt = Math.min(100.0, mainPage.targetAlt + 0.5)
                if (mainPage.isConnected)
                    linkManager.sendChangeAltitude(mainPage.targetAlt)
                break
            case "altMinus":
                mainPage.targetAlt = Math.max(0.5, mainPage.targetAlt - 0.5)
                if (mainPage.isConnected)
                    linkManager.sendChangeAltitude(mainPage.targetAlt)
                break
            case "speedPlus":
                mainPage.targetSpeed = Math.min(30.0, mainPage.targetSpeed + 0.5)
                if (mainPage.isConnected)
                    linkManager.sendChangeSpeed(mainPage.targetSpeed)
                break
            case "speedMinus":
                mainPage.targetSpeed = Math.max(0.0, mainPage.targetSpeed - 0.5)
                if (mainPage.isConnected)
                    linkManager.sendChangeSpeed(mainPage.targetSpeed)
                break
            }
        }
    }

    readonly property real defaultLat: 55.7558
    readonly property real defaultLon: 37.6173
    readonly property var defaultCenterCoordinate: QtPositioning.coordinate(defaultLat, defaultLon)

    function sinhCompat(x) {
        return (Math.exp(x) - Math.exp(-x)) / 2.0
    }

    function isFiniteNumber(v) {
        return typeof v === "number" && isFinite(v)
    }

    function safeNumber(v, fallback) {
        return isFiniteNumber(v) ? v : fallback
    }

    function isValidLatLon(lat, lon) {
        return isFiniteNumber(lat) && isFiniteNumber(lon) && lat >= -90 && lat <= 90 && lon >= -180 && lon <= 180
    }

    function toCoordinateOrNull(lat, lon) {
        if (!isValidLatLon(lat, lon))
            return null
        return QtPositioning.coordinate(lat, lon)
    }

    function setMapCenterSafe(lat, lon) {
        var c = toCoordinateOrNull(lat, lon)
        if (c)
            map.center = c
    }

    function invalidateScreenPoints() {
        screenQueryRevision = screenQueryRevision + 1

        var revision = screenQueryRevision

        if (routeScreenPoints.length > routePoints.length)
            routeScreenPoints = routeScreenPoints.slice(0, routePoints.length)

        if (!map || map.width <= 0 || map.height <= 0)
            return

        for (var routeIndex = 0; routeIndex < routePoints.length; ++routeIndex) {
            var point = routePoints[routeIndex]
            if (isValidLatLon(point.latitude, point.longitude)) {
                map.queryPixelForCoordinate(point.latitude,
                                            point.longitude,
                                            { kind: "route", index: routeIndex, revision: revision })
            }
        }

        if (isValidLatLon(linkManager.lat, linkManager.lon) && (linkManager.lat !== 0 || linkManager.lon !== 0)) {
            map.queryPixelForCoordinate(linkManager.lat,
                                        linkManager.lon,
                                        { kind: "drone", revision: revision })
        }
    }

    function addRoutePoint(coord) {
        if (!coord || !isValidLatLon(coord.latitude, coord.longitude))
            return
        var updated = routePoints.slice(0)
        updated.push({ latitude: coord.latitude, longitude: coord.longitude })
        routePoints = updated
    }

    function moveRoutePoint(index, coord) {
        if (index < 0 || index >= routePoints.length)
            return
        if (!coord || !isValidLatLon(coord.latitude, coord.longitude))
            return

        var updated = routePoints.slice(0)
        updated[index] = { latitude: coord.latitude, longitude: coord.longitude }
        routePoints = updated
    }

    function removeRoutePoint(index) {
        if (index < 0 || index >= routePoints.length)
            return

        var updated = routePoints.slice(0)
        updated.splice(index, 1)
        routePoints = updated

        if (movingMarkerIndex === index)
            movingMarkerIndex = -1
        else if (movingMarkerIndex > index)
            movingMarkerIndex = movingMarkerIndex - 1

        markerMenuIndex = -1
    }

    function clearRoute() {
        routePoints = []
        markerMenuIndex = -1
        movingMarkerIndex = -1
    }

    function centerOnDrone() {
        if (isValidLatLon(linkManager.lat, linkManager.lon) && (linkManager.lat !== 0 || linkManager.lon !== 0))
            setMapCenterSafe(linkManager.lat, linkManager.lon)
    }

    function updateMapCenterFromDrone() {
        if (!followDroneOnce)
            return

        if (!isValidLatLon(linkManager.lat, linkManager.lon) || (linkManager.lat === 0 && linkManager.lon === 0))
            return

        setMapCenterSafe(linkManager.lat, linkManager.lon)
        followDroneOnce = false
    }

    function showTransientMessage(message, isError) {
        transientMessage = message
        transientMessageColor = isError ? "#b00020" : "#323232"
        transientMessageTimer.restart()
    }

    function refreshRouteDirectoryOptions() {
        routeDirectoryOptions = routeStorage.standardDirectories()
        if (selectedRouteDirectory === "") {
            if (routeDirectoryOptions.length > 0)
                selectedRouteDirectory = routeDirectoryOptions[0].path
            else
                selectedRouteDirectory = routeStorage.defaultDirectory()
        }
    }

    function refreshRouteFileList() {
        routeFilesInSelectedDir = routeStorage.listRouteFiles(selectedRouteDirectory)

        if (selectedRouteFilePath !== "") {
            var found = false
            for (var i = 0; i < routeFilesInSelectedDir.length; ++i) {
                if (routeFilesInSelectedDir[i].filePath === selectedRouteFilePath) {
                    found = true
                    break
                }
            }
            if (!found)
                selectedRouteFilePath = ""
        }
    }

    function openSaveRouteDialog() {
        refreshRouteDirectoryOptions()
        if (selectedRouteFileName === "" || selectedRouteFileName === "route.json")
            selectedRouteFileName = routeStorage.suggestedFileName()
        refreshRouteFileList()
        actionsMenuOpen = false
        saveRouteDialogOpen = true
        loadRouteDialogOpen = false
    }

    function openLoadRouteDialog() {
        refreshRouteDirectoryOptions()
        refreshRouteFileList()
        refreshReportDirectoryOptions()
        if (selectedRouteFilePath === "" && routeFilesInSelectedDir.length > 0)
            selectedRouteFilePath = routeFilesInSelectedDir[0].filePath
        actionsMenuOpen = false
        loadRouteDialogOpen = true
        saveRouteDialogOpen = false
    }

    function closeRouteDialogs() {
        saveRouteDialogOpen = false
        loadRouteDialogOpen = false
    }

    function saveRouteToFile() {
        var result = routeStorage.saveRoutePoints(routePoints, selectedRouteDirectory, selectedRouteFileName)
        if (result.ok) {
            selectedRouteFilePath = result.filePath
            refreshRouteFileList()
            closeRouteDialogs()
        }
    }

    function loadRouteFromFile() {
        if (selectedRouteFilePath === "") {
            showTransientMessage("Выбери файл маршрута", true)
            return
        }

        var result = routeStorage.loadRoutePoints(selectedRouteFilePath)
        if (result.ok) {
            routePoints = result.points
            closeRouteDialogs()
        }
    }

    function refreshReportDirectoryOptions() {
        reportDirectoryOptions = flightLogger.standardDirectories()
        if (selectedReportDirectory === "") {
            if (reportDirectoryOptions.length > 0)
                selectedReportDirectory = reportDirectoryOptions[0].path
            else
                selectedReportDirectory = flightLogger.defaultDirectory()
        }
    }

    function openSaveReportDialog() {
        if (flightLogger.recording) {
            showTransientMessage("Сначала заверши полёт и запись лога", true)
            return
        }

        if (!flightLogger.reportAvailable) {
            showTransientMessage("Нет данных полёта для отчёта", true)
            return
        }

        refreshReportDirectoryOptions()
        selectedReportFileName = flightLogger.suggestedReportFileName
        actionsMenuOpen = false
        closeRouteDialogs()
        saveReportDialogOpen = true
    }

    function closeReportDialog() {
        saveReportDialogOpen = false
    }

    function saveFlightReport() {
        var result = flightLogger.generateReport(selectedReportDirectory, selectedReportFileName)
        if (result.ok)
            closeReportDialog()
    }

    onRoutePointsChanged: {
        if (appState)
            appState.routePoints = routePoints
        invalidateScreenPoints()
        routeCanvas.requestPaint()
    }

    onVideoIsMainChanged: {
        routeCanvas.requestPaint()
        markerMenuIndex = -1
    }

    Component.onCompleted: {
        if (appState && appState.routePoints.length > 0)
            routePoints = appState.routePoints

        refreshRouteDirectoryOptions()
        refreshRouteFileList()

        setMapCenterSafe(defaultLat, defaultLon)
        updateMapCenterFromDrone()
        invalidateScreenPoints()
    }

    Connections {
        target: linkManager
        onTelemetryChanged: {
            updateMapCenterFromDrone()
            invalidateScreenPoints()
            routeCanvas.requestPaint()
        }
    }

    Connections {
        target: linkManager

        onLastErrorChanged: showTransientMessage(message, true)
        onInfoMessage: showTransientMessage(message, false)
    }

    Connections {
        target: routeStorage

        onLastErrorChanged: showTransientMessage(message, true)
        onInfoMessage: showTransientMessage(message, false)
    }

    Connections {
        target: flightLogger

        onLastErrorChanged: showTransientMessage(message, true)
        onInfoMessage: showTransientMessage(message, false)
    }

    Connections {
        target: map

        onReplyPixelForCoordinate: {
            var screenPoint = arguments[0]
            var tag = arguments[1]

            if (!tag || tag.revision !== screenQueryRevision)
                return

            if (tag.kind === "route") {
                var updated = routeScreenPoints.slice(0)

                while (updated.length < routePoints.length)
                    updated.push({ x: -1000, y: -1000, valid: false })

                if (tag.index >= 0 && tag.index < updated.length) {
                    updated[tag.index] = {
                        x: screenPoint.x,
                        y: screenPoint.y,
                        valid: true
                    }
                }

                routeScreenPoints = updated
                routeCanvas.requestPaint()
            } else if (tag.kind === "drone") {
                droneScreenPoint = {
                    x: screenPoint.x,
                    y: screenPoint.y,
                    valid: true
                }
                routeCanvas.requestPaint()
            }
        }

        onReplyCoordinateForPixel: {
            var screenPoint = arguments[0]
            var coordinate = arguments[1]
            var degLatPerPixel = arguments[2]
            var degLonPerPixel = arguments[3]
            var tag = arguments[4]

            if (!tag || tag.kind !== "mapClick")
                return

            if (!coordinate || !coordinate.isValid)
                return

            var coord = {
                latitude: coordinate.latitude,
                longitude: coordinate.longitude,
                valid: true
            }

            if (movingMarkerIndex >= 0) {
                moveRoutePoint(movingMarkerIndex, coord)
                movingMarkerIndex = -1
            } else {
                addRoutePoint(coord)
            }
        }
    }

    Row {
        id: rootRow
        anchors.fill: parent
        anchors.margins: Theme.paddingMedium
        spacing: Theme.paddingMedium

        Rectangle {
            id: mainViewport
            width: Math.max(280, parent.width * 0.70)
            height: parent.height
            radius: Theme.paddingMedium
            color: Theme.rgba(Theme.highlightBackgroundColor, 0.15)
            clip: true

            Item {
                id: mainSlot
                anchors.fill: parent
            }

            Rectangle {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.margins: Theme.paddingSmall
                radius: Theme.paddingSmall
                color: Theme.rgba(Theme.highlightBackgroundColor, 0.85)
                height: statusRow.height + Theme.paddingSmall * 2
                width: statusRow.width + Theme.paddingSmall * 2
                z: 50

                Row {
                    id: statusRow
                    anchors.centerIn: parent
                    spacing: Theme.paddingSmall

                    Rectangle {
                        width: 10
                        height: 10
                        radius: 5
                        color: isConnected ? "#4CAF50" : "#FF5252"
                        anchors.verticalCenter: parent.verticalCenter
                    }

                    Label {
                        text: isConnected ? "Связь: OK" : "Связь: нет"
                        font.pixelSize: Theme.fontSizeExtraSmall
                        color: Theme.primaryColor
                    }
                }
            }

            Rectangle {
                id: menuButton
                width: 64
                height: 64
                anchors.right: routeButton.left
                anchors.top: parent.top
                anchors.rightMargin: Theme.paddingSmall
                anchors.topMargin: Theme.paddingSmall
                radius: 10
                color: "#f2f2f2"
                border.color: "#909090"
                border.width: 1
                z: 80

                Text {
                    anchors.centerIn: parent
                    text: "≡"
                    color: "black"
                    font.pixelSize: Theme.fontSizeLarge
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        actionsMenuOpen = !actionsMenuOpen
                        markerMenuIndex = -1
                    }
                }
            }

            Rectangle {
                id: routeButton
                width: 170
                height: 64
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: Theme.paddingSmall
                radius: 10
                color: routeEditMode ? "#c8f7c5" : "#f2f2f2"
                border.color: routeEditMode ? "#4CAF50" : "#909090"
                border.width: 1
                z: 80

                Text {
                    anchors.centerIn: parent
                    width: parent.width - 16
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.WordWrap
                    text: routeEditMode ? "OK" : "Маршрут"
                    color: "black"
                    font.pixelSize: Theme.fontSizeSmall
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        routeEditMode = !routeEditMode
                        movingMarkerIndex = -1
                        markerMenuIndex = -1
                        actionsMenuOpen = false
                    }
                }
            }

            Rectangle {
                id: actionsMenuPanel
                visible: actionsMenuOpen
                width: Math.min(mainViewport.width - Theme.paddingMedium * 2, 470)
                height: Math.min(mainViewport.height - menuButton.y - menuButton.height - Theme.paddingMedium * 3,
                                 actionsFlick.contentHeight + Theme.paddingMedium * 2)
                anchors.top: menuButton.bottom
                anchors.right: routeButton.right
                anchors.topMargin: Theme.paddingSmall
                radius: 12
                color: "#f5f5f5"
                border.color: "#909090"
                border.width: 1
                clip: true
                z: 90

                Flickable {
                    id: actionsFlick
                    anchors.fill: parent
                    anchors.margins: Theme.paddingMedium
                    contentWidth: Math.max(width, menuGrid.width)
                    contentHeight: menuGrid.height
                    boundsBehavior: Flickable.StopAtBounds
                    flickableDirection: Flickable.VerticalFlick

                    Grid {
                        id: menuGrid
                        width: actionsFlick.width
                        columns: 2
                        spacing: Theme.paddingSmall

                        Repeater {
                            model: [
                                { text: "✕ Закрыть", action: "close" },
                                { text: videoIsMain ? "Показать карту" : "Показать видео", action: "toggleVideo" },
                                { text: routeEditMode ? "Выйти из режима маршрута" : "Войти в режим маршрута", action: "toggleRoute" },
                                { text: linkManager.connected ? "Отключить дрон" : "Подключить дрон", action: "toggleConnection", danger: linkManager.connected },
                                { text: flightLogger.recording ? "Стоп (посадка)" : "Старт (взлёт)", action: flightLogger.recording ? "land" : "takeoff", danger: flightLogger.recording },
                                { text: "Центрировать на дроне", action: "center" },
                                { text: "Очистить маршрут", action: "clear" },
                                { text: "Отправить маршрут", action: "sendRoute" },
                                { text: "Сохранить маршрут", action: "saveRoute" },
                                { text: "Загрузить маршрут", action: "loadRoute" },
                                { text: "Сохранить отчёт полёта", action: "saveReport" },
                                { text: "Высота: +0.5 м
(цель: " + targetAlt.toFixed(1) + ")", action: "altPlus" },
                                { text: "Высота: -0.5 м
(цель: " + targetAlt.toFixed(1) + ")", action: "altMinus" },
                                { text: "Скорость: +0.5 м/с
(цель: " + targetSpeed.toFixed(1) + ")", action: "speedPlus" },
                                { text: "Скорость: -0.5 м/с
(цель: " + targetSpeed.toFixed(1) + ")", action: "speedMinus" }
                            ]

                            delegate: Rectangle {
                                width: (menuGrid.width - menuGrid.spacing) / 2
                                height: Math.max(64, itemText.paintedHeight + 18)
                                radius: 10
                                color: modelData.danger ? "#ffd9d9" : "#f2f2f2"
                                border.color: "#909090"
                                border.width: 1

                                Text {
                                    id: itemText
                                    anchors.centerIn: parent
                                    width: parent.width - 16
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                    wrapMode: Text.WordWrap
                                    text: modelData.text
                                    color: "black"
                                    font.pixelSize: Theme.fontSizeExtraSmall
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: pageController.handleMenuAction(modelData.action)
                                }
                            }
                        }
                    }

                }
            }
        }

        Column {
            id: sidePanel
            width: Math.max(220, parent.width - mainViewport.width - rootRow.spacing)
            height: parent.height
            spacing: Theme.paddingMedium

            Rectangle {
                id: telemetryBox
                width: parent.width
                height: parent.height * 0.52
                radius: Theme.paddingMedium
                color: Theme.rgba(Theme.highlightBackgroundColor, 0.35)
                clip: true

                SilicaFlickable {
                    id: telemetryFlick
                    anchors.fill: parent
                    anchors.margins: Theme.paddingMedium
                    contentHeight: telemetryColumn.height
                    boundsBehavior: Flickable.StopAtBounds
                    flickableDirection: Flickable.VerticalFlick

                    Column {
                        id: telemetryColumn
                        width: telemetryFlick.width
                        spacing: Theme.paddingMedium

                        Label {
                            text: "Телеметрия"
                            font.pixelSize: Theme.fontSizeMedium
                            font.bold: true
                        }

                        Column {
                            width: parent.width
                            spacing: Theme.paddingSmall
                            Label { width: parent.width; wrapMode: Text.WordWrap; text: "Широта:  " + safeNumber(linkManager.lat, 0).toFixed(6) }
                            Label { width: parent.width; wrapMode: Text.WordWrap; text: "Долгота: " + safeNumber(linkManager.lon, 0).toFixed(6) }
                            Label { width: parent.width; wrapMode: Text.WordWrap; text: "Высота:   " + safeNumber(linkManager.alt, 0).toFixed(1) + " м" + "   (цель: " + targetAlt.toFixed(1) + " м)" }
                            Label { width: parent.width; wrapMode: Text.WordWrap; text: "Скорость: " + safeNumber(linkManager.groundspeed, 0).toFixed(1) + " м/с" + " (цель: " + targetSpeed.toFixed(1) + " м/с)" }
                            Label { width: parent.width; wrapMode: Text.WordWrap; text: "Батарея:  " + (linkManager.battery >= 0 ? (linkManager.battery + "%") : "—") }
                            Label { width: parent.width; wrapMode: Text.WordWrap; text: "Точек маршрута: " + routePoints.length }
                            Label { width: parent.width; wrapMode: Text.WordWrap; text: "Папка маршрутов: " + selectedRouteDirectory }
                        }
                    }

                }
            }

            Rectangle {
                id: smallViewport
                width: parent.width
                height: parent.height - telemetryBox.height - sidePanel.spacing
                radius: Theme.paddingMedium
                color: Theme.rgba(Theme.highlightBackgroundColor, 0.15)
                clip: true

                Item {
                    id: smallSlot
                    anchors.fill: parent
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: videoIsMain = !videoIsMain
                }

                Label {
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    anchors.margins: Theme.paddingSmall
                    text: videoIsMain ? "Карта (мини)" : "Видео (мини)"
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.primaryColor
                    z: 50
                }
            }
        }
    }

    Rectangle {
        id: transientMessageBox
        visible: transientMessage !== ""
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.paddingLarge
        width: Math.min(parent.width * 0.7, transientMessageText.paintedWidth + Theme.paddingLarge * 2)
        height: transientMessageText.paintedHeight + Theme.paddingMedium * 2
        radius: 12
        color: transientMessageColor
        opacity: visible ? 0.92 : 0.0
        z: 200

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

    Item {
        id: mapContainer
        anchors.fill: parent

        MfwMap {
            id: map
            anchors.fill: parent
            center: defaultCenterCoordinate
            zoomLevel: 12.0
            metersPerPixelTolerance: 0.1
            pixelRatio: Theme.pixelRatio
            cacheDatabaseStoreSettings: true
            accessToken: ""
            styleUrl: "mapbox://styles/mapbox/streets-v10"

            onCenterChanged: {
                invalidateScreenPoints()
                routeCanvas.requestPaint()
            }
            onZoomLevelChanged: {
                invalidateScreenPoints()
                routeCanvas.requestPaint()
            }
            onWidthChanged: {
                invalidateScreenPoints()
                routeCanvas.requestPaint()
            }
            onHeightChanged: {
                invalidateScreenPoints()
                routeCanvas.requestPaint()
            }
            onGestureInProgressChanged: {
                mainPage.forwardNavigation = !gestureInProgress
                mainPage.backNavigation = !gestureInProgress
                if (gestureInProgress) {
                    actionsMenuOpen = false
                    markerMenuIndex = -1
                    markerTrackingTimer.start()
                } else {
                    markerTrackingTimer.stop()
                    invalidateScreenPoints()
                }
                routeCanvas.requestPaint()
            }
        }
    }

    Timer {
        id: markerTrackingTimer
        interval: 16
        repeat: true
        running: false
        onTriggered: { invalidateScreenPoints(); routeCanvas.requestPaint() }
    }

    Item {
        id: mapOverlay
        anchors.fill: mapContainer
        z: 10

        Canvas {
            id: routeCanvas
            anchors.fill: parent

            function drawDashedLine(ctx, x1, y1, x2, y2) {
                var dx = x2 - x1
                var dy = y2 - y1
                var length = Math.sqrt(dx * dx + dy * dy)
                if (length < 1)
                    return

                var dash = 10
                var gap = 6
                var drawn = 0
                var ux = dx / length
                var uy = dy / length

                while (drawn < length) {
                    var startX = x1 + ux * drawn
                    var startY = y1 + uy * drawn
                    var segment = Math.min(dash, length - drawn)
                    var endX = x1 + ux * (drawn + segment)
                    var endY = y1 + uy * (drawn + segment)
                    ctx.moveTo(startX, startY)
                    ctx.lineTo(endX, endY)
                    drawn += dash + gap
                }
            }

            onPaint: {
                var ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                ctx.lineWidth = 3
                ctx.strokeStyle = "#1e88e5"
                ctx.beginPath()

                if (routeScreenPoints.length > 0 && droneScreenPoint.valid && routeScreenPoints[0].valid)
                    drawDashedLine(ctx, droneScreenPoint.x, droneScreenPoint.y, routeScreenPoints[0].x, routeScreenPoints[0].y)

                for (var i = 0; i < routeScreenPoints.length - 1; ++i) {
                    if (routeScreenPoints[i].valid && routeScreenPoints[i + 1].valid)
                        drawDashedLine(ctx, routeScreenPoints[i].x, routeScreenPoints[i].y, routeScreenPoints[i + 1].x, routeScreenPoints[i + 1].y)
                }

                ctx.stroke()
            }
        }

        Repeater {
            model: routePoints.length

            delegate: Item {
                property var screenPoint: (index < routeScreenPoints.length ? routeScreenPoints[index] : ({ x: -1000, y: -1000, valid: false }))

                x: screenPoint.x - width / 2
                y: screenPoint.y - height
                width: 28
                height: 40
                visible: screenPoint.valid
                z: 20

                Rectangle {
                    width: 22
                    height: 22
                    radius: 11
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.top: parent.top
                    color: movingMarkerIndex === index ? "#ffb74d" : "#d32f2f"
                    border.color: "white"
                    border.width: 2

                    Text {
                        anchors.centerIn: parent
                        text: (index + 1).toString()
                        color: "white"
                        font.pixelSize: Theme.fontSizeExtraSmall
                    }
                }

                Rectangle {
                    width: 0
                    height: 0
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.top: parent.top
                    anchors.topMargin: 18
                    border.color: "transparent"
                    border.width: 7
                    rotation: 45
                    color: movingMarkerIndex === index ? "#ffb74d" : "#d32f2f"
                }

                MouseArea {
                    anchors.fill: parent
                    enabled: routeEditMode
                    acceptedButtons: Qt.LeftButton
                    preventStealing: true
                    onClicked: markerMenuIndex = -1
                    onPressAndHold: {
                        markerMenuIndex = index
                        movingMarkerIndex = -1
                        actionsMenuOpen = false
                    }
                }
            }
        }

        Rectangle {
            id: droneMarker
            visible: isConnected && droneScreenPoint.valid
            x: droneScreenPoint.x - width / 2
            y: droneScreenPoint.y - height / 2
            width: 42
            height: 42
            radius: 21
            color: "#FF5252"
            border.color: "white"
            border.width: 2
            z: 15

            Text {
                anchors.centerIn: parent
                text: "✈"
                font.pixelSize: Theme.fontSizeLarge
                color: "white"
            }
        }

        MouseArea {
            id: routeEditMouseArea
            anchors.fill: parent
            enabled: routeEditMode
            acceptedButtons: Qt.LeftButton
            propagateComposedEvents: true
            z: 5

            onClicked: {
                actionsMenuOpen = false
                markerMenuIndex = -1

                var px = mouse.x * map.pixelRatio
                var py = mouse.y * map.pixelRatio
                map.queryCoordinateForPixel(Qt.point(px, py), { kind: "mapClick" })
            }
        }

        Rectangle {
            id: markerContextMenu
            visible: markerMenuIndex >= 0 && markerMenuIndex < routePoints.length
            width: 220
            height: markerMenuColumn.height + Theme.paddingMedium * 2
            radius: 12
            color: "#f5f5f5"
            border.color: "#909090"
            border.width: 1
            z: 30

            x: {
                if (!visible || markerMenuIndex < 0 || markerMenuIndex >= routeScreenPoints.length || !routeScreenPoints[markerMenuIndex].valid)
                    return 0
                var p = routeScreenPoints[markerMenuIndex]
                return Math.max(8, Math.min(mapOverlay.width - width - 8, p.x - width / 2))
            }
            y: {
                if (!visible || markerMenuIndex < 0 || markerMenuIndex >= routeScreenPoints.length || !routeScreenPoints[markerMenuIndex].valid)
                    return 0
                var p = routeScreenPoints[markerMenuIndex]
                return Math.max(8, p.y - height - 18)
            }

            Column {
                id: markerMenuColumn
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: Theme.paddingMedium
                spacing: Theme.paddingSmall

                Repeater {
                    model: [
                        { text: "Переместить", action: "move" },
                        { text: "Удалить", action: "delete", danger: true },
                        { text: "Закрыть", action: "close" }
                    ]

                    delegate: Rectangle {
                        width: markerMenuColumn.width
                        height: Math.max(58, markerText.paintedHeight + 20)
                        radius: 10
                        color: modelData.danger ? "#ffd9d9" : "#f2f2f2"
                        border.color: "#909090"
                        border.width: 1

                        Text {
                            id: markerText
                            anchors.centerIn: parent
                            width: parent.width - 16
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.WordWrap
                            text: modelData.text
                            color: "black"
                            font.pixelSize: Theme.fontSizeSmall
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                if (modelData.action === "move") {
                                    movingMarkerIndex = markerMenuIndex
                                    markerMenuIndex = -1
                                } else if (modelData.action === "delete") {
                                    removeRoutePoint(markerMenuIndex)
                                } else {
                                    markerMenuIndex = -1
                                }
                            }
                        }
                    }

                }
            }
        }
    }

    Rectangle {
            id: routeDialogOverlay
            visible: saveRouteDialogOpen || loadRouteDialogOpen
            anchors.fill: parent
            color: "#80000000"
            z: 180

            MouseArea {
                anchors.fill: parent
                onClicked: closeRouteDialogs()
            }

            Rectangle {
                id: routeDialogPanel
                width: Math.min(parent.width * 0.86, 620)
                height: Math.min(parent.height * 0.82, routeDialogFlick.contentHeight + Theme.paddingLarge * 2)
                anchors.centerIn: parent
                radius: Theme.paddingMedium
                color: "#f5f5f5"
                border.color: "#909090"
                border.width: 1
                clip: true

                SilicaFlickable {
                    id: routeDialogFlick
                    anchors.fill: parent
                    anchors.margins: Theme.paddingLarge
                    contentHeight: routeDialogColumn.height
                    boundsBehavior: Flickable.StopAtBounds
                    flickableDirection: Flickable.VerticalFlick
                    clip: true

                    Column {
                        id: routeDialogColumn
                        width: routeDialogFlick.width
                        spacing: Theme.paddingMedium

                        Label {
                            width: parent.width
                            wrapMode: Text.WordWrap
                            text: saveRouteDialogOpen ? "Сохранение маршрута" : "Загрузка маршрута"
                            color: "black"
                            font.pixelSize: Theme.fontSizeMedium
                            font.bold: true
                        }

                        Label {
                            width: parent.width
                            wrapMode: Text.WordWrap
                            text: "Быстрый выбор папки"
                            color: "black"
                            font.pixelSize: Theme.fontSizeSmall
                        }

                        Flow {
                            width: parent.width
                            spacing: Theme.paddingSmall

                            Repeater {
                                model: routeDirectoryOptions

                                delegate: Rectangle {
                                    width: Math.min(routeDialogColumn.width, quickDirText.paintedWidth + 28)
                                    height: 42
                                    radius: 8
                                    color: selectedRouteDirectory === modelData.path ? "#c8f7c5" : "#f2f2f2"
                                    border.color: selectedRouteDirectory === modelData.path ? "#4CAF50" : "#909090"
                                    border.width: 1

                                    Text {
                                        id: quickDirText
                                        anchors.centerIn: parent
                                        text: modelData.name
                                        color: "black"
                                        font.pixelSize: Theme.fontSizeExtraSmall
                                    }

                                    MouseArea {
                                        anchors.fill: parent
                                        onClicked: {
                                            selectedRouteDirectory = modelData.path
                                            refreshRouteFileList()
                                        }
                                    }
                                }
                            }
                        }

                        Label {
                            width: parent.width
                            text: "Папка"
                            color: "black"
                            font.pixelSize: Theme.fontSizeSmall
                        }

                        TextField {
                            id: directoryField
                            width: parent.width
                            color: "black"
                            placeholderText: "Введите путь к папке"
                            text: selectedRouteDirectory
                            onTextChanged: selectedRouteDirectory = text
                        }

                        Button {
                            text: "Обновить список файлов"
                            palette.primaryColor: "black"
                            onClicked: refreshRouteFileList()
                        }

                        Label {
                            visible: saveRouteDialogOpen
                            width: parent.width
                            text: "Имя файла"
                            color: "black"
                            font.pixelSize: Theme.fontSizeSmall
                        }

                        TextField {
                            visible: saveRouteDialogOpen
                            width: parent.width
                            color: "black"
                            placeholderText: "route.json"
                            text: selectedRouteFileName
                            onTextChanged: selectedRouteFileName = text
                        }

                        Label {
                            width: parent.width
                            wrapMode: Text.WordWrap
                            text: saveRouteDialogOpen ? "Файлы в выбранной папке" : "Выбери файл маршрута"
                            color: "black"
                            font.pixelSize: Theme.fontSizeSmall
                        }

                        Repeater {
                            model: routeFilesInSelectedDir

                            delegate: Rectangle {
                                width: routeDialogColumn.width
                                height: Math.max(56, fileInfoText.paintedHeight + 18)
                                radius: 10
                                color: selectedRouteFilePath === modelData.filePath ? "#d8ebff" : "#ffffff"
                                border.color: "#909090"
                                border.width: 1

                                Column {
                                    anchors.fill: parent
                                    anchors.margins: Theme.paddingSmall
                                    spacing: 4

                                    Text {
                                        width: parent.width
                                        text: modelData.fileName
                                        color: "black"
                                        wrapMode: Text.WordWrap
                                        font.pixelSize: Theme.fontSizeSmall
                                    }

                                    Text {
                                        id: fileInfoText
                                        width: parent.width
                                        text: modelData.filePath + "\nИзменён: " + modelData.modified
                                        color: "#505050"
                                        wrapMode: Text.WordWrap
                                        font.pixelSize: Theme.fontSizeTiny
                                    }
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: {
                                        selectedRouteFilePath = modelData.filePath
                                        selectedRouteFileName = modelData.fileName
                                    }
                                }
                            }
                        }

                        Label {
                            visible: routeFilesInSelectedDir.length === 0
                            width: parent.width
                            wrapMode: Text.WordWrap
                            text: "JSON-файлы маршрутов в этой папке не найдены"
                            color: Theme.secondaryColor
                        }

                        Row {
                            width: parent.width
                            spacing: Theme.paddingMedium

                            Button {
                                width: (parent.width - parent.spacing) / 2
                                text: "Отмена"
                                palette.primaryColor: "black"
                                onClicked: closeRouteDialogs()
                            }

                            Button {
                                width: (parent.width - parent.spacing) / 2
                                text: saveRouteDialogOpen ? "Сохранить" : "Загрузить"
                                palette.primaryColor: "black"
                                onClicked: {
                                    if (saveRouteDialogOpen)
                                        saveRouteToFile()
                                    else
                                        loadRouteFromFile()
                                }
                            }
                        }
                    }

                }
            }
        }



    Rectangle {
        id: reportDialogOverlay
        visible: saveReportDialogOpen
        anchors.fill: parent
        color: "#80000000"
        z: 181

        MouseArea {
            anchors.fill: parent
            onClicked: closeReportDialog()
        }

        Rectangle {
            id: reportDialogPanel
            width: Math.min(parent.width * 0.82, 560)
            height: Math.min(parent.height * 0.72, reportDialogFlick.contentHeight + Theme.paddingLarge * 2)
            anchors.centerIn: parent
            radius: Theme.paddingMedium
            color: "#f5f5f5"
            border.color: "#909090"
            border.width: 1
            clip: true

            SilicaFlickable {
                id: reportDialogFlick
                anchors.fill: parent
                anchors.margins: Theme.paddingLarge
                contentHeight: reportDialogColumn.height
                boundsBehavior: Flickable.StopAtBounds
                flickableDirection: Flickable.VerticalFlick
                clip: true

                Column {
                    id: reportDialogColumn
                    width: reportDialogFlick.width
                    spacing: Theme.paddingMedium

                    Label {
                        width: parent.width
                        wrapMode: Text.WordWrap
                        text: "Сохранение отчёта о полёте"
                        color: "black"
                        font.pixelSize: Theme.fontSizeMedium
                        font.bold: true
                    }

                    Label {
                        width: parent.width
                        wrapMode: Text.WordWrap
                        text: "Исходный лог: " + flightLogger.activeLogPath
                        color: "black"
                        font.pixelSize: Theme.fontSizeExtraSmall
                    }

                    Label {
                        width: parent.width
                        wrapMode: Text.WordWrap
                        text: "Быстрый выбор папки"
                        color: "black"
                        font.pixelSize: Theme.fontSizeSmall
                    }

                    Flow {
                        width: parent.width
                        spacing: Theme.paddingSmall

                        Repeater {
                            model: reportDirectoryOptions

                            delegate: Rectangle {
                                width: Math.min(reportDialogColumn.width, reportDirText.paintedWidth + 28)
                                height: 42
                                radius: 8
                                color: selectedReportDirectory === modelData.path ? "#c8f7c5" : "#f2f2f2"
                                border.color: selectedReportDirectory === modelData.path ? "#4CAF50" : "#909090"
                                border.width: 1

                                Text {
                                    id: reportDirText
                                    anchors.centerIn: parent
                                    text: modelData.name
                                    color: "black"
                                    font.pixelSize: Theme.fontSizeExtraSmall
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: selectedReportDirectory = modelData.path
                                }
                            }
                        }
                    }

                    Label {
                        width: parent.width
                        text: "Папка"
                        color: "black"
                        font.pixelSize: Theme.fontSizeSmall
                    }

                    TextField {
                        width: parent.width
                        color: "black"
                        placeholderText: "Введите путь к папке"
                        text: selectedReportDirectory
                        onTextChanged: selectedReportDirectory = text
                    }

                    Label {
                        width: parent.width
                        text: "Имя файла"
                        color: "black"
                        font.pixelSize: Theme.fontSizeSmall
                    }

                    TextField {
                        width: parent.width
                        color: "black"
                        placeholderText: "flight_report.txt"
                        text: selectedReportFileName
                        onTextChanged: selectedReportFileName = text
                    }

                    Row {
                        width: parent.width
                        spacing: Theme.paddingMedium

                        Button {
                            width: (parent.width - parent.spacing) / 2
                            text: "Отмена"
                            palette.primaryColor: "black"
                            onClicked: closeReportDialog()
                        }

                        Button {
                            width: (parent.width - parent.spacing) / 2
                            text: "Сохранить отчёт"
                            palette.primaryColor: "black"
                            onClicked: saveFlightReport()
                        }
                    }
                }
            }
        }
    }


    Item {
        id: video
        anchors.fill: parent

        DroneVideoStream {
            id: droneVideo
            udpPort: 5600
            Component.onCompleted: start()
            Component.onDestruction: stop()
            onError: console.log("DroneVideo error:", msg)
        }

        VideoOutput {
            anchors.fill: parent
            source: droneVideo.viewfinder
            fillMode: VideoOutput.PreserveAspectFit
        }
    }

    states: [
        State {
            name: "mapMain"
            when: !videoIsMain
            ParentChange { target: mapContainer; parent: mainSlot }
            ParentChange { target: mapOverlay; parent: map }
            ParentChange { target: video; parent: smallSlot }
        },
        State {
            name: "videoMain"
            when: videoIsMain
            ParentChange { target: video; parent: mainSlot }
            ParentChange { target: mapContainer; parent: smallSlot }
            ParentChange { target: mapOverlay; parent: map }
        }
    ]
}
