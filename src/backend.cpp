#include "backend.h"

#include <algorithm>

#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

namespace {

QVariantMap team(const QJsonObject &object) {
    // The API serves a light and a dark variant of each logo; the window is
    // dark, so ask for the one drawn for dark backgrounds.
    QString logo = object.value("logo").toString();
    logo.replace("_light.svg", "_dark.svg");
    return {
        {"abbrev", object.value("abbrev").toString()},
        {"name", object.value("name").toObject().value("default").toString()},
        {"logo", logo},
        // Scores are absent before the game starts; -1 says "not yet".
        {"score", object.contains("score") ? object.value("score").toInt() : -1},
        {"sog", object.contains("sog") ? object.value("sog").toInt() : -1},
    };
}

bool isStarted(const QString &state) {
    return state == "LIVE" || state == "CRIT" || state == "OFF" || state == "FINAL";
}

bool isFinal(const QString &state) { return state == "OFF" || state == "FINAL"; }

}  // namespace

Backend::Backend(const QString &baseUrl, const QString &statsUrl, const QString &ahlUrl, QObject *parent)
    : QObject(parent), m_baseUrl(baseUrl), m_statsUrl(statsUrl), m_ahlUrl(ahlUrl),
      // The key the AHL's own statistics site uses for its public feed; set
      // PUCK_AHL_KEY to use another.
      m_ahlKey(qEnvironmentVariable("PUCK_AHL_KEY", "ccb91f29d6744675")) {
    m_refresh.setSingleShot(true);
    connect(&m_refresh, &QTimer::timeout, this, &Backend::refresh);
    connect(&m_network, &QNetworkAccessManager::finished, this, &Backend::finished);
}

bool Backend::hasLiveGames() const {
    for (const auto &game : m_games) {
        const QString state = game.toMap().value("state").toString();
        if (state == "LIVE" || state == "CRIT")
            return true;
    }
    return false;
}

Backend::Day Backend::parse(const QByteArray &json) {
    Day day;
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return day;

    const QJsonObject root = document.object();
    day.date = QDate::fromString(root.value("currentDate").toString(), Qt::ISODate);
    if (!day.date.isValid())
        return day;

    // The week around the day says where the next games are, which skips
    // breaks such as the All-Star weekend.
    for (const auto &value : root.value("gameWeek").toArray()) {
        const QJsonObject entry = value.toObject();
        const QDate date = QDate::fromString(entry.value("date").toString(), Qt::ISODate);
        if (date > day.date && entry.value("numberOfGames").toInt() > 0) {
            day.nextGameDay = date;
            break;
        }
    }
    if (!day.nextGameDay.isValid())
        day.nextGameDay = QDate::fromString(root.value("nextDate").toString(), Qt::ISODate);

    for (const auto &value : root.value("games").toArray()) {
        const QJsonObject game = value.toObject();
        const QJsonObject clock = game.value("clock").toObject();
        const QJsonObject period = game.value("periodDescriptor").toObject();
        day.games.append(QVariantMap{
            {"id", game.value("id").toVariant()},
            {"state", game.value("gameState").toString()},
            {"scheduleState", game.value("gameScheduleState").toString()},
            {"start", QDateTime::fromString(game.value("startTimeUTC").toString(), Qt::ISODate).toLocalTime()},
            {"venue", game.value("venue").toObject().value("default").toString()},
            {"period", period.value("number").toInt()},
            {"periodType", period.value("periodType").toString()},
            {"timeRemaining", clock.value("timeRemaining").toString()},
            {"intermission", clock.value("inIntermission").toBool()},
            {"lastPeriodType", game.value("gameOutcome").toObject().value("lastPeriodType").toString()},
            {"away", team(game.value("awayTeam").toObject())},
            {"home", team(game.value("homeTeam").toObject())},
            {"germans", QVariantList()},
        });
    }
    day.ok = true;
    return day;
}

QList<Backend::Player> Backend::parseGermans(const QByteArray &json) {
    QList<Player> players;
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    for (const char *group : {"forwards", "defensemen", "goalies"}) {
        for (const auto &value : root.value(group).toArray()) {
            const QJsonObject player = value.toObject();
            if (player.value("birthCountry").toString() != "DEU")
                continue;
            players.append({
                player.value("id").toInt(),
                player.value("firstName").toObject().value("default").toString() + " " +
                    player.value("lastName").toObject().value("default").toString(),
                player.value("positionCode").toString(),
            });
        }
    }
    return players;
}

