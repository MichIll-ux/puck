import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// The statistics center: both conference tables, the top 50 in points, goals
// and assists, and the top 10 goalies. Opens over the window with S.
Rectangle {
    id: center
    // backend.stats: east, west, goals, assists, goalies, loading, failed.
    property var stats: ({})
    // backend.ahl: skaters, goalies, season, loading, failed.
    property var ahl: ({})
    signal close()
    signal refresh()
    // The AHL numbers are large, so they are asked for once their tab opens.
    signal ahlRequested()

    readonly property real u: Qt.application.font.pixelSize
    readonly property int tabCount: 6
    readonly property int ahlIndex: 5
    readonly property bool ahlTab: tabs.currentIndex === ahlIndex
    property alias currentIndex: tabs.currentIndex
    readonly property bool loading: ahlTab ? !!ahl.loading : !!stats.loading
    readonly property bool failed: ahlTab ? !!ahl.failed : !!stats.failed
    color: "#cc000000"

    MouseArea { anchors.fill: parent; onClicked: center.close() }

    function step(by) {
        tabs.currentIndex = (tabs.currentIndex + by + tabCount) % tabCount
    }

    // The keyboard scrolls whichever list is showing.
    function scrollBy(delta) {
        const view = pages.children[tabs.currentIndex]
        if (view && view.scrollBy)
            view.scrollBy(delta)
    }

    function number(n) { return Number(n).toLocaleString(Qt.locale(), 'f', 0) }
    function decimal(n, digits) { return Number(n).toLocaleString(Qt.locale(), 'f', digits) }
    function signed(n) {
        const text = number(Math.abs(n))
        return n > 0 ? "+" + text : n < 0 ? "−" + text : "0"
    }

    // One cell of a table; numbers line up on their right edge.
    component Cell: Label {
        property real span: 3
        Layout.preferredWidth: Math.round(center.u * span)
        horizontalAlignment: Text.AlignRight
        font.features: { "tnum": 1 }
        color: "#c4c4ca"
    }

    component HeadCell: Cell {
        color: "#9a9aa0"
        font.bold: true
        font.pixelSize: Math.round(center.u * 0.86)
    }

    component Crest: Image {
        required property string logo
        readonly property real size: Math.round(center.u * 1.9)
        source: logo
        sourceSize.width: size
        sourceSize.height: size
        Layout.preferredWidth: size
        Layout.preferredHeight: size
        fillMode: Image.PreserveAspectFit
        asynchronous: true
    }

    // A rank, a crest, a name with its team, then whatever columns follow.
    component Line: RowLayout {
        property bool highlighted: false
        Layout.fillWidth: true
        spacing: 10
    }

    // One scrolling page; the pages below fill it with rows.
    component Page: Flickable {
        id: page
        default property alias body: column.data
        clip: true
        contentWidth: width
        contentHeight: column.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        function scrollBy(delta) {
            contentY = Math.max(0, Math.min(Math.max(0, contentHeight - height), contentY + delta))
        }

        ColumnLayout {
            id: column
            width: page.width - 14
            spacing: 4
        }
    }

    // A table of one conference.
    component Conference: ColumnLayout {
        id: table
        property string title
        property var rows: []
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignTop
        spacing: 2

        Label {
            text: table.title
            font.bold: true
            font.pixelSize: Math.round(center.u * 1.15)
            color: "#f4f4f5"
            Layout.bottomMargin: 6
        }
        Line {
            Cell { span: 1.6; text: "#"; color: "#9a9aa0"; font.bold: true; font.pixelSize: Math.round(center.u * 0.86) }
            Item { Layout.fillWidth: true }
            HeadCell { span: 2.2; text: qsTr("GP") }
            HeadCell { span: 2.2; text: qsTr("W") }
            HeadCell { span: 2.2; text: qsTr("L") }
            HeadCell { span: 2.2; text: qsTr("OTL") }
            HeadCell { span: 2.6; text: qsTr("PTS") }
            HeadCell { span: 3; text: qsTr("Diff") }
        }
        Repeater {
            model: table.rows
            Line {
                id: row
                required property var modelData
                Rectangle {
                    // A thin mark for the teams in a playoff position.
                    Layout.preferredWidth: 3
                    Layout.preferredHeight: Math.round(center.u * 1.9)
                    radius: 1.5
                    color: row.modelData.playoff ? theme.accent : "transparent"
                }
                Cell { span: 1.3; text: center.number(row.modelData.rank); color: "#9a9aa0" }
                Crest { logo: row.modelData.logo }
                Label {
                    Layout.fillWidth: true
                    text: row.modelData.name
                    color: "#f4f4f5"
                    elide: Text.ElideRight
                }
                Cell { span: 2.2; text: center.number(row.modelData.gp) }
                Cell { span: 2.2; text: center.number(row.modelData.w) }
                Cell { span: 2.2; text: center.number(row.modelData.l) }
                Cell { span: 2.2; text: center.number(row.modelData.otl) }
                Cell { span: 2.6; text: center.number(row.modelData.pts); color: "#f4f4f5"; font.bold: true }
                Cell { span: 3; text: center.signed(row.modelData.diff) }
            }
        }
    }

    // A ranking of players by one number.
    component Leaders: Page {
        id: leaders
        property var rows: []
        property string heading
        property string unit

        Label {
            text: leaders.heading
            font.bold: true
            font.pixelSize: Math.round(center.u * 1.15)
            color: "#f4f4f5"
            Layout.bottomMargin: 6
        }
        Repeater {
            model: leaders.rows
            Line {
                id: row
                required property var modelData
                Cell { span: 2; text: center.number(row.modelData.rank); color: "#9a9aa0" }
                Crest { logo: row.modelData.logo }
                Label {
                    Layout.fillWidth: true
                    text: row.modelData.name
                    color: "#f4f4f5"
                    elide: Text.ElideRight
                }
                Label {
                    text: row.modelData.team
                    color: "#9a9aa0"
                    Layout.preferredWidth: Math.round(center.u * 3.4)
                }
                Cell { span: 3; text: center.number(row.modelData.value); color: "#f4f4f5"; font.bold: true }
            }
        }
    }

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(parent.width - 40, 1000)
        height: parent.height - 40
        radius: theme.radius
        color: "#18181b"
        border.color: "#26262b"

        // Swallows clicks, so only the dimmed area around closes the view.
        MouseArea { anchors.fill: parent }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 20
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Statistics")
                    font.pixelSize: Math.round(center.u * 1.3)
                    font.bold: true
                    color: "#f4f4f5"
                    elide: Text.ElideRight
                }
                BusyIndicator {
                    running: center.loading
                    visible: running
                    Layout.preferredWidth: center.u * 2.3
                    Layout.preferredHeight: center.u * 2.3
                }
                ToolButton {
                    icon.source: "qrc:/refresh.svg"
                    icon.color: "#c4c4ca"
                    onClicked: center.refresh()
                    Accessible.name: qsTr("Refresh")
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Refresh")
                }
                ToolButton {
                    text: "✕"
                    onClicked: center.close()
                    Accessible.name: qsTr("Close")
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Close")
                }
            }

            TabBar {
                id: tabs
                Layout.fillWidth: true
                background: Item {}
                onCurrentIndexChanged: if (currentIndex === center.ahlIndex) center.ahlRequested()
                TabButton { text: qsTr("Standings") }
                TabButton { text: qsTr("Points") }
                TabButton { text: qsTr("Goals") }
                TabButton { text: qsTr("Assists") }
                TabButton { text: qsTr("Goalies") }
                TabButton { text: qsTr("AHL") }
            }

            // A failed load says so; whatever arrived before stays visible.
            Label {
                Layout.fillWidth: true
                visible: center.failed
                text: (center.ahlTab ? qsTr("The AHL numbers could not be loaded.") : qsTr("Some statistics could not be loaded."))
                      + " " + qsTr("Press R to try again.")
                wrapMode: Text.Wrap
                color: "#d9534f"
            }

            StackLayout {
                id: pages
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: tabs.currentIndex

                Page {
                    // Side by side when there is room, one over the other
                    // when the window is narrow.
                    GridLayout {
                        Layout.fillWidth: true
                        columns: width >= 820 ? 2 : 1
                        columnSpacing: 28
                        rowSpacing: 24

                        Conference { title: qsTr("Eastern Conference"); rows: center.stats.east || [] }
                        Conference { title: qsTr("Western Conference"); rows: center.stats.west || [] }
                    }
                    RowLayout {
                        Layout.topMargin: 8
                        spacing: 8
                        Rectangle { width: 3; height: 12; radius: 1.5; color: theme.accent }
                        Label {
                            text: qsTr("Playoff position")
                            color: "#8a8a91"
                            font.pixelSize: Math.round(center.u * 0.86)
                        }
                    }
                }

                Leaders {
                    heading: qsTr("Top 50 points")
                    rows: center.stats.points || []
                }

                Leaders {
                    heading: qsTr("Top 50 goals")
                    rows: center.stats.goals || []
                }

                Leaders {
                    heading: qsTr("Top 50 assists")
                    rows: center.stats.assists || []
                }

                Page {
                    Label {
                        text: qsTr("Top 10 goalies")
                        font.bold: true
                        font.pixelSize: Math.round(center.u * 1.15)
                        color: "#f4f4f5"
                        Layout.bottomMargin: 2
                    }
                    Label {
                        text: qsTr("Ranked by wins")
                        color: "#8a8a91"
                        font.pixelSize: Math.round(center.u * 0.86)
                        Layout.bottomMargin: 6
                    }
                    Line {
                        Cell { span: 2; text: "#"; color: "#9a9aa0"; font.bold: true; font.pixelSize: Math.round(center.u * 0.86) }
                        Item { Layout.fillWidth: true }
                        HeadCell { span: 2.4; text: qsTr("GP") }
                        HeadCell { span: 2.4; text: qsTr("W") }
                        HeadCell { span: 2.4; text: qsTr("L") }
                        HeadCell { span: 2.4; text: qsTr("OTL") }
                        HeadCell { span: 3.6; text: qsTr("SV%") }
                        HeadCell { span: 3.6; text: qsTr("GAA") }
                        HeadCell { span: 2.4; text: qsTr("SO") }
                    }
                    Repeater {
                        model: center.stats.goalies || []
                        Line {
                            id: goalie
                            required property var modelData
                            Cell { span: 2; text: center.number(goalie.modelData.rank); color: "#9a9aa0" }
                            Crest { logo: goalie.modelData.logo }
                            Label {
                                Layout.fillWidth: true
                                text: goalie.modelData.name
                                color: "#f4f4f5"
                                elide: Text.ElideRight
                            }
                            Label {
                                text: goalie.modelData.team
                                color: "#9a9aa0"
                                Layout.preferredWidth: Math.round(center.u * 3.4)
                            }
                            Cell { span: 2.4; text: center.number(goalie.modelData.gp) }
                            Cell { span: 2.4; text: center.number(goalie.modelData.w); color: "#f4f4f5"; font.bold: true }
                            Cell { span: 2.4; text: center.number(goalie.modelData.l) }
                            Cell { span: 2.4; text: center.number(goalie.modelData.otl) }
                            Cell { span: 3.6; text: center.decimal(goalie.modelData.svPct, 3) }
                            Cell { span: 3.6; text: center.decimal(goalie.modelData.gaa, 2) }
                            Cell { span: 2.4; text: center.number(goalie.modelData.so) }
                        }
                    }
                }

                Page {
                    id: ahlPage
                    readonly property var skaters: center.ahl.skaters || []
                    readonly property var goalies: center.ahl.goalies || []

                    Label {
                        text: qsTr("German players in the AHL")
                        font.bold: true
                        font.pixelSize: Math.round(center.u * 1.15)
                        color: "#f4f4f5"
                        Layout.bottomMargin: 2
                    }
                    Label {
                        text: center.ahl.season
                              ? qsTr("Season %1").arg(center.ahl.season) + "  ·  " + qsTr("Born in Germany")
                              : qsTr("Born in Germany")
                        color: "#8a8a91"
                        font.pixelSize: Math.round(center.u * 0.86)
                        Layout.bottomMargin: 8
                    }

                    Label {
                        visible: !center.ahl.loading && !center.ahl.failed && !!center.ahl.updated
                                 && ahlPage.skaters.length + ahlPage.goalies.length === 0
                        text: qsTr("No German players found in the AHL right now.")
                        color: "#9a9aa0"
                    }

                    // Skaters, best scorer first.
                    Label {
                        visible: ahlPage.skaters.length > 0
                        text: qsTr("Skaters")
                        font.bold: true
                        color: "#c4c4ca"
                        Layout.topMargin: 4
                    }
                    Line {
                        visible: ahlPage.skaters.length > 0
                        Item { Layout.fillWidth: true }
                        HeadCell { span: 2.4; text: qsTr("GP") }
                        HeadCell { span: 2.4; text: qsTr("G") }
                        HeadCell { span: 2.4; text: qsTr("A") }
                        HeadCell { span: 2.8; text: qsTr("PTS") }
                        HeadCell { span: 2.8; text: qsTr("+/-") }
                        HeadCell { span: 2.8; text: qsTr("PIM") }
                        HeadCell { span: 2.8; text: qsTr("SOG") }
                    }
                    Repeater {
                        model: ahlPage.skaters
                        Line {
                            id: skater
                            required property var modelData
                            Crest { logo: skater.modelData.logo }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0
                                Label {
                                    Layout.fillWidth: true
                                    text: skater.modelData.name
                                    color: "#f4f4f5"
                                    elide: Text.ElideRight
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: skater.modelData.position + "  ·  " + skater.modelData.team
                                          + "  ·  " + qsTr("Age %1").arg(center.number(skater.modelData.age))
                                    color: "#8a8a91"
                                    font.pixelSize: Math.round(center.u * 0.86)
                                    elide: Text.ElideRight
                                }
                            }
                            Cell { span: 2.4; text: center.number(skater.modelData.gp) }
                            Cell { span: 2.4; text: center.number(skater.modelData.g) }
                            Cell { span: 2.4; text: center.number(skater.modelData.a) }
                            Cell { span: 2.8; text: center.number(skater.modelData.pts); color: "#f4f4f5"; font.bold: true }
                            Cell { span: 2.8; text: center.signed(skater.modelData.pm) }
                            Cell { span: 2.8; text: center.number(skater.modelData.pim) }
                            Cell { span: 2.8; text: center.number(skater.modelData.sog) }
                        }
                    }

                    // Goalies, most wins first.
                    Label {
                        visible: ahlPage.goalies.length > 0
                        text: qsTr("Goalies")
                        font.bold: true
                        color: "#c4c4ca"
                        Layout.topMargin: 14
                    }
                    Line {
                        visible: ahlPage.goalies.length > 0
                        Item { Layout.fillWidth: true }
                        HeadCell { span: 2.4; text: qsTr("GP") }
                        HeadCell { span: 2.4; text: qsTr("W") }
                        HeadCell { span: 2.4; text: qsTr("L") }
                        HeadCell { span: 2.4; text: qsTr("OTL") }
                        HeadCell { span: 3.6; text: qsTr("SV%") }
                        HeadCell { span: 3.6; text: qsTr("GAA") }
                        HeadCell { span: 2.4; text: qsTr("SO") }
                    }
                    Repeater {
                        model: ahlPage.goalies
                        Line {
                            id: netminder
                            required property var modelData
                            Crest { logo: netminder.modelData.logo }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0
                                Label {
                                    Layout.fillWidth: true
                                    text: netminder.modelData.name
                                    color: "#f4f4f5"
                                    elide: Text.ElideRight
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: netminder.modelData.team + "  ·  " + qsTr("Age %1").arg(center.number(netminder.modelData.age))
                                    color: "#8a8a91"
                                    font.pixelSize: Math.round(center.u * 0.86)
                                    elide: Text.ElideRight
                                }
                            }
                            Cell { span: 2.4; text: center.number(netminder.modelData.gp) }
                            Cell { span: 2.4; text: center.number(netminder.modelData.w); color: "#f4f4f5"; font.bold: true }
                            Cell { span: 2.4; text: center.number(netminder.modelData.l) }
                            Cell { span: 2.4; text: center.number(netminder.modelData.otl) }
                            Cell { span: 3.6; text: netminder.modelData.gp > 0 ? center.decimal(netminder.modelData.svPct, 3) : "–" }
                            Cell { span: 3.6; text: netminder.modelData.gp > 0 ? center.decimal(netminder.modelData.gaa, 2) : "–" }
                            Cell { span: 2.4; text: center.number(netminder.modelData.so) }
                        }
                    }

                    Label {
                        Layout.topMargin: 12
                        text: qsTr("Source: the AHL's statistics feed")
                        color: "#8a8a91"
                        font.pixelSize: Math.round(center.u * 0.86)
                    }
                }
            }
        }
    }
}
