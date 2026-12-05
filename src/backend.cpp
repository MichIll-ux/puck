#include "backend.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>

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

Backend::Backend(const QString &baseUrl, QObject *parent)
    : QObject(parent), m_baseUrl(baseUrl) {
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

QNetworkReply *Backend::get(const QString &path, Kind kind, const QString &key) {
    QNetworkRequest request(QUrl(m_baseUrl + path));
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
    m_reply = get(path, Score, {});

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
        return;
    }
    const QByteArray body = reply->readAll();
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
    scheduleRefresh();
}

void Backend::updateGermans() {
    auto request = [this](const QString &key, const QString &path, Kind kind) {
        if (m_pending.contains(key))
            return;
        m_pending.insert(key);
        get(path, kind, key);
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