QVariantMap Backend::boxscoreLine(const QJsonObject &boxscore, int playerId) {
    const QJsonObject stats = boxscore.value("playerByGameStats").toObject();
    for (const char *side : {"awayTeam", "homeTeam"}) {
        const QJsonObject team = stats.value(side).toObject();
        for (const char *group : {"forwards", "defense", "goalies"}) {
            for (const auto &value : team.value(group).toArray()) {
                const QJsonObject line = value.toObject();
                if (line.value("playerId").toInt() != playerId)
                    continue;
                return {
                    {"goalie", QString(group) == "goalies"},
                    {"goals", line.value("goals").toInt()},
                    {"assists", line.value("assists").toInt()},
                    {"plusMinus", line.value("plusMinus").toInt()},
                    {"shots", line.value("sog").toInt()},
                    {"toi", line.value("toi").toString()},
                    {"saves", line.value("saves").toInt()},
                    {"shotsAgainst", line.value("shotsAgainst").toInt()},
                    {"decision", line.value("decision").toString()},
                };
            }
        }
    }
    return {};
}

QVariantList Backend::parseScoring(const QJsonObject &landing) {
    QVariantList periods;
    for (const auto &periodValue : landing.value("summary").toObject().value("scoring").toArray()) {
        const QJsonObject period = periodValue.toObject();
        const QJsonObject descriptor = period.value("periodDescriptor").toObject();

        QVariantList goals;
        for (const auto &goalValue : period.value("goals").toArray()) {
            const QJsonObject goal = goalValue.toObject();
            QVariantList assists;
            for (const auto &assistValue : goal.value("assists").toArray())
                assists.append(assistValue.toObject().value("name").toObject().value("default").toString());
            goals.append(QVariantMap{
                {"team", goal.value("teamAbbrev").toObject().value("default").toString()},
                {"scorer", goal.value("name").toObject().value("default").toString()},
                {"goalsToDate", goal.value("goalsToDate").toInt()},
                {"assists", assists},
                {"time", goal.value("timeInPeriod").toString()},
                // "ev", "pp" or "sh"; the modifier says "empty-net" or "penalty-shot".
                {"strength", goal.value("strength").toString()},
                {"modifier", goal.value("goalModifier").toString()},
                {"away", goal.value("awayScore").toInt()},
                {"home", goal.value("homeScore").toInt()},
            });
        }
        if (goals.isEmpty())
            continue;
        periods.append(QVariantMap{
            {"number", descriptor.value("number").toInt()},
            {"type", descriptor.value("periodType").toString()},
            {"goals", goals},
        });
    }
    return periods;
}

namespace {

// Team logos come in a light and a dark variant; the window is dark.
QString darkLogo(const QString &abbrev) {
    return "https://assets.nhle.com/logos/nhl/svg/" + abbrev + "_dark.svg";
}

QString fullName(const QJsonObject &player) {
    return player.value("firstName").toObject().value("default").toString() + " " +
           player.value("lastName").toObject().value("default").toString();
}

}  // namespace

