#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "theme.h"
#include "translator.h"

class PuckTests : public QObject {
    Q_OBJECT

private slots:
    void parsesEveryGameState()
    {
        const Backend::Day day = Backend::parse(read(PUCK_TEST_DATA "/score.json"));
        QVERIFY(day.ok);
        QCOMPARE(day.date, QDate(2026, 12, 4));
        QCOMPARE(day.games.size(), 3);

        const QVariantMap final = day.games[0].toMap();
        QCOMPARE(final["state"].toString(), QString("OFF"));
        QCOMPARE(final["lastPeriodType"].toString(), QString("REG"));
        QCOMPARE(final["away"].toMap()["abbrev"].toString(), QString("SJS"));
        QCOMPARE(final["away"].toMap()["score"].toInt(), 3);
        QCOMPARE(final["home"].toMap()["score"].toInt(), 2);
        QCOMPARE(final["venue"].toString(), QString("UBS Arena"));
        QVERIFY(final["away"].toMap()["logo"].toString().endsWith("SJS_dark.svg"));
        QCOMPARE(final["start"].toDateTime().toUTC(), QDateTime(QDate(2026, 12, 5), QTime(0, 0), QTimeZone::UTC));

        const QVariantMap scheduled = day.games[1].toMap();
        QCOMPARE(scheduled["state"].toString(), QString("FUT"));
        QCOMPARE(scheduled["away"].toMap()["score"].toInt(), -1);

        const QVariantMap live = day.games[2].toMap();
        QCOMPARE(live["period"].toInt(), 2);
        QCOMPARE(live["timeRemaining"].toString(), QString("12:34"));
    }

    void rejectsGarbage()
    {
        QVERIFY(!Backend::parse("<html>").ok);
        QVERIFY(!Backend::parse("{}").ok);
    }

    void loadsTheCurrentDayAndPages()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath("score");
        const QByteArray json = read(PUCK_TEST_DATA "/score.json");
        write(dir.path() + "/score/now", json);
        QByteArray previous = json;
        previous.replace("\"currentDate\": \"2026-12-04\"", "\"currentDate\": \"2026-12-03\"");
        write(dir.path() + "/score/2026-12-03", previous);

        Backend backend(QUrl::fromLocalFile(dir.path()).toString());
        QSignalSpy loaded(&backend, &Backend::gamesChanged);
        backend.currentDay();
        QVERIFY(loaded.wait());
        QCOMPARE(backend.date(), QDate(2026, 12, 4));
        QVERIFY(backend.isCurrentDay());
        QVERIFY(backend.hasLiveGames());
        QCOMPARE(backend.games().size(), 3);
        QVERIFY(backend.error().isEmpty());

