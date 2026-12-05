import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 960
    height: 720
    minimumWidth: 480
    minimumHeight: 420
    visible: true
    title: "Puck"
    color: "#0e0e10"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property bool helpVisible: false
    readonly property var emptyGame: ({away: {abbrev: "", score: -1}, home: {abbrev: "", score: -1}})
    // The game whose goals are open, 0 for none. The game itself is looked up
    // in the loaded games, so the view follows a live game's score.
    property double detailId: 0
    readonly property var detailGame: {
        if (detailId === 0)
            return undefined
        for (const g of backend.games) {
            if (g.id === detailId)
                return g
        }
        return undefined
    }

    // The statistics center covers the window like the goals do; opening
    // one closes the other.
    property bool statsVisible: false

    function openStats() {
        closeDetail()
        statsVisible = true
        backend.loadStats()
        if (stats.ahlTab)
            backend.loadAhl()
    }

    // Reloads what the open tab shows.
    function refreshStats() {
        if (stats.ahlTab)
            backend.loadAhl(true)
        else
            backend.loadStats(true)
    }

    function closeStats() { statsVisible = false }

    function openDetail(id) {
        statsVisible = false
        detailId = id
        backend.showDetail(id)
    }

    function closeDetail() {
        detailId = 0
        backend.closeDetail()
    }

    // Paging to another day leaves the game behind.
    Connections {
        target: backend
        function onGamesChanged() {
            if (win.detailId !== 0 && !win.detailGame)
                win.closeDetail()
        }
    }
    // Every size follows the application font, so a larger system font
    // grows the whole window instead of clipping the cards.
    readonly property real u: Qt.application.font.pixelSize

    function scrollBy(delta) {
        scroller.contentY = Math.max(0, Math.min(scroller.contentHeight - scroller.height, scroller.contentY + delta))
    }

    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut {
        sequence: "Esc"
        context: Qt.ApplicationShortcut
        enabled: win.helpVisible || win.detailId !== 0 || win.statsVisible
        onActivated: {
            if (win.helpVisible)
                win.helpVisible = false
            else if (win.statsVisible)
                win.closeStats()
            else
                win.closeDetail()
        }
    }
    Shortcut { sequence: "Q"; context: Qt.ApplicationShortcut; onActivated: Qt.quit() }
    Shortcut { sequence: "S"; context: Qt.ApplicationShortcut; onActivated: win.statsVisible ? win.closeStats() : win.openStats() }
    // With the statistics open, the keys act on them: refresh reloads them,
    // left and right change the tab, up and down scroll the list.
    Shortcut {
        sequences: ["Space", "R"]
        context: Qt.ApplicationShortcut
        onActivated: win.statsVisible ? win.refreshStats() : backend.refresh()
    }
    Shortcut {
        sequences: ["Left", "H"]
        context: Qt.ApplicationShortcut
        onActivated: win.statsVisible ? stats.step(-1) : backend.previousDay()
    }
    Shortcut {
        sequences: ["Right", "L"]
        context: Qt.ApplicationShortcut
        onActivated: win.statsVisible ? stats.step(1) : backend.nextDay()
    }
    Shortcut { sequence: "T"; context: Qt.ApplicationShortcut; enabled: !win.statsVisible; onActivated: backend.currentDay() }
    Shortcut { sequence: "N"; context: Qt.ApplicationShortcut; enabled: !win.statsVisible; onActivated: backend.showNextGameDay() }
    Shortcut {
        sequences: ["Down", "J"]
        context: Qt.ApplicationShortcut
        onActivated: win.statsVisible ? stats.scrollBy(win.u * 6) : win.scrollBy(win.u * 6)
    }
    Shortcut {
        sequences: ["Up", "K"]
        context: Qt.ApplicationShortcut
        onActivated: win.statsVisible ? stats.scrollBy(-win.u * 6) : win.scrollBy(-win.u * 6)
    }
    Shortcut {
        sequence: "PgDown"
        context: Qt.ApplicationShortcut
        onActivated: win.statsVisible ? stats.scrollBy(win.height * 0.7) : win.scrollBy(scroller.height * 0.9)
    }
    Shortcut {
        sequence: "PgUp"
        context: Qt.ApplicationShortcut
        onActivated: win.statsVisible ? stats.scrollBy(-win.height * 0.7) : win.scrollBy(-scroller.height * 0.9)
    }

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

            // Previous and next sit together before the date, so they stay
            // put while the date's length changes.
            RowLayout {
                Layout.fillWidth: true
                spacing: 4

                ToolButton {
                    icon.source: "qrc:/chevron-left.svg"
                    icon.color: "#c4c4ca"
                    enabled: !!backend.date
                    onClicked: backend.previousDay()
                    Accessible.name: qsTr("Previous day")
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Previous day")
                }
                ToolButton {
                    icon.source: "qrc:/chevron-right.svg"
                    icon.color: "#c4c4ca"
                    enabled: !!backend.date
                    onClicked: backend.nextDay()
                    Accessible.name: qsTr("Next day")
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Next day")
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 8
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
                        font.pixelSize: Math.round(win.u * 1.7)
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
                    Layout.preferredWidth: win.u * 2.3
                    Layout.preferredHeight: win.u * 2.3
                }

                ToolButton {
                    icon.source: "qrc:/stats.svg"
                    icon.color: "#c4c4ca"
                    onClicked: win.openStats()
                    Accessible.name: qsTr("Statistics")
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Statistics")
                }
                ToolButton {
                    icon.source: "qrc:/refresh.svg"
                    icon.color: "#c4c4ca"
                    onClicked: backend.refresh()
                    Accessible.name: qsTr("Refresh")
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Refresh")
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
                    text: backend.error + " " + qsTr("Puck tries again on its own, or press R.")
                    wrapMode: Text.Wrap
                    color: "#f4f4f5"
                }
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                // Cards in a row share the height of the tallest, so a game with
                // German players makes its neighbour grow rather than overlap.
                Flickable {
                    id: scroller
                    anchors.fill: parent
                    clip: true
                    contentWidth: width
                    contentHeight: cards.implicitHeight
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: ScrollBar {}

                    GridLayout {
                        id: cards
                        width: scroller.width
                        columns: Math.max(1, Math.floor(width / 420))
                        rowSpacing: 12
                        columnSpacing: 12

                        Repeater {
                            model: backend.games
                            GameCard {
                                required property var modelData
                                game: modelData
                                onClicked: win.openDetail(modelData.id)
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Layout.preferredWidth: (cards.width - (cards.columns - 1) * cards.columnSpacing) / cards.columns
                            }
                        }
                    }
                }

                // An empty day points to the next one with games.
                ColumnLayout {
                    anchors.centerIn: parent
                    visible: backend.games.length === 0 && !!backend.date && !backend.loading
                    spacing: 12

                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("No NHL games on this day.")
                        color: "#9a9aa0"
                        font.pixelSize: Math.round(win.u * 1.3)
                    }
                    Button {
                        Layout.alignment: Qt.AlignHCenter
                        visible: !!backend.nextGameDay
                        // The one action on an empty day, filled with the accent.
                        // Material's own fill doesn't show here, so it is drawn.
                        id: nextButton
                        leftPadding: 20
                        rightPadding: 20
                        Material.foreground: theme.accentForeground
                        background: Rectangle {
                            implicitHeight: 40
                            radius: Math.min(4, theme.radius)
                            color: nextButton.down ? Qt.darker(theme.accent, 1.25)
                                 : nextButton.hovered || nextButton.visualFocus ? Qt.lighter(theme.accent, 1.1)
                                 : theme.accent
                        }
                        text: {
                            translator.language
                            return backend.nextGameDay
                                ? qsTr("Next game day: %1").arg(backend.nextGameDay.toLocaleDateString(Qt.locale(), "ddd d. MMM"))
                                : ""
                        }
                        onClicked: backend.showNextGameDay()
                    }
                }

            }

            Label {
                Layout.fillWidth: true
                text: qsTr("← → change day  ·  T current game day  ·  ? shortcuts")
                color: "#8a8a91"
                font.pixelSize: Math.round(win.u * 0.86)
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
            }
        }

        GameDetail {
            anchors.fill: parent
            visible: !!win.detailGame
            // Only built while a game is open, so it never reads a missing one.
            game: win.detailGame ? win.detailGame : emptyGame
            info: backend.detail
            onClose: win.closeDetail()
        }

        StatsCenter {
            id: stats
            anchors.fill: parent
            visible: win.statsVisible
            stats: backend.stats
            ahl: backend.ahl
            onClose: win.closeStats()
            onRefresh: win.refreshStats()
            onAhlRequested: backend.loadAhl()
        }

        ShortcutHelp {
            anchors.fill: parent
            visible: win.helpVisible
            onClose: win.helpVisible = false
        }
    }
}