QVariantMap Backend::parseStandings(const QByteArray &json) {
    const QJsonArray teams = QJsonDocument::fromJson(json).object().value("standings").toArray();
    struct Row { int sequence; QVariantMap data; };
    QList<Row> east, west;
    qint64 season = 0;
    for (const auto &value : teams) {
        const QJsonObject team = value.toObject();
        const QString abbrev = team.value("teamAbbrev").toObject().value("default").toString();
        if (abbrev.isEmpty())
            continue;
        season = qMax(season, team.value("seasonId").toVariant().toLongLong());
        const int sequence = team.value("conferenceSequence").toInt();
        const int wildcard = team.value("wildcardSequence").toInt();
        QVariantMap row{
            {"rank", sequence},
            {"abbrev", abbrev},
            // "Hurricanes", not "Carolina Hurricanes": the table is narrow.
            {"name", team.value("teamCommonName").toObject().value("default").toString()},
            {"logo", darkLogo(abbrev)},
            {"division", team.value("divisionName").toString()},
            {"gp", team.value("gamesPlayed").toInt()},
            {"w", team.value("wins").toInt()},
            {"l", team.value("losses").toInt()},
            {"otl", team.value("otLosses").toInt()},
            {"pts", team.value("points").toInt()},
            {"diff", team.value("goalDifferential").toInt()},
            // The top three of each division and two wildcards play on.
            {"playoff", team.value("divisionSequence").toInt() <= 3 || (wildcard >= 1 && wildcard <= 2)},
        };
        (team.value("conferenceName").toString() == "Eastern" ? east : west).append({sequence, row});
    }
    auto sorted = [](QList<Row> rows) {
        std::sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) { return a.sequence < b.sequence; });
        QVariantList list;
        for (const Row &row : rows)
            list.append(row.data);
        return list;
    };
    return {{"ok", !east.isEmpty() || !west.isEmpty()},
            {"season", season},
            {"east", sorted(east)},
            {"west", sorted(west)}};
}

QVariantMap Backend::parseLeaders(const QByteArray &json) {
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    auto list = [&](const char *category) {
        QVariantList rows;
        int rank = 0, previous = -1;
        for (const auto &value : root.value(category).toArray()) {
            const QJsonObject player = value.toObject();
            const int score = player.value("value").toInt();
            // Equal values share a place, the next one skips as in any table.
            if (score != previous)
                rank = rows.size() + 1;
            previous = score;
            const QString team = player.value("teamAbbrev").toString();
            rows.append(QVariantMap{
                {"rank", rank},
                {"name", fullName(player)},
                {"team", team},
                {"logo", darkLogo(team)},
                {"position", player.value("position").toString()},
                {"value", score},
            });
        }
        return rows;
    };
    return {{"goals", list("goals")}, {"assists", list("assists")}, {"points", list("points")}};
}

QVariantList Backend::parseGoalies(const QByteArray &json) {
    QVariantList rows;
    int rank = 0;
    for (const auto &value : QJsonDocument::fromJson(json).object().value("data").toArray()) {
        const QJsonObject goalie = value.toObject();
        // A goalie traded in mid-season lists both teams, current one last.
        const QString team = goalie.value("teamAbbrevs").toString().section(',', -1);
        rows.append(QVariantMap{
            {"rank", ++rank},
            {"name", goalie.value("goalieFullName").toString()},
            {"team", team},
            {"logo", darkLogo(team)},
            {"gp", goalie.value("gamesPlayed").toInt()},
            {"w", goalie.value("wins").toInt()},
            {"l", goalie.value("losses").toInt()},
            {"otl", goalie.value("otLosses").toInt()},
            {"svPct", goalie.value("savePct").toDouble()},
            {"gaa", goalie.value("goalsAgainstAverage").toDouble()},
            {"so", goalie.value("shutouts").toInt()},
        });
    }
    return rows;
}

void Backend::loadStats(bool force) {
    if (m_pending.contains("stats:standings") || m_pending.contains("stats:leaders") || m_pending.contains("stats:goalies"))
        return;
    const QDateTime updated = m_stats.value("updated").toDateTime();
    if (!force && updated.isValid() && updated.secsTo(QDateTime::currentDateTime()) < 5 * 60)
        return;

    m_statsFailed = false;
    m_pending.insert("stats:standings");
    m_pending.insert("stats:leaders");
    get(m_baseUrl + "/standings/now", Standings, "stats:standings");
    get(m_baseUrl + "/skater-stats-leaders/current?categories=goals,assists,points&limit=50", Leaders, "stats:leaders");
    m_stats["loading"] = true;
    emit statsChanged();
}

