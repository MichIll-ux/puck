#pragma once

#include <QDate>
#include <QDateTime>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVariantList>

class QNetworkReply;

// Loads one NHL game day from the public api-web.nhle.com score endpoint and
// hands QML a flat list of games. Live days refresh themselves.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList games READ games NOTIFY gamesChanged)
    Q_PROPERTY(QDate date READ date NOTIFY gamesChanged)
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

    struct Day {
        QDate date;
        QDate currentDate;
        QVariantList games;
        bool ok = false;
    };
    static Day parse(const QByteArray &json);

signals:
    void gamesChanged();
    void loadingChanged();
    void errorChanged();

private:
    void load(const QString &path);
    void finished(QNetworkReply *reply);
    void setError(const QString &error);
    void scheduleRefresh();

    QString m_baseUrl;
    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_reply;
    QVariantList m_games;
    QDate m_date, m_currentDate;
    QDateTime m_updated;
    bool m_loading = false;
    QString m_error;
    QTimer m_refresh;
};
