import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// The goals of one game, period by period: who scored, who assisted, when,
// and the score after each goal. Opens over the window from a game card.
Rectangle {
    id: detail
    // The game as the card shows it, and what the backend has loaded of it.
    property var game
    property var info: ({})
    signal close()

    readonly property real u: Qt.application.font.pixelSize
    readonly property bool started: game.away.score >= 0
    color: "#cc000000"

    MouseArea { anchors.fill: parent; onClicked: detail.close() }

    function periodName(p) {
        translator.language
        if (p.type === "OT")
            return qsTr("Overtime")
        if (p.type === "SO")
            return qsTr("Shootout")
        return qsTr("Period %1").arg(p.number)
    }

    // What was special about a goal; plain even-strength goals say nothing.
    function situation(goal) {
        translator.language
        if (goal.modifier === "penalty-shot")
            return qsTr("Penalty shot")
        if (goal.modifier === "empty-net")
            return qsTr("Empty net")
        if (goal.strength === "pp")
            return qsTr("Power play")
        if (goal.strength === "sh")
            return qsTr("Short-handed")
        return ""
    }

    function assistText(goal) {
        translator.language
        return goal.assists.length > 0
            ? qsTr("Assists: %1").arg(goal.assists.join(", "))
            : qsTr("Unassisted")
    }

    function number(n) { return Number(n).toLocaleString(Qt.locale(), 'f', 0) }

    // A goal names its team by abbreviation; the crest comes from the game.
    function logoOf(abbrev) {
        return abbrev === game.home.abbrev ? game.home.logo : game.away.logo
    }

    component Crest: Image {
        required property string logo
        property real size: Math.round(detail.u * 2.4)
        source: logo
        sourceSize.width: size
        sourceSize.height: size
        Layout.preferredWidth: size
        Layout.preferredHeight: size
        fillMode: Image.PreserveAspectFit
        asynchronous: true
    }

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(parent.width - 40, 520)
        height: Math.min(parent.height - 40, content.implicitHeight + 40)
        radius: theme.radius
        color: "#18181b"
        border.color: "#26262b"

        // Swallows clicks, so only the dimmed area around closes the view.
        MouseArea { anchors.fill: parent }

        ColumnLayout {
            id: content
            anchors.fill: parent
            anchors.margins: 20
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Crest {
                    logo: detail.game.away.logo
                    size: Math.round(detail.u * 3.2)
                }
                Label {
                    text: detail.game.away.abbrev
                    font.pixelSize: Math.round(detail.u * 1.3)
                    font.bold: true
                    color: "#f4f4f5"
                }
                Label {
                    visible: detail.started
                    text: detail.number(detail.game.away.score) + " : " + detail.number(detail.game.home.score)
                    font.pixelSize: Math.round(detail.u * 1.85)
                    font.bold: true
                    font.features: { "tnum": 1 }
                    color: "#f4f4f5"
                    Layout.leftMargin: 8
                    Layout.rightMargin: 8
                }
                Label {
                    text: detail.game.home.abbrev
                    font.pixelSize: Math.round(detail.u * 1.3)
                    font.bold: true
                    color: "#f4f4f5"
                }
                Crest {
                    logo: detail.game.home.logo
                    size: Math.round(detail.u * 3.2)
                }
                Item { Layout.fillWidth: true }
                ToolButton {
                    text: "✕"
                    onClicked: detail.close()
                    Accessible.name: qsTr("Close")
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Close")
                }
            }

            BusyIndicator {
                Layout.alignment: Qt.AlignHCenter
                visible: !!detail.info.loading
                running: visible
            }

            Label {
                Layout.fillWidth: true
                visible: !!detail.info.failed
                text: {
                    translator.language
                    return qsTr("The goals could not be loaded.") + " " + qsTr("Puck tries again on its own, or press R.")
                }
                wrapMode: Text.Wrap
                color: "#d9534f"
            }

            Label {
                Layout.fillWidth: true
                visible: !detail.info.loading && !detail.info.failed && (detail.info.periods || []).length === 0
                text: {
                    translator.language
                    return qsTr("No goals yet.")
                }
                color: "#9a9aa0"
            }

            Flickable {
                id: list
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredHeight: goals.implicitHeight
                visible: (detail.info.periods || []).length > 0
                clip: true
                contentWidth: width
                contentHeight: goals.implicitHeight
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}

                ColumnLayout {
                    id: goals
                    width: list.width
                    spacing: 10

                    Repeater {
                        model: detail.info.periods || []

                        ColumnLayout {
                            id: period
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 8

                            Label {
                                text: detail.periodName(period.modelData)
                                color: "#9a9aa0"
                                font.bold: true
                                font.pixelSize: Math.round(detail.u * 0.86)
                                font.capitalization: Font.AllUppercase
                            }

                            Repeater {
                                model: period.modelData.goals

                                RowLayout {
                                    id: goal
                                    required property var modelData
                                    Layout.fillWidth: true
                                    spacing: 12

                                    Label {
                                        text: goal.modelData.time
                                        color: "#9a9aa0"
                                        font.features: { "tnum": 1 }
                                        Layout.preferredWidth: Math.round(detail.u * 3)
                                        Layout.alignment: Qt.AlignTop
                                    }
                                    RowLayout {
                                        Layout.preferredWidth: Math.round(detail.u * 6)
                                        Layout.alignment: Qt.AlignTop
                                        spacing: 6
                                        Crest {
                                            logo: detail.logoOf(goal.modelData.team)
                                            size: Math.round(detail.u * 1.9)
                                        }
                                        Label {
                                            text: goal.modelData.team
                                            font.bold: true
                                            color: "#f4f4f5"
                                        }
                                    }
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2

                                        Label {
                                            Layout.fillWidth: true
                                            text: goal.modelData.scorer + " (" + detail.number(goal.modelData.goalsToDate) + ")"
                                            color: "#f4f4f5"
                                            wrapMode: Text.Wrap
                                        }
                                        Label {
                                            Layout.fillWidth: true
                                            text: detail.assistText(goal.modelData)
                                            color: "#9a9aa0"
                                            font.pixelSize: Math.round(detail.u * 0.86)
                                            wrapMode: Text.Wrap
                                        }
                                        Label {
                                            Layout.fillWidth: true
                                            readonly property string note: detail.situation(goal.modelData)
                                            visible: note !== ""
                                            text: note
                                            color: theme.accent
                                            font.pixelSize: Math.round(detail.u * 0.86)
                                        }
                                    }
                                    Label {
                                        text: detail.number(goal.modelData.away) + " : " + detail.number(goal.modelData.home)
                                        font.bold: true
                                        font.features: { "tnum": 1 }
                                        color: "#c4c4ca"
                                        horizontalAlignment: Text.AlignRight
                                        Layout.alignment: Qt.AlignTop
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