void Backend::statsFinished(Kind kind, const QByteArray &body, bool ok) {
    if (!ok) {
        m_statsFailed = true;
    } else if (kind == Standings) {
        const QVariantMap standings = parseStandings(body);
        if (!standings.value("ok").toBool()) {
            m_statsFailed = true;
        } else {
            m_stats["east"] = standings.value("east");
            m_stats["west"] = standings.value("west");
            // The goalies are asked for the season the standings are in.
            const QString sort = QString::fromLatin1(QUrl::toPercentEncoding(
                R"([{"property":"wins","direction":"DESC"},{"property":"savePct","direction":"DESC"}])"));
            const QString where = QString::fromLatin1(QUrl::toPercentEncoding(
                QString("seasonId=%1 and gameTypeId=2").arg(standings.value("season").toLongLong())));
            m_pending.insert("stats:goalies");
            get(m_statsUrl + "/goalie/summary?limit=10&sort=" + sort + "&cayenneExp=" + where, Goalies, "stats:goalies");
        }
    } else if (kind == Leaders) {
        const QVariantMap leaders = parseLeaders(body);
        m_stats["goals"] = leaders.value("goals");
        m_stats["assists"] = leaders.value("assists");
        m_stats["points"] = leaders.value("points");
    } else {
        m_stats["goalies"] = parseGoalies(body);
    }

    const bool busy = m_pending.contains("stats:standings") || m_pending.contains("stats:leaders") ||
                      m_pending.contains("stats:goalies");
    m_stats["loading"] = busy;
    m_stats["failed"] = m_statsFailed;
    if (!busy && !m_statsFailed)
        m_stats["updated"] = QDateTime::currentDateTime();
    emit statsChanged();
}

namespace {

// The feed answers with plain JSON; some views wrap it in parentheses.
QJsonObject ahlRoot(QByteArray json) {
    json = json.trimmed();
    if (json.startsWith('(') && json.endsWith(')'))
        json = json.mid(1, json.size() - 2);
    return QJsonDocument::fromJson(json).object().value("SiteKit").toObject();
}

int toInt(const QJsonValue &value) { return value.toString().toInt(); }

}  // namespace

bool Backend::bornInGermany(const QString &birthplace) {
    const QString country = birthplace.section(',', -1).trimmed().toLower();
    return birthplace.contains(',') && (country == "germany" || country == "deutschland");
}

QVariantMap Backend::parseAhlSeason(const QByteArray &json, const QDate &today) {
    QVariantMap best;
    QDate bestStart;
    for (const auto &value : ahlRoot(json).value("Seasons").toArray()) {
        const QJsonObject season = value.toObject();
        // Regular seasons only: no playoffs, no all-star event.
        if (season.value("playoff").toString() != "0" || season.value("career").toString() != "1")
            continue;
        const QDate start = QDate::fromString(season.value("start_date").toString(), Qt::ISODate);
        if (!start.isValid() || start > today || (bestStart.isValid() && start < bestStart))
            continue;
        bestStart = start;
        best = {{"id", season.value("season_id").toString()}, {"name", season.value("shortname").toString()}};
    }
    return best;
}

QVariantList Backend::parseAhlSkaters(const QByteArray &json) {
    struct Row { int points, goals; QString name; QVariantMap data; };
    QList<Row> rows;
    for (const auto &value : ahlRoot(json).value("Statviewtype").toArray()) {
        const QJsonObject player = value.toObject();
        // The list holds every goalie that dressed, too, with empty lines.
        if (player.value("position").toString() == "G" || !bornInGermany(player.value("birthtown").toString()))
            continue;
        const int goals = toInt(player.value("goals")), points = toInt(player.value("points"));
        const QString name = player.value("name").toString();
        rows.append({points, goals, name, QVariantMap{
            {"id", player.value("player_id").toString()},
            {"name", name},
            {"team", player.value("team_name").toString()},
            {"logo", "https://assets.leaguestat.com/ahl/logos/50x50/" + player.value("team_id").toString() + ".png"},
            {"position", player.value("position").toString()},
            {"age", toInt(player.value("age"))},
            {"gp", toInt(player.value("games_played"))},
            {"g", goals},
            {"a", toInt(player.value("assists"))},
            {"pts", points},
            {"pm", toInt(player.value("plus_minus"))},
            {"pim", toInt(player.value("penalty_minutes"))},
            {"sog", toInt(player.value("shots"))},
        }});
    }
    std::sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) {
        if (a.points != b.points) return a.points > b.points;
        if (a.goals != b.goals) return a.goals > b.goals;
        return a.name < b.name;
    });
    QVariantList list;
    for (const Row &row : rows)
        list.append(row.data);
    return list;
}

