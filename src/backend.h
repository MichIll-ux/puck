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

public:
    // The base URL is swappable so tests can point it at a temp directory.
    explicit Backend(const QString &baseUrl = "https://api-web.nhle.com/v1", QObject *parent = nullptr);

    QVariantList games() const { return m_games; }
    QDate date() const { return m_date; }
    QDate nextGameDay() const { return m_nextGameDay; }
    bool isCurrentDay() const { return m_date.isValid() && m_date == m_currentDate; }
    bool hasLiveGames() const;
    QDateTime updated() const { return m_updated; }
    bool loading() const { return m_loading; }
    QString error() const { return m_error; }

    // Reloads what is shown; with nothing loaded yet, the NHL's current day.
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void currentDay();
    Q_INVOKABLE void previousDay();
    Q_INVOKABLE void nextDay();
    Q_INVOKABLE void showNextGameDay();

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

signals:
    void gamesChanged();
    void loadingChanged();
    void errorChanged();

private:
    enum Kind { Score, Roster, Boxscore };

    void load(const QString &path);
    QNetworkReply *get(const QString &path, Kind kind, const QString &key);
    void finished(QNetworkReply *reply);
    void scoreFinished(QNetworkReply *reply);
    void setError(const QString &error);
    void scheduleRefresh();
    // Fills in each game's German players from what is cached and asks for
    // whatever rosters and box scores are still missing.
    void updateGermans();

    QString m_baseUrl;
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
};
