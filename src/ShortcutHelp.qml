import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// The ? overlay: every shortcut the window knows.
Rectangle {
    id: help
    signal close()
    color: "#cc000000"

    MouseArea { anchors.fill: parent; onClicked: help.close() }

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(parent.width - 40, 440)
        height: content.implicitHeight + 40
        radius: theme.radius
        color: "#18181b"
        border.color: "#26262b"

        ColumnLayout {
            id: content
            anchors.fill: parent
            anchors.margins: 20
            spacing: 10

            Label {
                text: qsTr("Keyboard shortcuts")
                font.pixelSize: 18
                font.bold: true
                color: "#f4f4f5"
            }

            Repeater {
                model: [
                    ["← / H", qsTr("Previous day")],
                    ["→ / L", qsTr("Next day")],
                    ["T", qsTr("Current game day")],
                    ["N", qsTr("Next game day")],
                    ["↑ ↓ / J K", qsTr("Scroll")],
                    ["Space / R", qsTr("Refresh")],
                    ["Enter", qsTr("Show the goals of a game")],
                    ["S", qsTr("Statistics")],
                    ["Esc", qsTr("Close")],
                    ["?", qsTr("Show or hide shortcuts")],
                    ["Q", qsTr("Quit")]
                ]
                RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 16
                    Rectangle {
                        Layout.preferredWidth: 104
                        Layout.preferredHeight: 26
                        radius: Math.min(4, theme.radius)
                        color: "#26262b"
                        Label {
                            anchors.centerIn: parent
                            text: modelData[0]
                            color: "#f4f4f5"
                            font.bold: true
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        text: modelData[1]
                        color: "#c4c4ca"
                        wrapMode: Text.Wrap
                    }
                }
            }
        }
    }
}