QVariantList Backend::parseAhlGoalies(const QByteArray &json) {
    struct Row { int wins, games; QString name; QVariantMap data; };
    QList<Row> rows;
    for (const auto &value : ahlRoot(json).value("Statviewtype").toArray()) {
        const QJsonObject player = value.toObject();
        if (!bornInGermany(player.value("birthtown").toString()))
            continue;
        const int wins = toInt(player.value("wins")), games = toInt(player.value("games_played"));
        const QString name = player.value("name").toString();
        rows.append({wins, games, name, QVariantMap{
            {"id", player.value("player_id").toString()},
            {"name", name},
            {"team", player.value("team_name").toString()},
            {"logo", "https://assets.leaguestat.com/ahl/logos/50x50/" + player.value("team_id").toString() + ".png"},
            {"age", toInt(player.value("age"))},
            {"gp", games},
            {"w", wins},
            {"l", toInt(player.value("losses"))},
            {"otl", toInt(player.value("ot_losses"))},
            {"svPct", player.value("save_percentage").toString().toDouble()},
            {"gaa", player.value("goals_against_average").toString().toDouble()},
            {"so", toInt(player.value("shutouts"))},
        }});
    }
    std::sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) {
        if (a.wins != b.wins) return a.wins > b.wins;
        if (a.games != b.games) return a.games > b.games;
        return a.name < b.name;
    });
    QVariantList list;
    for (const Row &row : rows)
        list.append(row.data);
    return list;
}

QString Backend::ahlRequest(const QString &query) const {
    return m_ahlUrl + "?" + query + "&key=" + m_ahlKey + "&client_code=ahl&fmt=json";
}

void Backend::loadAhl(bool force) {
    if (m_pending.contains("ahl:season") || m_pending.contains("ahl:skaters") || m_pending.contains("ahl:goalies"))
        return;
    const QDateTime updated = m_ahl.value("updated").toDateTime();
    if (!force && updated.isValid() && updated.secsTo(QDateTime::currentDateTime()) < 15 * 60)
        return;

    m_ahlFailed = false;
    m_pending.insert("ahl:season");
    get(ahlRequest("feed=modulekit&view=seasons"), AhlSeason, "ahl:season");
    m_ahl["loading"] = true;
    emit ahlChanged();
}

void Backend::ahlFinished(Kind kind, const QByteArray &body, bool ok) {
    if (!ok) {
        m_ahlFailed = true;
    } else if (kind == AhlSeason) {
        const QVariantMap season = parseAhlSeason(body, QDate::currentDate());
        if (season.isEmpty()) {
            m_ahlFailed = true;
        } else {
            m_ahl["season"] = season.value("name");
            const QString id = season.value("id").toString();
            m_pending.insert("ahl:skaters");
            m_pending.insert("ahl:goalies");
            get(ahlRequest("feed=modulekit&view=statviewtype&type=topscorers&limit=5000&season_id=" + id),
                AhlSkaters, "ahl:skaters");
            get(ahlRequest("feed=modulekit&view=statviewtype&type=topgoalies&limit=5000&season_id=" + id),
                AhlGoalies, "ahl:goalies");
        }
    } else if (kind == AhlSkaters) {
        m_ahl["skaters"] = parseAhlSkaters(body);
    } else {
        m_ahl["goalies"] = parseAhlGoalies(body);
    }

    const bool busy = m_pending.contains("ahl:season") || m_pending.contains("ahl:skaters") ||
                      m_pending.contains("ahl:goalies");
    m_ahl["loading"] = busy;
    m_ahl["failed"] = m_ahlFailed;
    if (!busy && !m_ahlFailed)
        m_ahl["updated"] = QDateTime::currentDateTime();
    emit ahlChanged();
}

void Backend::refresh() {
    if (m_date.isValid() && !isCurrentDay())
        load("/score/" + m_date.toString(Qt::ISODate));
    else
        load("/score/now");
}

void Backend::currentDay() { load("/score/now"); }

void Backend::previousDay() {
    if (m_date.isValid())
        load("/score/" + m_date.addDays(-1).toString(Qt::ISODate));
}

void Backend::nextDay() {
    if (m_date.isValid())
        load("/score/" + m_date.addDays(1).toString(Qt::ISODate));
}