        backend.previousDay();
        QVERIFY(loaded.wait());
        QCOMPARE(backend.date(), QDate(2026, 12, 3));
        QVERIFY(!backend.isCurrentDay());
    }

    void reportsAMissingDay()
    {
        QTemporaryDir dir;
        Backend backend(QUrl::fromLocalFile(dir.path()).toString());
        QSignalSpy failed(&backend, &Backend::errorChanged);
        backend.currentDay();
        QVERIFY(failed.wait());
        QVERIFY(!backend.error().isEmpty());
        QVERIFY(!backend.loading());
    }

    void findsTheNextGameDay()
    {
        const Backend::Day day = Backend::parse(read(PUCK_TEST_DATA "/score.json"));
        QCOMPARE(day.nextGameDay, QDate(2026, 12, 5));
    }

    void picksGermansFromARoster()
    {
        const auto germans = Backend::parseGermans(read(PUCK_TEST_DATA "/roster.json"));
        QCOMPARE(germans.size(), 3);
        QCOMPARE(germans[0].name, QString("Test Stürmer"));
        QCOMPARE(germans[1].position, QString("D"));
        QCOMPARE(germans[2].position, QString("G"));
    }

    void readsABoxscoreLine()
    {
        const QJsonObject box = QJsonDocument::fromJson(read(PUCK_TEST_DATA "/boxscore.json")).object();
        const QVariantMap skater = Backend::boxscoreLine(box, 8484227);
        QCOMPARE(skater["goalie"].toBool(), false);
        QCOMPARE(skater["toi"].toString(), QString("15:46"));
        const QVariantMap goalie = Backend::boxscoreLine(box, 8482137);
        QCOMPARE(goalie["goalie"].toBool(), true);
        QCOMPARE(goalie["saves"].toInt(), 27);
        QCOMPARE(goalie["shotsAgainst"].toInt(), 29);
        QCOMPARE(goalie["decision"].toString(), QString("W"));
        QVERIFY(Backend::boxscoreLine(box, 2).isEmpty());
    }

    void attachesGermansToEachGame()
    {
        QTemporaryDir dir;
        QDir root(dir.path());
        root.mkpath("score");
        root.mkpath("roster/SJS");
        root.mkpath("roster/NYI");
        root.mkpath("gamecenter/2026020460");
        root.mkpath("gamecenter/2");
        write(dir.path() + "/score/now", read(PUCK_TEST_DATA "/score.json"));
        write(dir.path() + "/roster/SJS/current", read(PUCK_TEST_DATA "/roster.json"));
        write(dir.path() + "/roster/NYI/current", "{}");
        write(dir.path() + "/gamecenter/2026020460/boxscore", read(PUCK_TEST_DATA "/boxscore.json"));
        write(dir.path() + "/gamecenter/2/boxscore", read(PUCK_TEST_DATA "/boxscore.json"));

        Backend backend(QUrl::fromLocalFile(dir.path()).toString());
        backend.currentDay();
        auto statuses = [&](int game) {
            QStringList list;
            for (const auto &p : backend.games().value(game).toMap()["germans"].toList())
                list << p.toMap()["status"].toString();
            return list;
        };
        // Finished game: the skater and goalie played, the defenseman sat out.
        QTRY_COMPARE(statuses(0), QStringList({"played", "out", "played"}));
        // Scheduled game: only the roster is known.
        QCOMPARE(statuses(1), QStringList({"upcoming", "upcoming", "upcoming"}));
        QTRY_COMPARE(statuses(2), QStringList({"played", "out", "played"}));

        const QVariantMap goalie = backend.games().value(0).toMap()["germans"].toList().value(2).toMap();
        QCOMPARE(goalie["name"].toString(), QString("Test Torhüter"));
        QCOMPARE(goalie["team"].toString(), QString("SJS"));
        QCOMPARE(goalie["saves"].toInt(), 27);
    }

    void readsTheGoalsOfAGame()
    {
        const QJsonObject landing = QJsonDocument::fromJson(read(PUCK_TEST_DATA "/landing.json")).object();
        const QVariantList periods = Backend::parseScoring(landing);
        QCOMPARE(periods.size(), 3);

        const QVariantList first = periods[0].toMap()["goals"].toList();
        QCOMPARE(first.size(), 1);
        const QVariantMap opener = first[0].toMap();
        QCOMPARE(opener["scorer"].toString(), QString("E. Heineman"));
        QCOMPARE(opener["team"].toString(), QString("NYI"));
        QCOMPARE(opener["assists"].toStringList(), QStringList({"L. Stanley", "M. Barzal"}));
        QCOMPARE(opener["time"].toString(), QString("08:22"));
        QCOMPARE(opener["away"].toInt(), 0);
        QCOMPARE(opener["home"].toInt(), 1);

        const QVariantList second = periods[1].toMap()["goals"].toList();
        QCOMPARE(second.size(), 3);
        QCOMPARE(second[1].toMap()["strength"].toString(), QString("pp"));
        QCOMPARE(periods[1].toMap()["number"].toInt(), 2);
        QCOMPARE(periods[2].toMap()["type"].toString(), QString("REG"));

        QVERIFY(Backend::parseScoring({}).isEmpty());
    }

    void showsTheGoalsOfAnOpenedGame()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath("gamecenter/2026020460");
        write(dir.path() + "/gamecenter/2026020460/landing", read(PUCK_TEST_DATA "/landing.json"));

        Backend backend(QUrl::fromLocalFile(dir.path()).toString());
        QSignalSpy changed(&backend, &Backend::detailChanged);
        QVERIFY(backend.detail().isEmpty());

        backend.showDetail(2026020460);
        QCOMPARE(backend.detail()["loading"].toBool(), true);
        QTRY_COMPARE(backend.detail()["loading"].toBool(), false);
        QCOMPARE(backend.detail()["failed"].toBool(), false);
        QCOMPARE(backend.detail()["periods"].toList().size(), 3);

        backend.closeDetail();
        QVERIFY(backend.detail().isEmpty());
    }

    void saysWhenTheGoalsCannotBeLoaded()
    {
        QTemporaryDir dir;
        Backend backend(QUrl::fromLocalFile(dir.path()).toString());
        backend.showDetail(7);
        QTRY_COMPARE(backend.detail()["failed"].toBool(), true);
        QCOMPARE(backend.detail()["loading"].toBool(), false);
    }

    void readsTheStandings()
    {
        const QVariantMap standings = Backend::parseStandings(read(PUCK_TEST_DATA "/standings.json"));
        QVERIFY(standings["ok"].toBool());
        QCOMPARE(standings["season"].toLongLong(), 20262027LL);

        auto abbrevs = [](const QVariantList &rows) {
            QStringList list;
            for (const auto &row : rows)
                list << row.toMap()["abbrev"].toString();
            return list;
        };
        const QVariantList east = standings["east"].toList(), west = standings["west"].toList();
        // Best team of the conference first.
        QCOMPARE(abbrevs(east), QStringList({"CAR", "NJD", "BOS", "MTL"}));
        QCOMPARE(abbrevs(west), QStringList({"MIN", "DAL", "UTA", "STL"}));

        const QVariantMap leader = east[0].toMap();
        QCOMPARE(leader["rank"].toInt(), 1);
        QVERIFY(leader["logo"].toString().endsWith("CAR_dark.svg"));
        QCOMPARE(leader["pts"].toInt(), leader["w"].toInt() * 2 + leader["otl"].toInt());
        // Division leaders and the two wildcards play on; the third wildcard does not.
        QCOMPARE(leader["playoff"].toBool(), true);
        QCOMPARE(west[1].toMap()["playoff"].toBool(), true);
        QCOMPARE(west[3].toMap()["playoff"].toBool(), false);

        QVERIFY(!Backend::parseStandings("{}")["ok"].toBool());
    }

    void readsTheLeaders()
    {
        const QVariantMap leaders = Backend::parseLeaders(read(PUCK_TEST_DATA "/leaders.json"));
        const QVariantList goals = leaders["goals"].toList();
        QCOMPARE(goals.size(), 8);
        QCOMPARE(goals[0].toMap()["rank"].toInt(), 1);
        QCOMPARE(goals[0].toMap()["value"].toInt(), 27);
        QVERIFY(!goals[0].toMap()["name"].toString().isEmpty());
        QCOMPARE(leaders["assists"].toList().size(), 8);
        const QVariantList points = leaders["points"].toList();
        QCOMPARE(points.size(), 8);
        QVERIFY(points[0].toMap()["value"].toInt() > goals[0].toMap()["value"].toInt());

        // Equal values share a place; the next one skips, as in any table.
        const QVariantMap tied = Backend::parseLeaders(
            R"({"goals":[{"value":5},{"value":5},{"value":4}]})");
        const QVariantList ranks = tied["goals"].toList();
        QCOMPARE(ranks[0].toMap()["rank"].toInt(), 1);
        QCOMPARE(ranks[1].toMap()["rank"].toInt(), 1);
        QCOMPARE(ranks[2].toMap()["rank"].toInt(), 3);
    }

    void readsTheGoalies()
    {
        const QVariantList goalies = Backend::parseGoalies(read(PUCK_TEST_DATA "/goalies.json"));
        QCOMPARE(goalies.size(), 4);
        const QVariantMap first = goalies[0].toMap();
        QCOMPARE(first["rank"].toInt(), 1);
        QCOMPARE(first["name"].toString(), QString("Jesper Wallstedt"));
        QCOMPARE(first["team"].toString(), QString("MIN"));
        QCOMPARE(first["w"].toInt(), 18);
        QVERIFY(first["svPct"].toDouble() > 0.9);

        // Traded in mid-season: the team he plays for now.
        const QVariantList traded = Backend::parseGoalies(
            R"({"data":[{"goalieFullName":"A B","teamAbbrevs":"NSH,TBL"}]})");
        QCOMPARE(traded[0].toMap()["team"].toString(), QString("TBL"));
    }

    void loadsTheStatisticsCenter()
    {
        QTemporaryDir dir;
        QDir root(dir.path());
        root.mkpath("api/standings");
        root.mkpath("api/skater-stats-leaders");
        root.mkpath("stats/goalie");
        write(dir.path() + "/api/standings/now", read(PUCK_TEST_DATA "/standings.json"));
        write(dir.path() + "/api/skater-stats-leaders/current", read(PUCK_TEST_DATA "/leaders.json"));
        write(dir.path() + "/stats/goalie/summary", read(PUCK_TEST_DATA "/goalies.json"));

        Backend backend(QUrl::fromLocalFile(dir.path() + "/api").toString(),
                        QUrl::fromLocalFile(dir.path() + "/stats").toString());
        QVERIFY(backend.stats().isEmpty());
        backend.loadStats();
        QCOMPARE(backend.stats()["loading"].toBool(), true);
        // The goalies are asked for only once the standings name the season.
        QTRY_COMPARE(backend.stats()["loading"].toBool(), false);
        const QVariantMap stats = backend.stats();
        QCOMPARE(stats["failed"].toBool(), false);
        QCOMPARE(stats["east"].toList().size(), 4);
        QCOMPARE(stats["west"].toList().size(), 4);
        QCOMPARE(stats["goals"].toList().size(), 8);
        QCOMPARE(stats["assists"].toList().size(), 8);
        QCOMPARE(stats["points"].toList().size(), 8);
        QCOMPARE(stats["goalies"].toList().size(), 4);
        QVERIFY(stats["updated"].toDateTime().isValid());
    }

    void saysWhenTheStatisticsCannotBeLoaded()
    {
        QTemporaryDir dir;
        Backend backend(QUrl::fromLocalFile(dir.path()).toString(), QUrl::fromLocalFile(dir.path()).toString());
        backend.loadStats();
        QTRY_COMPARE(backend.stats()["loading"].toBool(), false);
        QCOMPARE(backend.stats()["failed"].toBool(), true);
        QVERIFY(backend.stats()["east"].toList().isEmpty());
    }

    void picksTheAhlSeason()
    {
        const QByteArray json = read(PUCK_TEST_DATA "/ahl-seasons.json");
        // The newest regular season that has started; playoffs and the
        // all-star event are skipped.
        QCOMPARE(Backend::parseAhlSeason(json, QDate(2026, 12, 5))["id"].toString(), QString("94"));
        QCOMPARE(Backend::parseAhlSeason(json, QDate(2026, 12, 5))["name"].toString(), QString("2026-27"));
        QCOMPARE(Backend::parseAhlSeason(json, QDate(2026, 6, 1))["id"].toString(), QString("90"));
        QVERIFY(Backend::parseAhlSeason(json, QDate(1990, 1, 1)).isEmpty());
        QVERIFY(Backend::parseAhlSeason("<html>", QDate(2026, 12, 5)).isEmpty());
    }

    void recognizesGermanBirthplaces()
    {
        QVERIFY(Backend::bornInGermany("Weißwasser, Germany"));
        QVERIFY(Backend::bornInGermany(" Berlin ,  germany "));
        QVERIFY(Backend::bornInGermany("Köln, Deutschland"));
        QVERIFY(!Backend::bornInGermany("Winnipeg, MB"));
        QVERIFY(!Backend::bornInGermany("Minsk, Belarus"));
        QVERIFY(!Backend::bornInGermany(""));
    }

    void readsTheGermanSkatersOfTheAhl()
    {
        const QVariantList skaters = Backend::parseAhlSkaters(read(PUCK_TEST_DATA "/ahl-skaters.json"));
        // A goalie in the list and a Canadian are left out; best scorer first.
        QStringList names;
        for (const auto &row : skaters)
            names << row.toMap()["name"].toString();
        QCOMPARE(names, QStringList({"Lukas Reichel", "Julian Lutz", "Phillip Sinn"}));

        const QVariantMap first = skaters[0].toMap();
        QCOMPARE(first["gp"].toInt(), 23);
        QCOMPARE(first["g"].toInt(), 5);
        QCOMPARE(first["a"].toInt(), 12);
        QCOMPARE(first["pts"].toInt(), 17);
        QCOMPARE(first["team"].toString(), QString("Providence Bruins"));
        QVERIFY(first["logo"].toString().endsWith("/50x50/309.png"));
        QCOMPARE(skaters[2].toMap()["pm"].toInt(), -10);
        QCOMPARE(skaters[2].toMap()["position"].toString(), QString("D"));
    }

    void readsTheGermanGoaliesOfTheAhl()
    {
        const QVariantList goalies = Backend::parseAhlGoalies(read(PUCK_TEST_DATA "/ahl-goalies.json"));
        QCOMPARE(goalies.size(), 1);
        const QVariantMap goalie = goalies[0].toMap();
        QCOMPARE(goalie["name"].toString(), QString("Arno Tiefensee"));
        QCOMPARE(goalie["gp"].toInt(), 4);
        QCOMPARE(goalie["w"].toInt(), 0);
        QCOMPARE(goalie["svPct"].toDouble(), 0.829);
        QCOMPARE(goalie["gaa"].toDouble(), 4.93);
    }

    // The AHL feed answers every view on one path, so the files of the other
    // tests cannot tell them apart; a small server does.
    void loadsTheGermansOfTheAhl()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        QStringList requests;
        connect(&server, &QTcpServer::newConnection, &server, [&] {
            while (QTcpSocket *socket = server.nextPendingConnection()) {
                connect(socket, &QTcpSocket::readyRead, socket, [&requests, socket] {
                    const QByteArray head = socket->readAll();
                    const QString line = QString::fromLatin1(head.left(head.indexOf('\r')));
                    requests << line;
                    QByteArray body;
                    if (line.contains("view=seasons"))
                        body = read(PUCK_TEST_DATA "/ahl-seasons.json");
                    else if (line.contains("type=topscorers"))
                        body = read(PUCK_TEST_DATA "/ahl-skaters.json");
                    else if (line.contains("type=topgoalies"))
                        body = read(PUCK_TEST_DATA "/ahl-goalies.json");
                    socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: " +
                                  QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                    socket->disconnectFromHost();
                });
            }
        });

        QTemporaryDir dir;
        Backend backend(QUrl::fromLocalFile(dir.path()).toString(), QUrl::fromLocalFile(dir.path()).toString(),
                        QString("http://127.0.0.1:%1/feed/index.php").arg(server.serverPort()));
        QVERIFY(backend.ahl().isEmpty());
        backend.loadAhl();
        QCOMPARE(backend.ahl()["loading"].toBool(), true);
        QTRY_COMPARE(backend.ahl()["loading"].toBool(), false);

        const QVariantMap ahl = backend.ahl();
        QCOMPARE(ahl["failed"].toBool(), false);
        QCOMPARE(ahl["season"].toString(), QString("2026-27"));
        QCOMPARE(ahl["skaters"].toList().size(), 3);
        QCOMPARE(ahl["goalies"].toList().size(), 1);
        QVERIFY(ahl["updated"].toDateTime().isValid());

        // The players are asked for in the season the first answer named, with
        // the feed's client code.
        QVERIFY(requests.join("\n").contains("season_id=94"));
        QVERIFY(requests.join("\n").contains("client_code=ahl"));

        // Fresh data is kept: asking again within the quarter hour fetches nothing.
        const int before = requests.size();
        backend.loadAhl();
        QTest::qWait(200);
        QCOMPARE(requests.size(), before);
    }

    void saysWhenTheAhlCannotBeLoaded()
    {
        QTemporaryDir dir;
        Backend backend(QUrl::fromLocalFile(dir.path()).toString(), QUrl::fromLocalFile(dir.path()).toString(),
                        QUrl::fromLocalFile(dir.path() + "/feed/index.php").toString());
        backend.loadAhl();
        QTRY_COMPARE(backend.ahl()["loading"].toBool(), false);
        QCOMPARE(backend.ahl()["failed"].toBool(), true);
        QVERIFY(backend.ahl()["skaters"].toList().isEmpty());
    }

    void themeFallsBack()
    {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QString("black"));
    }

    void themeReadsAccent()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath("theme");
        write(dir.path() + "/theme/colors.toml", "accent = \"#112233\"\n");
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#112233"));
        QCOMPARE(theme.accentForeground(), QString("white"));
    }

    void themeFollowsHyprlandRounding()
    {
        QTemporaryDir dir;
        const QString response = dir.filePath("response.json"), command = dir.filePath("hyprctl");
        write(command, "#!/bin/sh\ncat '" + response.toUtf8() + "'\n");
        QVERIFY(QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        write(response, "{\"int\":0}");

        Theme theme(dir.path(), nullptr, command);
        QCOMPARE(theme.radius(), 0);
        write(response, "{\"int\":6}");
        QTRY_COMPARE(theme.radius(), 6);
    }

    void translatorFallsBackToEnglish()
    {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorUsesTheFallbackUntilOmarchyPicks()
    {
        QTemporaryDir dir;
        write(dir.path() + "/de.json", R"({"Quit": "Beenden"})");
        Translator translator(dir.path() + "/language", dir.path(), nullptr, "de");
        QCOMPARE(translator.language(), QString("de"));
        QCOMPARE(translator.translate("Main", "Quit"), QString("Beenden"));

        write(dir.path() + "/language", "en\n");
        QTRY_COMPARE(translator.language(), QString("en"));
    }

    void translatorFollowsTheLanguageFile()
    {
        QTemporaryDir dir;
        write(dir.path() + "/language", "pt-BR\n");
        write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})");
        write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})");

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void shippedCatalogsCoverPlurals()
    {
        const QString directory = QFINDTESTDATA("../src/i18n");
        QVERIFY(!directory.isEmpty());
        QTemporaryDir dir;
        write(dir.path() + "/language", "de\n");
        Translator german(dir.path() + "/language", directory);
        QCOMPARE(german.translate("Main", "%n games", nullptr, 1), QString("%n Spiel"));
        QCOMPARE(german.translate("Main", "%n games", nullptr, 4), QString("%n Spiele"));
        QCOMPARE(german.translate("Main", "Period %1"), QString("%1. Drittel"));
        QCOMPARE(german.translate("Main", "Power play"), QString("Überzahl"));
        QCOMPARE(german.translate("Main", "Standings"), QString("Tabellen"));
        QCOMPARE(german.translate("Main", "Skaters"), QString("Feldspieler"));
        QCOMPARE(german.translate("Main", "Top 50 points"), QString("Top 50 Punkte"));
    }

private:
    static QByteArray read(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

    static void write(const QString &path, const QByteArray &contents)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(contents);
    }
};

QTEST_MAIN(PuckTests)
#include "puck_tests.moc"
