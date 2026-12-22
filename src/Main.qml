import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import WifiHeatmap 1.0

ApplicationWindow {
    id: win
    width: 1280
    height: 800
    minimumWidth: 980
    minimumHeight: 680
    visible: true
    title: qsTr("WiFi Heatmap")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property bool showHelp: false
    property int selectedAp: -1


    Shortcut { sequence: "?"; enabled: !win.typing; onActivated: win.showHelp = !win.showHelp }
    Shortcut { sequence: "F1"; onActivated: win.showHelp = !win.showHelp }
    Shortcut { sequences: [StandardKey.Refresh]; onActivated: backend.refresh() }
    Shortcut { sequence: "R"; enabled: !win.typing; onActivated: backend.refresh() }
    Shortcut { sequence: "S"; enabled: !win.typing; onActivated: backend.showSimulation = !backend.showSimulation }
    Shortcut { sequence: "C"; enabled: !win.typing; onActivated: backend.clearSamples() }
    Shortcut { sequences: [StandardKey.Save]; onActivated: backend.saveSession() }
    Shortcut { sequence: "1"; enabled: !win.typing; onActivated: backend.currentFloor = 0 }
    Shortcut { sequence: "2"; enabled: !win.typing; onActivated: backend.currentFloor = 1 }
    Shortcut { sequence: "3"; enabled: !win.typing; onActivated: backend.currentFloor = 2 }
    Shortcut { sequence: "Q"; enabled: !win.typing; onActivated: Qt.quit() }
    Shortcut { sequences: [StandardKey.Close]; onActivated: Qt.quit() }

    readonly property bool typing: false

    function floorLabel(f) { return backend.floorName(f) }
    function qualityLabel(dbm) { return backend.signalQuality(dbm) }

    Item {
        id: root
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        RowLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 12

            // Left: 3D view + floor selector
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: theme.colors.lighter_background || theme.background
                radius: Math.min(6, theme.radius)
                border.color: theme.colors.selection
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Label {
                            text: qsTr("Building coverage (3D)")
                            font.pixelSize: 18
                            font.bold: true
                        }
                        Item { Layout.fillWidth: true }
                        Label {
                            text: backend.showSimulation ? qsTr("Simulation + measurements") : qsTr("Measurements only")
                            color: theme.colors.muted || theme.foreground
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Label { text: qsTr("Floor:"); color: theme.colors.dark_foreground || theme.foreground }
                        Repeater {
                            model: backend.floorCount
                            delegate: Button {
                                id: floorButton
                                required property int index
                                text: floorLabel(index)
                                highlighted: backend.currentFloor === index
                                Material.roundedScale: theme.radius
                                onClicked: backend.currentFloor = index
                                contentItem: Label {
                                    text: floorButton.text
                                    color: floorButton.highlighted ? theme.accentForeground : theme.foreground
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }
                        }
                        Item { Layout.fillWidth: true }
                        Button {
                            text: backend.showSimulation ? qsTr("Hide simulation") : qsTr("Show simulation")
                            Material.roundedScale: theme.radius
                            onClicked: backend.showSimulation = !backend.showSimulation
                        }
                        Button {
                            text: qsTr("Scan now")
                            Material.roundedScale: theme.radius
                            onClicked: backend.refresh()
                        }
                        Button {
                            text: qsTr("Save")
                            Material.roundedScale: theme.radius
                            onClicked: backend.saveSession()
                        }
                        Button {
                            text: qsTr("Reset")
                            Material.roundedScale: theme.radius
                            onClicked: backend.resetSession()
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 8

                    // 3D scene
                    Rectangle {
                        id: viewFrame
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        color: theme.colors.base01 || "#1a1a1a"
                        radius: Math.min(4, theme.radius)
                        clip: true

                        CoverageView {
                            id: coverage
                            anchors.fill: parent
                            heatmapPoints: backend.heatmapPoints
                            accessPoints: backend.accessPoints
                            samples: backend.samples
                            currentFloor: backend.currentFloor
                            floorCount: backend.floorCount
                            buildingWidth: backend.buildingWidth
                            buildingDepth: backend.buildingDepth
                            floorHeight: backend.floorHeight
                            roofHeight: backend.roofHeight
                            yaw: orbit.yaw
                            pitch: orbit.pitch
                            zoom: orbit.zoom
                            background: theme.colors.base01 || "#1a1a1a"
                            panelColor: theme.colors.base02 || "#303030"
                            wallColor: theme.colors.base05 || "#8899aa"
                            accent: theme.colors.accent || theme.accent
                            textColor: theme.colors.bright_text || theme.foreground
                        }

                        // Orbit camera control
                        MouseArea {
                            id: orbit
                            anchors.fill: parent
                            property real yaw: 40
                            property real pitch: 28
                            property real zoom: 1.0
                            property real lastX: 0
                            property real lastY: 0
                            onPressed: (mouse) => { lastX = mouse.x; lastY = mouse.y }
                            onPositionChanged: (mouse) => {
                                if (pressedButtons & Qt.LeftButton) {
                                    yaw += (mouse.x - lastX) * 0.5;
                                    pitch = Math.max(10, Math.min(70, pitch + (mouse.y - lastY) * 0.35));
                                    lastX = mouse.x; lastY = mouse.y;
                                }
                            }
                            onWheel: (wheel) => {
                                zoom = Math.max(0.6, Math.min(2.5, zoom - wheel.angleDelta.y * 0.001));
                            }
                        }

                        Label {
                            anchors.left: parent.left
                            anchors.bottom: parent.bottom
                            anchors.margins: 10
                            text: qsTr("Left drag: rotate  •  Scroll: zoom")
                            color: theme.colors.muted || "#bbbbbb"
                            font.pixelSize: 12
                        }
                    }

                    // 2D floor plan: precise measurement & AP placement
                    Rectangle {
                        id: planFrame
                        Layout.preferredWidth: 240
                        Layout.fillHeight: true
                        color: theme.background
                        radius: Math.min(4, theme.radius)
                        border.color: theme.colors.selection
                        border.width: 1
                        clip: true

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 6
                            Label {
                                text: qsTr("Floor plan (%1)").arg(floorLabel(backend.currentFloor))
                                font.bold: true
                                font.pixelSize: 13
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                            Item { Layout.fillWidth: true; Layout.fillHeight: true
                                Rectangle {
                                    id: plan
                                    property real metersToPx: Math.min(width, height) / backend.buildingWidth
                                    width: Math.min(parent.width, parent.height)
                                    height: width
                                    anchors.centerIn: parent
                                    color: theme.colors.base01 || "#1a1a1a"
                                    border.color: theme.colors.selection
                                    border.width: 2

                                    Repeater {
                                        model: backend.heatmapPoints
                                        delegate: Rectangle {
                                            required property var modelData
                                            visible: modelData.floor === backend.currentFloor
                                            x: modelData.x * plan.metersToPx
                                            y: modelData.y * plan.metersToPx
                                            width: plan.metersToPx + 0.5
                                            height: plan.metersToPx + 0.5
                                            color: Qt.rgba(modelData.r, modelData.g, modelData.b, modelData.a)
                                        }
                                    }
                                    Repeater {
                                        model: backend.samples
                                        delegate: Rectangle {
                                            required property var modelData
                                            visible: modelData.floor === backend.currentFloor
                                            x: modelData.x * plan.metersToPx - 3
                                            y: modelData.y * plan.metersToPx - 3
                                            width: 6
                                            height: 6
                                            radius: 3
                                            color: "#ffffff"
                                            border.color: "#222222"
                                            border.width: 1
                                        }
                                    }
                                    Repeater {
                                        model: backend.accessPoints
                                        delegate: Rectangle {
                                            id: apDot
                                            required property var modelData
                                            required property int index
                                            visible: modelData.floor === backend.currentFloor
                                            x: modelData.x * plan.metersToPx - 7
                                            y: modelData.y * plan.metersToPx - 7
                                            width: 14
                                            height: 14
                                            radius: 7
                                            color: index === 0 ? (theme.colors.accent || "#4aa3ff") : "#a07bff"
                                            border.color: "#ffffff"
                                            border.width: 2
                                            MouseArea {
                                                anchors.fill: parent
                                                drag.target: apDot
                                                drag.minimumX: -7
                                                drag.maximumX: plan.width - 7
                                                drag.minimumY: -7
                                                drag.maximumY: plan.height - 7
                                                preventStealing: true
                                                onReleased: backend.setApPosition(apDot.index,
                                                    Math.max(0, Math.min(backend.buildingWidth, (apDot.x + 7) / plan.metersToPx)),
                                                    Math.max(0, Math.min(backend.buildingDepth, (apDot.y + 7) / plan.metersToPx)),
                                                    backend.currentFloor)
                                            }
                                            ToolTip.text: modelData.ssid
                                            ToolTip.visible: hovered
                                            property bool hovered: false
                                            HoverHandler { onHoveredChanged: apDot.hovered = hovered }
                                        }
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        z: -1
                                        onClicked: (mouse) => backend.addSampleAt(
                                            Math.max(0, Math.min(backend.buildingWidth, mouse.x / plan.metersToPx)),
                                            Math.max(0, Math.min(backend.buildingDepth, mouse.y / plan.metersToPx)),
                                            backend.currentFloor)
                                    }
                                }
                            }
                            Label {
                                text: qsTr("Click: measure  •  Drag AP: move")
                                font.pixelSize: 11
                                color: theme.colors.muted || theme.foreground
                                wrapMode: Text.Wrap
                                Layout.fillWidth: true
                            }
                        }
                    }
                    }

                    // Legend
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Label { text: qsTr("Signal:"); color: theme.colors.dark_foreground || theme.foreground }
                        Rectangle { Layout.preferredWidth: 18; Layout.preferredHeight: 10; radius: 2; color: "#e63333" }
                        Label { text: qsTr("Poor (-90)"); font.pixelSize: 12 }
                        Rectangle { Layout.preferredWidth: 18; Layout.preferredHeight: 10; radius: 2; color: "#f2a626" }
                        Label { text: qsTr("Fair (-70)"); font.pixelSize: 12 }
                        Rectangle { Layout.preferredWidth: 18; Layout.preferredHeight: 10; radius: 2; color: "#d9e626" }
                        Label { text: qsTr("Good (-60)"); font.pixelSize: 12 }
                        Rectangle { Layout.preferredWidth: 18; Layout.preferredHeight: 10; radius: 2; color: "#4de64d" }
                        Label { text: qsTr("Excellent (-40)"); font.pixelSize: 12 }
                        Item { Layout.fillWidth: true }
                        Label {
                            text: backend.selectedSampleLabel !== "" ? qsTr("Last sample: %1").arg(backend.selectedSampleLabel) : ""
                            color: theme.colors.dark_foreground || theme.foreground
                        }
                    }
                }
            }

            // Right: info / networks / samples
            Rectangle {
                Layout.preferredWidth: 360
                Layout.fillHeight: true
                color: theme.colors.lighter_background || theme.background
                radius: Math.min(6, theme.radius)
                border.color: theme.colors.selection
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 10

                    Label { text: qsTr("Current connection"); font.pixelSize: 16; font.bold: true }
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: curCol.implicitHeight + 16
                        color: theme.background
                        radius: Math.min(4, theme.radius)
                        ColumnLayout {
                            id: curCol
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 2
                            Label { text: backend.currentNetwork.connected ? backend.currentNetwork.ssid : qsTr("Not connected to Wi-Fi"); font.bold: true; Layout.fillWidth: true; elide: Text.ElideRight }
                            Label { text: backend.currentNetwork.connected ? qsTr("Signal: %1 dBm (%2%)  %3").arg(backend.currentNetwork.signal).arg(backend.currentNetwork.signalPercent).arg(backend.signalQuality(backend.currentNetwork.signal)) : (backend.status !== "" ? backend.status : qsTr("Connect to a Wi-Fi network to measure.")); wrapMode: Text.Wrap; Layout.fillWidth: true; color: theme.colors.dark_foreground || theme.foreground; font.pixelSize: 12 }
                            Label { visible: !!backend.currentNetwork.connected; text: qsTr("Band: %1  Channel: %2  Rate: %3").arg(backend.currentNetwork.band || "-").arg(backend.currentNetwork.channel || "-").arg(backend.currentNetwork.rate || "-"); font.pixelSize: 12; color: theme.colors.muted || theme.foreground; Layout.fillWidth: true; elide: Text.ElideRight }
                        }
                    }

                    Label { text: qsTr("Access points (model)"); font.pixelSize: 16; font.bold: true }
                    Repeater {
                        model: backend.accessPoints
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: apCol.implicitHeight + 12
                            color: theme.background
                            radius: Math.min(4, theme.radius)
                            ColumnLayout {
                                id: apCol
                                anchors.fill: parent
                                anchors.margins: 6
                                spacing: 2
                                Label { text: modelData.ssid; font.bold: true; Layout.fillWidth: true; elide: Text.ElideRight }
                                Label { text: qsTr("Floor: %1  Pos: %2m, %3m  %4").arg(floorLabel(modelData.floor)).arg(modelData.x.toFixed(1)).arg(modelData.y.toFixed(1)).arg(modelData.band || "5 GHz"); font.pixelSize: 12; color: theme.colors.muted || theme.foreground; Layout.fillWidth: true; elide: Text.ElideRight }
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: qsTr("Nearby networks"); font.pixelSize: 16; font.bold: true }
                        Item { Layout.fillWidth: true }
                        Label { text: backend.scanning ? qsTr("Scanning…") : ""; color: theme.colors.muted || theme.foreground; font.pixelSize: 12 }
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        model: backend.networks
                        spacing: 4
                        delegate: Rectangle {
                            required property var modelData
                            width: ListView.view.width
                            height: 42
                            radius: Math.min(4, theme.radius)
                            color: modelData.inUse ? (theme.colors.selection || "#444444") : "transparent"
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 8
                                anchors.rightMargin: 8
                                spacing: 8
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 0
                                    Label { text: modelData.ssid; Layout.fillWidth: true; elide: Text.ElideRight; font.pixelSize: 13 }
                                    Label { text: qsTr("%1  ch %2  %3").arg(modelData.band || "").arg(modelData.channel).arg(modelData.security || "open"); font.pixelSize: 11; color: theme.colors.muted || theme.foreground; Layout.fillWidth: true; elide: Text.ElideRight }
                                }
                                Label {
                                    text: modelData.signal + " dBm"
                                    font.pixelSize: 12
                                    color: theme.colors.dark_foreground || theme.foreground
                                }
                            }
                        }
                        Label {
                            anchors.centerIn: parent
                            visible: parent.count === 0
                            text: qsTr("No networks found.\nWi-Fi may be disabled.")
                            horizontalAlignment: Text.AlignHCenter
                            color: theme.colors.muted || theme.foreground
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Button {
                            text: qsTr("Clear samples")
                            Material.roundedScale: theme.radius
                            onClicked: backend.clearSamples()
                        }
                        Item { Layout.fillWidth: true }
                        Label { text: qsTr("Samples: %1").arg(backend.samples.length); color: theme.colors.muted || theme.foreground; font.pixelSize: 12 }
                    }
                }
            }
        }

        // Help overlay
        Rectangle {
            anchors.fill: parent
            visible: win.showHelp
            color: Qt.rgba(0, 0, 0, 0.45)
            MouseArea { anchors.fill: parent; onClicked: win.showHelp = false }
            Rectangle {
                width: Math.min(640, parent.width - 80)
                height: helpCol.implicitHeight + 40
                anchors.centerIn: parent
                radius: theme.radius
                color: theme.background
                border.color: theme.colors.selection
                ColumnLayout {
                    id: helpCol
                    anchors.fill: parent
                    anchors.margins: 20
                    spacing: 8
                    Label { text: qsTr("WiFi Heatmap – shortcuts"); font.pixelSize: 20; font.bold: true }
                    Label { text: qsTr("R  – rescan networks\nS  – toggle simulation/measurements view\n1/2/3 – switch floor (Keller / 1. OG / Dachboden)\nC  – clear measurement samples\nClick the 2D floor plan – record a signal measurement at that exact point\nLeft drag – orbit camera   Scroll – zoom\nQ – quit\n? / F1 – this help"); wrapMode: Text.Wrap; Layout.fillWidth: true }
                    Label { text: qsTr("The 3D model shows a 10×10 m house (3 floors, 2.5 m each) with a saddle roof. The heatmap is a computed RF model (log-distance + floor attenuation) blended with your real measurements. Access points are placed at defaults (router on 1st floor center, attic repeater on top) and can be dragged to new positions in the 2D floor plan. Sessions are saved automatically to ~/.config/wifiheatmap/session.json."); wrapMode: Text.Wrap; Layout.fillWidth: true; color: theme.colors.dark_foreground || theme.foreground; font.pixelSize: 12 }
                    Button { text: qsTr("Close"); onClicked: win.showHelp = false; Material.roundedScale: theme.radius }
                }
            }
        }
    }
}
