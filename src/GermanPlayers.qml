import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// The German players of one game, one line each: name and team, then what
// they did in this game, or why there is nothing to show yet.
ColumnLayout {
    id: section
    property var players: []
    readonly property real u: Qt.application.font.pixelSize
    spacing: 6

    function signed(n) {
        const text = Number(Math.abs(n)).toLocaleString(Qt.locale(), 'f', 0)
        // Plus-minus always carries a sign, so a lone 0 still reads as one.
        return n > 0 ? "+" + text : n < 0 ? "−" + text : "±" + text
    }

    function positionName(code) {
        if (code === "G")
            return qsTr("Goalie")
        if (code === "D")
            return qsTr("Defenseman")
        return qsTr("Forward")
    }

    function statsText(p) {
        translator.language
        switch (p.status) {
        case "upcoming":
            return positionName(p.position)
        case "loading":
            return "…"
        case "out":
            return qsTr("Not in the lineup")
        case "backup":
            return qsTr("Backup, did not play")
        }
        if (p.goalie) {
            let text = qsTr("%1 of %2 saved").arg(p.saves).arg(p.shotsAgainst)
            if (p.decision === "W")
                text += " · " + qsTr("Win")
            else if (p.decision === "L")
                text += " · " + qsTr("Loss")
            else if (p.decision === "O")
                text += " · " + qsTr("OT loss")
            return text
        }
        return [qsTr("%1 G, %2 A").arg(p.goals).arg(p.assists),
                signed(p.plusMinus),
                qsTr("%n shots", "", p.shots),
                qsTr("TOI %1").arg(p.toi)].join("  ·  ")
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: 1
        color: "#2e2e34"
    }

    Label {
        text: qsTr("German players")
        color: "#9a9aa0"
        font.pixelSize: Math.round(section.u * 0.86)
        font.bold: true
    }

    Repeater {
        model: section.players

        RowLayout {
            id: line
            required property var modelData
            // A point or a win is the news of the night, so it reads brighter.
            readonly property bool scored: modelData.status === "played"
                                           && (modelData.goalie ? modelData.decision === "W"
                                                                : modelData.goals + modelData.assists > 0)
            Layout.fillWidth: true
            spacing: 8

            Label {
                text: line.modelData.name
                color: "#f4f4f5"
                font.bold: line.scored
            }
            Label {
                text: line.modelData.team
                color: "#8a8a91"
                font.pixelSize: Math.round(section.u * 0.86)
            }
            Label {
                Layout.fillWidth: true
                text: section.statsText(line.modelData)
                color: line.scored ? "#f4f4f5" : "#c4c4ca"
                horizontalAlignment: Text.AlignRight
                wrapMode: Text.Wrap
            }
        }
    }
}