void Backend::showNextGameDay() {
    if (m_nextGameDay.isValid())
        load("/score/" + m_nextGameDay.toString(Qt::ISODate));
    else
        nextDay();
}

void Backend::showDetail(qint64 gameId) {
    m_detailId = gameId;
    if (m_scoring.contains(gameId)) {
        setDetail(gameId, false, false, m_scoring.value(gameId));
        return;
    }
    setDetail(gameId, true, false);
    requestLanding(gameId);
}

void Backend::closeDetail() {
    m_detailId = 0;
    if (!m_detail.isEmpty()) {
        m_detail.clear();
        emit detailChanged();
    }
}

void Backend::requestLanding(qint64 gameId) {
    const QString key = "landing:" + QString::number(gameId);
    if (m_pending.contains(key))
        return;
    m_pending.insert(key);
    get(m_baseUrl + "/gamecenter/" + QString::number(gameId) + "/landing", Landing, key);
}

void Backend::setDetail(qint64 gameId, bool loading, bool failed, const QVariantList &periods) {
    const QVariantMap detail{
        {"id", gameId}, {"loading", loading}, {"failed", failed}, {"periods", periods}};
    if (detail == m_detail)
        return;
    m_detail = detail;
    emit detailChanged();
}

QNetworkReply *Backend::get(const QString &url, Kind kind, const QString &key) {
    QNetworkRequest request{QUrl(url)};
    request.setHeader(QNetworkRequest::UserAgentHeader, "puck/0.2");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(15000);
    QNetworkReply *reply = m_network.get(request);
    reply->setProperty("kind", kind);
    reply->setProperty("key", key);
    return reply;
}

void Backend::load(const QString &path) {
    // Paging quickly through days must not let an older answer land last.
    if (m_reply)
        m_reply->abort();
    m_refresh.stop();
    m_reply = get(m_baseUrl + path, Score, {});

    if (!m_loading) {
        m_loading = true;
        emit loadingChanged();
    }
}

void Backend::finished(QNetworkReply *reply) {
    reply->deleteLater();
    const Kind kind = Kind(reply->property("kind").toInt());
    if (kind == Score) {
        scoreFinished(reply);
        return;
    }

    // Details that fail are simply asked for again on the next refresh; the
    // scores are what matter, and their errors are shown.
    const QString key = reply->property("key").toString();
    m_pending.remove(key);
    if (reply->error() != QNetworkReply::NoError) {
        qWarning("puck: %s: %s", qPrintable(key), qPrintable(reply->errorString()));
        if (kind == Standings || kind == Leaders || kind == Goalies) {
            statsFinished(kind, {}, false);
            return;
        }
        if (kind == AhlSeason || kind == AhlSkaters || kind == AhlGoalies) {
            ahlFinished(kind, {}, false);
            return;
        }
        // A game's goals are asked for by the person looking at them, so a
        // failure is shown there; the next refresh asks again.
        if (kind == Landing && key.section(':', 1).toLongLong() == m_detailId && m_detail.value("periods").toList().isEmpty())
            setDetail(m_detailId, false, true);
        return;
    }
    const QByteArray body = reply->readAll();
    if (kind == Standings || kind == Leaders || kind == Goalies) {
        statsFinished(kind, body, true);
        return;
    }
    if (kind == AhlSeason || kind == AhlSkaters || kind == AhlGoalies) {
        ahlFinished(kind, body, true);
        return;
    }
    if (kind == Landing) {
        const qint64 id = key.section(':', 1).toLongLong();
        const QJsonObject landing = QJsonDocument::fromJson(body).object();
        if (landing.isEmpty()) {
            if (id == m_detailId && m_detail.value("periods").toList().isEmpty())
                setDetail(id, false, true);
            return;
        }
        const QVariantList periods = parseScoring(landing);
        if (isFinal(landing.value("gameState").toString()))
            m_scoring.insert(id, periods);
        if (id == m_detailId)
            setDetail(id, false, false, periods);
        return;
    }
    if (kind == Roster) {
        m_rosters.insert(key.section(':', 1), parseGermans(body));
    } else {
        const QJsonObject box = QJsonDocument::fromJson(body).object();
        if (!box.isEmpty())
            m_boxscores.insert(key.section(':', 1).toLongLong(), box);
    }
    updateGermans();
}

