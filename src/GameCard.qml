import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// One game: status on top, away team over home team, venue below.
Rectangle {
    id: card
    property var game

    readonly property bool live: game.state === "LIVE" || game.state === "CRIT"
    readonly property bool done: game.state === "OFF" || game.state === "FINAL"
    readonly property bool started: game.away.score >= 0

    radius: theme.radius
    color: "#18181b"
    border.width: live ? 2 : 1
    border.color: live ? theme.accent : "#26262b"

    function periodName(g) {
        if (g.periodType === "OT")
            return qsTr("Overtime")
        if (g.periodType === "SO")
            return qsTr("Shootout")
        return qsTr("Period %1").arg(g.period)
    }

    function statusText(g) {
        translator.language
        if (g.scheduleState === "PPD")
            return qsTr("Postponed")
        if (g.scheduleState === "SUSP")
            return qsTr("Suspended")
        if (live) {
            if (g.intermission)
                return qsTr("Intermission after %1").arg(periodName(g))
            return qsTr("%1 · %2 left").arg(periodName(g)).arg(g.timeRemaining)
        }
        if (done) {
            if (g.lastPeriodType === "OT")
                return qsTr("Final (OT)")
            if (g.lastPeriodType === "SO")
                return qsTr("Final (SO)")
            return qsTr("Final")
        }
        // Scheduled games show their start in the local time zone, with the
        // weekday, since evening games in North America start after midnight
        // in Europe.
        return qsTr("Starts %1").arg(g.start.toLocaleString(Qt.locale(), "ddd " + Qt.locale().timeFormat(Locale.ShortFormat)))
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Rectangle {
                visible: card.live
                width: 8; height: 8; radius: 4
                color: theme.accent
                SequentialAnimation on opacity {
                    running: card.live
                    loops: Animation.Infinite
                    NumberAnimation { to: 0.25; duration: 700 }
                    NumberAnimation { to: 1; duration: 700 }
                }
            }
            Label {
                Layout.fillWidth: true
                text: card.statusText(card.game)
                color: card.live ? theme.accent : "#9a9aa0"
                font.bold: card.live
                elide: Text.ElideRight
            }
        }

        Repeater {
            model: [card.game.away, card.game.home]

            RowLayout {
                id: row
                required property var modelData
                required property int index
                readonly property var other: index === 0 ? card.game.home : card.game.away
                // In a finished game the loser fades back so the winner reads first.
                readonly property bool lost: card.done && modelData.score < other.score

                Layout.fillWidth: true
                spacing: 12
                opacity: lost ? 0.55 : 1

                Image {
                    source: row.modelData.logo
                    sourceSize.width: 40
                    sourceSize.height: 40
                    Layout.preferredWidth: 40
                    Layout.preferredHeight: 40
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                }
                Label {
                    text: row.modelData.abbrev
                    font.pixelSize: 18
                    font.bold: true
                    color: "#f4f4f5"
                    Layout.preferredWidth: 48
                }
                Label {
                    Layout.fillWidth: true
                    text: row.modelData.name
                    color: "#c4c4ca"
                    elide: Text.ElideRight
                }
                Label {
                    visible: card.started && row.modelData.sog >= 0
                    text: qsTr("%1 SOG").arg(Number(row.modelData.sog).toLocaleString(Qt.locale(), 'f', 0))
                    color: "#6b6b72"
                    font.pixelSize: 12
                }
                Label {
                    visible: card.started
                    text: Number(row.modelData.score).toLocaleString(Qt.locale(), 'f', 0)
                    font.pixelSize: 26
                    font.bold: true
                    color: "#f4f4f5"
                    horizontalAlignment: Text.AlignRight
                    Layout.preferredWidth: 36
                }
            }
        }

        Label {
            Layout.fillWidth: true
            text: card.game.venue
            color: "#6b6b72"
            font.pixelSize: 12
            elide: Text.ElideRight
        }
    }
}
