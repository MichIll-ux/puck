#include "backend.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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
        });
    }
    day.ok = true;
    return day;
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

void Backend::load(const QString &path) {
    // Paging quickly through days must not let an older answer land last.
    if (m_reply)
        m_reply->abort();
    m_refresh.stop();

    QNetworkRequest request(QUrl(m_baseUrl + path));
    request.setHeader(QNetworkRequest::UserAgentHeader, "puck/0.1");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(15000);
    m_reply = m_network.get(request);

    if (!m_loading) {
        m_loading = true;
        emit loadingChanged();
    }
}

void Backend::finished(QNetworkReply *reply) {
    reply->deleteLater();
    // An aborted or superseded request is not the one being waited for.
    if (reply != m_reply)
        return;
    m_reply = nullptr;
    m_loading = false;
    emit loadingChanged();

    if (reply->error() != QNetworkReply::NoError) {
        setError(tr("Could not reach the NHL: %1").arg(reply->errorString()));
        scheduleRefresh();
        return;
    }

    const Day day = parse(reply->readAll());
    if (!day.ok) {
        setError(tr("The NHL sent an answer puck does not understand."));
        scheduleRefresh();
        return;
    }

    // Only /score/now tells which day the league is on; a dated request keeps
    // the current day we already know. The API redirects /score/now to a
    // dated path, so ask what was requested, not where it ended up.
    if (reply->request().url().path().endsWith("/score/now"))
        m_currentDate = day.date;
    m_date = day.date;
    m_games = day.games;
    m_updated = QDateTime::currentDateTime();
    setError({});
    emit gamesChanged();
    scheduleRefresh();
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
