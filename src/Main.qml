import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 960
    height: 680
    minimumWidth: 480
    minimumHeight: 420
    visible: true
    title: "Puck"
    color: "#0e0e10"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property bool helpVisible: false

    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequence: "Esc"; context: Qt.ApplicationShortcut; enabled: win.helpVisible; onActivated: win.helpVisible = false }
    Shortcut { sequence: "Q"; context: Qt.ApplicationShortcut; onActivated: Qt.quit() }
    Shortcut { sequences: ["Space", "R"]; context: Qt.ApplicationShortcut; onActivated: backend.refresh() }
    Shortcut { sequences: ["Left", "H"]; context: Qt.ApplicationShortcut; onActivated: backend.previousDay() }
    Shortcut { sequences: ["Right", "L"]; context: Qt.ApplicationShortcut; onActivated: backend.nextDay() }
    Shortcut { sequence: "T"; context: Qt.ApplicationShortcut; onActivated: backend.currentDay() }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 20
            spacing: 16

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ToolButton {
                    text: "‹"
                    font.pixelSize: 28
                    enabled: !!backend.date
                    onClicked: backend.previousDay()
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Previous day")
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Label {
                        Layout.fillWidth: true
                        // Reads translator.language so the date re-renders in
                        // the new language on a switch.
                        text: {
                            translator.language
                            return backend.date
                                ? backend.date.toLocaleDateString(Qt.locale(), Locale.LongFormat)
                                : qsTr("Loading games…")
                        }
                        font.pixelSize: 24
                        font.bold: true
                        elide: Text.ElideRight
                        color: "#f4f4f5"
                    }
                    Label {
                        Layout.fillWidth: true
                        text: {
                            translator.language
                            let parts = []
                            if (backend.isCurrentDay)
                                parts.push(qsTr("Current game day"))
                            if (backend.games.length > 0)
                                parts.push(qsTr("%n games", "", backend.games.length))
                            if (backend.updated)
                                parts.push(qsTr("Updated %1").arg(backend.updated.toLocaleTimeString(Qt.locale(), Locale.ShortFormat)))
                            return parts.join("  ·  ")
                        }
                        color: "#9a9aa0"
                        elide: Text.ElideRight
                    }
                }

                BusyIndicator {
                    running: backend.loading
                    visible: running
                    Layout.preferredWidth: 32
                    Layout.preferredHeight: 32
                }

                ToolButton {
                    icon.source: "qrc:/refresh.svg"
                    icon.color: "#c4c4ca"
                    onClicked: backend.refresh()
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Refresh")
                }

                ToolButton {
                    text: "›"
                    font.pixelSize: 28
                    enabled: !!backend.date
                    onClicked: backend.nextDay()
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Next day")
                }
            }

            // A failed load says so; whatever was loaded before stays visible.
            Rectangle {
                Layout.fillWidth: true
                visible: backend.error !== ""
                implicitHeight: errorLabel.implicitHeight + 20
                radius: Math.min(4, theme.radius)
                color: "#3a1418"
                border.color: "#d9534f"

                Label {
                    id: errorLabel
                    anchors.fill: parent
                    anchors.margins: 10
                    text: backend.error + "  " + qsTr("Press R to try again.")
                    wrapMode: Text.Wrap
                    color: "#f4f4f5"
                }
            }

            GridView {
                id: grid
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true

                readonly property int columns: Math.max(1, Math.floor(width / 420))
                cellWidth: Math.floor(width / columns)
                cellHeight: 176
                model: backend.games
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}

                delegate: Item {
                    width: grid.cellWidth
                    height: grid.cellHeight
                    GameCard {
                        anchors.fill: parent
                        anchors.margins: 6
                        game: modelData
                    }
                }

                Label {
                    anchors.centerIn: parent
                    visible: grid.count === 0 && !!backend.date && !backend.loading
                    text: qsTr("No NHL games on this day.")
                    color: "#9a9aa0"
                    font.pixelSize: 18
                }
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("← → change day  ·  T current game day  ·  ? shortcuts")
                color: "#6b6b72"
                font.pixelSize: 12
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
            }
        }

        ShortcutHelp {
            anchors.fill: parent
            visible: win.helpVisible
            onClose: win.helpVisible = false
        }
    }
}
