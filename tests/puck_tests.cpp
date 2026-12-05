#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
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
