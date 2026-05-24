#ifndef FLIGHTLOGGER_H
#define FLIGHTLOGGER_H

#include <QObject>
#include <QDateTime>
#include <QFile>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QStringList>

class LinkManager;

class FlightLogger : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool recording READ recording NOTIFY recordingChanged)
    Q_PROPERTY(bool reportAvailable READ reportAvailable NOTIFY reportAvailableChanged)
    Q_PROPERTY(QString activeLogPath READ activeLogPath NOTIFY activeLogPathChanged)
    Q_PROPERTY(QString suggestedReportFileName READ suggestedReportFileName NOTIFY suggestedReportFileNameChanged)

public:
    explicit FlightLogger(QObject *parent = nullptr);

    void setLinkManager(LinkManager *linkManager);

    bool recording() const;
    bool reportAvailable() const;
    QString activeLogPath() const;
    QString suggestedReportFileName() const;

    Q_INVOKABLE bool startFlight();
    Q_INVOKABLE void finishFlight(const QString &reason = QString());
    Q_INVOKABLE void logWaypointReached(int index);
    Q_INVOKABLE QVariantList standardDirectories() const;
    Q_INVOKABLE QString defaultDirectory() const;
    Q_INVOKABLE QVariantMap generateReport(const QString &directoryPath,
                                           const QString &fileName);

signals:
    void recordingChanged();
    void reportAvailableChanged();
    void activeLogPathChanged();
    void suggestedReportFileNameChanged();
    void infoMessage(const QString &message);
    void lastErrorChanged(const QString &message);

private slots:
    void writePeriodicSample();
    void onLinkConnectedChanged();
    void onLinkError(const QString &message);
    void onLinkInfo(const QString &message);

private:
    struct ParsedLogData {
        bool hasMissionStart = false;
        bool hasMissionEnd = false;
        QDateTime startTime;
        QDateTime endTime;
        int startBattery = -1;
        int endBattery = -1;
        int sampleCount = 0;
        double speedSum = 0.0;
        QStringList errorLines;
        QStringList detailLines;
    };

    void setRecording(bool recording);
    void setLastLogPath(const QString &path);
    QString logsDirectory() const;
    QString sanitizeToken(const QString &value) const;
    QString normalizeDirectory(const QString &directoryPath) const;
    QString normalizeReportFileName(const QString &fileName) const;
    QString createLogFilePath() const;
    QString findLatestRawLogPath() const;
    void writeEventLine(const QString &eventType, const QVariantMap &fields = QVariantMap());
    void writeSampleLine();
    ParsedLogData parseRawLog(const QString &filePath, QString *errorMessage) const;
    QString formatDetailLine(const QString &type,
                             const QDateTime &timestamp,
                             const QVariantMap &fields) const;

private:
    LinkManager *m_linkManager = nullptr;
    QFile m_logFile;
    QTimer m_sampleTimer;
    bool m_recording = false;
    QString m_lastLogPath;
    QString m_suggestedReportFileName;
    bool m_lastKnownConnected = false;
};

#endif // FLIGHTLOGGER_H
