#pragma once

#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QTimer>
#include <QVariantList>

class QNetworkReply;

// Loads one NHL game day from the public api-web.nhle.com score endpoint and
// hands QML a flat list of games. Each game also carries the German players
// of both teams with their stats from the game's box score. Live days
// refresh themselves.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList games READ games NOTIFY gamesChanged)
    Q_PROPERTY(QDate date READ date NOTIFY gamesChanged)
    Q_PROPERTY(QDate nextGameDay READ nextGameDay NOTIFY gamesChanged)
    Q_PROPERTY(bool isCurrentDay READ isCurrentDay NOTIFY gamesChanged)
    Q_PROPERTY(bool hasLiveGames READ hasLiveGames NOTIFY gamesChanged)
    Q_PROPERTY(QDateTime updated READ updated NOTIFY gamesChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    // The goals of the game whose detail view is open: {id, loading, failed,
    // periods}, empty while none is open.
    Q_PROPERTY(QVariantMap detail READ detail NOTIFY detailChanged)
    // The statistics center: {east, west, points, goals, assists, goalies, loading,
    // failed, updated}. Each list is empty until it has arrived.
    Q_PROPERTY(QVariantMap stats READ stats NOTIFY statsChanged)
    // The German players of the AHL: {skaters, goalies, season, loading,
    // failed, updated}.
    Q_PROPERTY(QVariantMap ahl READ ahl NOTIFY ahlChanged)

public:
    // The base URLs are swappable so tests can point them at a temp directory.
    // The goalie table comes from the league's statistics service, the rest
    // from the web API; the AHL's numbers come from its own statistics feed.
    explicit Backend(const QString &baseUrl = "https://api-web.nhle.com/v1",
                     const QString &statsUrl = "https://api.nhle.com/stats/rest/en",
                     const QString &ahlUrl = "https://lscluster.hockeytech.com/feed/index.php",
                     QObject *parent = nullptr);

    QVariantList games() const { return m_games; }
    QDate date() const { return m_date; }
    QDate nextGameDay() const { return m_nextGameDay; }
    bool isCurrentDay() const { return m_date.isValid() && m_date == m_currentDate; }
    bool hasLiveGames() const;
    QDateTime updated() const { return m_updated; }
    bool loading() const { return m_loading; }
    QString error() const { return m_error; }
    QVariantMap detail() const { return m_detail; }
    QVariantMap stats() const { return m_stats; }
    QVariantMap ahl() const { return m_ahl; }

    // Reloads what is shown; with nothing loaded yet, the NHL's current day.
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void currentDay();
    Q_INVOKABLE void previousDay();
    Q_INVOKABLE void nextDay();
    Q_INVOKABLE void showNextGameDay();
    // Opens the goals of one game; a live game is fetched again on every
    // refresh until closeDetail().
    Q_INVOKABLE void showDetail(qint64 gameId);
    Q_INVOKABLE void closeDetail();
    // Loads standings and leaders; unless forced, what arrived in the last
    // five minutes is kept.
    Q_INVOKABLE void loadStats(bool force = false);
    // Loads the German players of the AHL; unless forced, what arrived in the
    // last 15 minutes is kept (the feed is large).
    Q_INVOKABLE void loadAhl(bool force = false);

    struct Day {
        QDate date;
        QDate currentDate;
        QDate nextGameDay;
        QVariantList games;
        bool ok = false;
    };
    static Day parse(const QByteArray &json);

    struct Player {
        int id = 0;
        QString name;
        QString position;
    };
    // The players of a roster born in Germany. The API publishes the country
    // of birth, not the nationality, so that is what "German" means here.
    static QList<Player> parseGermans(const QByteArray &json);
    // One player's line from a box score, empty when he did not dress.
    static QVariantMap boxscoreLine(const QJsonObject &boxscore, int playerId);
    // The scoring summary of a game's landing page: one entry per period that
    // had goals, each with its goals in order, scorer and assists included.
    static QVariantList parseScoring(const QJsonObject &landing);

    // Both conferences of the standings, best team first, with the season.
    static QVariantMap parseStandings(const QByteArray &json);
    // The skater leaders: {goals, assists, points}, ties sharing a rank.
    static QVariantMap parseLeaders(const QByteArray &json);
    static QVariantList parseGoalies(const QByteArray &json);

    // The AHL feed: the season to show (the newest regular season that has
    // started by `today`), then the players born in Germany.
    static QVariantMap parseAhlSeason(const QByteArray &json, const QDate &today);
    static QVariantList parseAhlSkaters(const QByteArray &json);
    static QVariantList parseAhlGoalies(const QByteArray &json);
    // The AHL gives the birthplace as "Town, Country"; its country field is empty.
    static bool bornInGermany(const QString &birthplace);

signals:
    void gamesChanged();
    void loadingChanged();
    void errorChanged();
    void detailChanged();
    void statsChanged();
    void ahlChanged();

private:
    enum Kind { Score, Roster, Boxscore, Landing, Standings, Leaders, Goalies, AhlSeason, AhlSkaters, AhlGoalies };

    void load(const QString &path);
    QNetworkReply *get(const QString &url, Kind kind, const QString &key);
    void finished(QNetworkReply *reply);
    void scoreFinished(QNetworkReply *reply);
    void setError(const QString &error);
    void scheduleRefresh();
    // Fills in each game's German players from what is cached and asks for
    // whatever rosters and box scores are still missing.
    void updateGermans();
    void requestLanding(qint64 gameId);
    void statsFinished(Kind kind, const QByteArray &body, bool ok);
    void ahlFinished(Kind kind, const QByteArray &body, bool ok);
    QString ahlRequest(const QString &query) const;
    void setDetail(qint64 gameId, bool loading, bool failed, const QVariantList &periods = {});

    QString m_baseUrl, m_statsUrl, m_ahlUrl, m_ahlKey;
    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_reply;
    QVariantList m_games;
    QDate m_date, m_currentDate, m_nextGameDay;
    QDateTime m_updated;
    bool m_loading = false;
    QString m_error;
    QTimer m_refresh;

    // Rosters change rarely, so they are kept for the whole session; box
    // scores of finished games never change, live ones are fetched again on
    // every refresh.
    QHash<QString, QList<Player>> m_rosters;
    QHash<qint64, QJsonObject> m_boxscores;
    QSet<QString> m_pending;

    // Goals of finished games never change either.
    QHash<qint64, QVariantList> m_scoring;
    qint64 m_detailId = 0;
    QVariantMap m_detail;

    QVariantMap m_stats;
    bool m_statsFailed = false;

    QVariantMap m_ahl;
    bool m_ahlFailed = false;
};