void Backend::scoreFinished(QNetworkReply *reply) {
    // An aborted or superseded request is not the one being waited for.
    if (reply != m_reply)
        return;
    m_reply = nullptr;
    m_loading = false;
    emit loadingChanged();

    if (reply->error() != QNetworkReply::NoError) {
        // The technical reason goes to the log; the window says it plainly.
        qWarning("puck: %s", qPrintable(reply->errorString()));
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        setError(status > 0 ? tr("The NHL is not answering right now.")
                            : tr("No connection to the NHL. Check the internet connection."));
        m_refresh.start(hasLiveGames() ? 30 * 1000 : 5 * 60 * 1000);
        return;
    }

    const Day day = parse(reply->readAll());
    if (!day.ok) {
        setError(tr("The NHL sent an answer puck does not understand."));
        m_refresh.start(5 * 60 * 1000);
        return;
    }

    // Only /score/now tells which day the league is on; a dated request keeps
    // the current day we already know. The API redirects /score/now to a
    // dated path, so ask what was requested, not where it ended up.
    if (reply->request().url().path().endsWith("/score/now"))
        m_currentDate = day.date;
    m_date = day.date;
    m_nextGameDay = day.nextGameDay;
    m_games = day.games;
    m_updated = QDateTime::currentDateTime();

    // Box scores fetched while a game was running are stale now.
    for (auto it = m_boxscores.begin(); it != m_boxscores.end();) {
        if (isFinal(it.value().value("gameState").toString()))
            ++it;
        else
            it = m_boxscores.erase(it);
    }

    setError({});
    updateGermans();
    emit gamesChanged();
    // A game that is still running changes its goals; an open detail view
    // follows it.
    if (m_detailId != 0 && !m_scoring.contains(m_detailId))
        requestLanding(m_detailId);
    scheduleRefresh();
}

void Backend::updateGermans() {
    auto request = [this](const QString &key, const QString &path, Kind kind) {
        if (m_pending.contains(key))
            return;
        m_pending.insert(key);
        get(m_baseUrl + path, kind, key);
    };

    bool changed = false;
    for (auto &value : m_games) {
        QVariantMap game = value.toMap();
        const QString state = game.value("state").toString();
        const qint64 id = game.value("id").toLongLong();
        const bool started = isStarted(state);

        QVariantList germans;
        for (const char *side : {"away", "home"}) {
            const QString abbrev = game.value(side).toMap().value("abbrev").toString();
            if (!m_rosters.contains(abbrev)) {
                request("roster:" + abbrev, "/roster/" + abbrev + "/current", Roster);
                continue;
            }
            for (const Player &player : m_rosters.value(abbrev)) {
                QVariantMap entry{{"name", player.name}, {"team", abbrev}, {"position", player.position}};
                if (!started) {
                    entry["status"] = "upcoming";
                } else if (!m_boxscores.contains(id)) {
                    entry["status"] = "loading";
                    request("box:" + QString::number(id), "/gamecenter/" + QString::number(id) + "/boxscore", Boxscore);
                } else {
                    const QVariantMap line = boxscoreLine(m_boxscores.value(id), player.id);
                    if (line.isEmpty()) {
                        entry["status"] = "out";
                    } else {
                        entry.insert(line);
                        // A dressed backup goalie has a line with no ice time.
                        const QString toi = line.value("toi").toString();
                        entry["status"] = line.value("goalie").toBool() && (toi.isEmpty() || toi == "00:00")
                                              ? "backup" : "played";
                    }
                }
                germans.append(entry);
            }
        }
        if (game.value("germans").toList() != germans) {
            game["germans"] = germans;
            value = game;
            changed = true;
        }
    }
    if (changed)
        emit gamesChanged();
}

void Backend::setError(const QString &error) {
    if (error == m_error)
        return;
    m_error = error;
    emit errorChanged();
}

// Live games update every 30 seconds; the current day otherwise every five
// minutes, so games that start while the window is open turn live. Past and
// future days don't change, so they aren't polled.
void Backend::scheduleRefresh() {
    if (hasLiveGames())
        m_refresh.start(30 * 1000);
    else if (isCurrentDay() || !m_date.isValid())
        m_refresh.start(5 * 60 * 1000);
}
