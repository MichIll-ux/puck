import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// One game: status on top, away team over home team, venue and shots below,
// then the German players of both teams.
Rectangle {
    id: card
    property var game
    // A game that has started has goals to show; a click or Enter opens them.
    signal clicked()

    readonly property real u: Qt.application.font.pixelSize
    readonly property bool live: game.state === "LIVE" || game.state === "CRIT"
    readonly property bool done: game.state === "OFF" || game.state === "FINAL"
    readonly property bool started: game.away.score >= 0

    implicitHeight: content.implicitHeight + 28
    radius: theme.radius
    color: "#18181b"
    border.width: live || activeFocus ? 2 : 1
    border.color: live || activeFocus ? theme.accent
                : hover.hovered && started ? "#4a4a52" : "#2e2e34"

    activeFocusOnTab: started
    Accessible.role: Accessible.Button
    Accessible.name: game.away.abbrev + " " + game.home.abbrev
    Accessible.onPressAction: if (started) clicked()
    Keys.onReturnPressed: if (started) clicked()
    Keys.onEnterPressed: if (started) clicked()

    HoverHandler {
        id: hover
        cursorShape: card.started ? Qt.PointingHandCursor : Qt.ArrowCursor
    }
    TapHandler {
        enabled: card.started
        onTapped: card.clicked()
    }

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

    function number(n) { return Number(n).toLocaleString(Qt.locale(), 'f', 0) }

    ColumnLayout {
        id: content
        anchors.fill: parent
        anchors.margins: 14
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            // A steady mark; the status text beside it says "live" in words.
            Rectangle {
                visible: card.live
                width: 8; height: 8; radius: 4
                color: theme.accent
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
                // In a finished game the loser steps back in color, not in
                // opacity, so every text keeps its contrast.
                readonly property bool lost: card.done && modelData.score < other.score

                Layout.fillWidth: true
                spacing: 12

                Image {
                    source: row.modelData.logo
                    sourceSize.width: Math.round(card.u * 2.9)
                    sourceSize.height: Math.round(card.u * 2.9)
                    Layout.preferredWidth: Math.round(card.u * 2.9)
                    Layout.preferredHeight: Math.round(card.u * 2.9)
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                    opacity: row.lost ? 0.6 : 1
                }
                Label {
                    text: row.modelData.abbrev
                    font.pixelSize: Math.round(card.u * 1.3)
                    font.bold: true
                    color: row.lost ? "#8a8a91" : "#f4f4f5"
                    Layout.preferredWidth: Math.round(card.u * 3.4)
                }
                Label {
                    Layout.fillWidth: true
                    text: row.modelData.name
                    color: row.lost ? "#8a8a91" : "#c4c4ca"
                    elide: Text.ElideRight
                }
                Label {
                    visible: card.started
                    text: card.number(row.modelData.score)
                    font.pixelSize: Math.round(card.u * 1.85)
                    font.bold: true
                    // Tabular digits keep 0 and 7 in the same column.
                    font.features: { "tnum": 1 }
                    color: row.lost ? "#8a8a91" : "#f4f4f5"
                    horizontalAlignment: Text.AlignRight
                    Layout.preferredWidth: Math.round(card.u * 2.6)
                }
            }
        }

        Label {
            Layout.fillWidth: true
            text: {
                translator.language
                let parts = [card.game.venue]
                if (card.started && card.game.away.sog >= 0)
                    parts.push(qsTr("Shots %1:%2").arg(card.number(card.game.away.sog)).arg(card.number(card.game.home.sog)))
                return parts.join("  ·  ")
            }
            color: "#8a8a91"
            font.pixelSize: Math.round(card.u * 0.86)
            elide: Text.ElideRight
        }

        GermanPlayers {
            Layout.fillWidth: true
            Layout.topMargin: 4
            visible: card.game.germans.length > 0
            players: card.game.germans
        }

        // Rows share the tallest card's height; this keeps the content at the top.
        Item { Layout.fillHeight: true }
    }
}
