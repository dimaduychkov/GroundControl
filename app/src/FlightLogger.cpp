#include "FlightLogger.h"

#include "LinkManager.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringList>
#include <QTextStream>

FlightLogger::FlightLogger(QObject *parent)
    : QObject(parent)
{
    m_sampleTimer.setInterval(1000);
    connect(&m_sampleTimer, &QTimer::timeout, this, &FlightLogger::writePeriodicSample);

    const QString latestLog = findLatestRawLogPath();
    if (!latestLog.isEmpty()) {
        m_lastLogPath = latestLog;
        m_suggestedReportFileName = QStringLiteral("flight_report_%1.txt")
                .arg(QFileInfo(latestLog).completeBaseName().remove(QStringLiteral("flight_raw_")));
    }
}

void FlightLogger::setLinkManager(LinkManager *linkManager)
{
    if (m_linkManager == linkManager)
        return;

    if (m_linkManager)
        disconnect(m_linkManager, nullptr, this, nullptr);

    m_linkManager = linkManager;
    m_lastKnownConnected = m_linkManager ? m_linkManager->connected() : false;

    if (!m_linkManager)
        return;

    connect(m_linkManager, &LinkManager::connectedChanged,
            this, &FlightLogger::onLinkConnectedChanged);
    connect(m_linkManager, &LinkManager::lastErrorChanged,
            this, &FlightLogger::onLinkError);
    connect(m_linkManager, &LinkManager::infoMessage,
            this, &FlightLogger::onLinkInfo);
    connect(m_linkManager, &LinkManager::waypointReached,
            this, &FlightLogger::logWaypointReached);
}

bool FlightLogger::recording() const
{
    return m_recording;
}

bool FlightLogger::reportAvailable() const
{
    return !m_lastLogPath.isEmpty() && QFileInfo::exists(m_lastLogPath);
}

QString FlightLogger::activeLogPath() const
{
    return m_lastLogPath;
}

QString FlightLogger::suggestedReportFileName() const
{
    return m_suggestedReportFileName.isEmpty()
            ? QStringLiteral("flight_report_%1.txt").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")))
            : m_suggestedReportFileName;
}

QString FlightLogger::logsDirectory() const
{
    QString baseDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (baseDir.isEmpty())
        baseDir = QDir::homePath() + QStringLiteral("/GroundControl");

    QDir dir(baseDir);
    dir.mkpath(QStringLiteral("flight_logs"));
    return dir.filePath(QStringLiteral("flight_logs"));
}

QString FlightLogger::sanitizeToken(const QString &value) const
{
    QString result = value;
    result.replace(QLatin1Char('\n'), QLatin1Char(' '));
    result.replace(QLatin1Char('\r'), QLatin1Char(' '));
    result.replace(QLatin1Char('|'), QLatin1Char('/'));
    return result.trimmed();
}

QString FlightLogger::normalizeDirectory(const QString &directoryPath) const
{
    QString path = directoryPath.trimmed();
    if (path.isEmpty())
        path = defaultDirectory();
    return QDir::cleanPath(path);
}

QString FlightLogger::normalizeReportFileName(const QString &fileName) const
{
    QString normalized = fileName.trimmed();
    if (normalized.isEmpty())
        normalized = suggestedReportFileName();
    if (!normalized.endsWith(QStringLiteral(".txt"), Qt::CaseInsensitive))
        normalized += QStringLiteral(".txt");
    return normalized;
}

QString FlightLogger::createLogFilePath() const
{
    const QString timestamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss"));
    return QDir(logsDirectory()).filePath(QStringLiteral("flight_raw_%1.log").arg(timestamp));
}

QString FlightLogger::findLatestRawLogPath() const
{
    QDir dir(logsDirectory());
    const QFileInfoList files = dir.entryInfoList(QStringList() << QStringLiteral("flight_raw_*.log"),
                                                  QDir::Files,
                                                  QDir::Time);
    if (files.isEmpty())
        return QString();
    return files.first().absoluteFilePath();
}

void FlightLogger::setRecording(bool recording)
{
    if (m_recording == recording)
        return;
    m_recording = recording;
    emit recordingChanged();
}

void FlightLogger::setLastLogPath(const QString &path)
{
    const bool hadReport = reportAvailable();
    const QString previousPath = m_lastLogPath;
    const QString previousSuggested = suggestedReportFileName();

    m_lastLogPath = path;
    if (!path.isEmpty()) {
        const QString base = QFileInfo(path).completeBaseName().remove(QStringLiteral("flight_raw_"));
        m_suggestedReportFileName = QStringLiteral("flight_report_%1.txt").arg(base);
    } else {
        m_suggestedReportFileName.clear();
    }

    if (previousPath != m_lastLogPath)
        emit activeLogPathChanged();
    if (previousSuggested != suggestedReportFileName())
        emit suggestedReportFileNameChanged();
    if (hadReport != reportAvailable())
        emit reportAvailableChanged();
}

bool FlightLogger::startFlight()
{
    if (m_recording)
        return true;

    const QString filePath = createLogFilePath();
    m_logFile.setFileName(filePath);
    if (!m_logFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        const QString message = QStringLiteral("Не удалось открыть лог полёта: %1").arg(filePath);
        emit lastErrorChanged(message);
        return false;
    }

    setLastLogPath(filePath);
    writeEventLine(QStringLiteral("MISSION_START"), {
                       { QStringLiteral("battery"), m_linkManager ? m_linkManager->battery() : -1 }
                   });
    writeSampleLine();
    m_lastKnownConnected = m_linkManager ? m_linkManager->connected() : false;
    m_sampleTimer.start();
    setRecording(true);

    emit infoMessage(QStringLiteral("Лог полёта запущен: %1").arg(filePath));
    return true;
}

void FlightLogger::finishFlight(const QString &reason)
{
    if (!m_recording)
        return;

    writeSampleLine();
    QVariantMap fields;
    fields.insert(QStringLiteral("battery"), m_linkManager ? m_linkManager->battery() : -1);
    if (!reason.trimmed().isEmpty())
        fields.insert(QStringLiteral("reason"), sanitizeToken(reason));
    writeEventLine(QStringLiteral("MISSION_END"), fields);

    m_sampleTimer.stop();
    m_logFile.flush();
    m_logFile.close();
    setRecording(false);

    emit infoMessage(QStringLiteral("Лог полёта завершён"));
}

void FlightLogger::logWaypointReached(int index)
{
    if (!m_recording)
        return;

    writeEventLine(QStringLiteral("WAYPOINT_REACHED"), {
                       { QStringLiteral("index"), index + 1 }
                   });
}

QVariantList FlightLogger::standardDirectories() const
{
    QVariantList result;

    const auto appendIfValid = [&result](const QString &name, const QString &path) {
        if (path.isEmpty())
            return;
        QVariantMap item;
        item.insert(QStringLiteral("name"), name);
        item.insert(QStringLiteral("path"), QDir::cleanPath(path));
        result.append(item);
    };

    appendIfValid(QStringLiteral("Документы"), QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
    appendIfValid(QStringLiteral("Загрузки"), QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
    appendIfValid(QStringLiteral("Данные приложения"), QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    appendIfValid(QStringLiteral("Домашняя папка"), QDir::homePath());

    return result;
}

QString FlightLogger::defaultDirectory() const
{
    const QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (!documents.isEmpty())
        return QDir::cleanPath(documents);

    const QString downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (!downloads.isEmpty())
        return QDir::cleanPath(downloads);

    const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (!appData.isEmpty())
        return QDir::cleanPath(appData);

    return QDir::cleanPath(QDir::homePath());
}

void FlightLogger::writeEventLine(const QString &eventType, const QVariantMap &fields)
{
    if (!m_logFile.isOpen())
        return;

    QStringList tokens;
    tokens << QStringLiteral("EVENT")
           << QDateTime::currentDateTimeUtc().toString(Qt::ISODate)
           << eventType;

    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it)
        tokens << QStringLiteral("%1=%2").arg(it.key(), sanitizeToken(it.value().toString()));

    QTextStream stream(&m_logFile);
    stream << tokens.join(QStringLiteral("|")) << "\n";
    stream.flush();
    m_logFile.flush();
}

void FlightLogger::writeSampleLine()
{
    if (!m_logFile.isOpen() || !m_linkManager)
        return;

    QStringList tokens;
    tokens << QStringLiteral("SAMPLE")
           << QDateTime::currentDateTimeUtc().toString(Qt::ISODate)
           << QStringLiteral("lat=%1").arg(QString::number(m_linkManager->lat(), 'f', 7))
           << QStringLiteral("lon=%1").arg(QString::number(m_linkManager->lon(), 'f', 7))
           << QStringLiteral("alt=%1").arg(QString::number(m_linkManager->alt(), 'f', 2))
           << QStringLiteral("speed=%1").arg(QString::number(m_linkManager->groundspeed(), 'f', 2))
           << QStringLiteral("battery=%1").arg(m_linkManager->battery())
           << QStringLiteral("connected=%1").arg(m_linkManager->connected() ? 1 : 0);

    QTextStream stream(&m_logFile);
    stream << tokens.join(QStringLiteral("|")) << "\n";
    stream.flush();
    m_logFile.flush();
}

void FlightLogger::writePeriodicSample()
{
    if (!m_recording)
        return;
    writeSampleLine();
}

void FlightLogger::onLinkConnectedChanged()
{
    if (!m_linkManager || !m_recording)
        return;

    const bool connected = m_linkManager->connected();
    if (connected == m_lastKnownConnected)
        return;

    m_lastKnownConnected = connected;
    writeEventLine(connected ? QStringLiteral("LINK_RESTORED") : QStringLiteral("LINK_LOST"));
}

void FlightLogger::onLinkError(const QString &message)
{
    if (!m_recording)
        return;

    writeEventLine(QStringLiteral("ERROR"), {
                       { QStringLiteral("message"), sanitizeToken(message) }
                   });
}

void FlightLogger::onLinkInfo(const QString &message)
{
    if (!m_recording)
        return;

    writeEventLine(QStringLiteral("INFO"), {
                       { QStringLiteral("message"), sanitizeToken(message) }
                   });
}

FlightLogger::ParsedLogData FlightLogger::parseRawLog(const QString &filePath, QString *errorMessage) const
{
    ParsedLogData data;

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (errorMessage)
            *errorMessage = QStringLiteral("Не удалось открыть лог полёта: %1").arg(filePath);
        return data;
    }

    QTextStream stream(&file);
    stream.setCodec("UTF-8");
    while (!stream.atEnd()) {
        const QString line = stream.readLine().trimmed();
        if (line.isEmpty())
            continue;

        const QStringList parts = line.split(QStringLiteral("|"));
        if (parts.size() < 2)
            continue;

        const QString type = parts.at(0);
        const QDateTime timestamp = QDateTime::fromString(parts.at(1), Qt::ISODate);
        QVariantMap fields;
        QString eventType;

        int startIndex = 2;
        if (type == QStringLiteral("EVENT") && parts.size() >= 3) {
            eventType = parts.at(2);
            startIndex = 3;
        }

        for (int i = startIndex; i < parts.size(); ++i) {
            const QString token = parts.at(i);
            const int eqPos = token.indexOf(QLatin1Char('='));
            if (eqPos <= 0)
                continue;
            const QString key = token.left(eqPos);
            const QString value = token.mid(eqPos + 1);
            fields.insert(key, value);
        }

        if (type == QStringLiteral("SAMPLE")) {
            const double speed = fields.value(QStringLiteral("speed")).toString().toDouble();
            data.speedSum += speed;
            data.sampleCount += 1;
            if (data.startBattery < 0)
                data.startBattery = fields.value(QStringLiteral("battery")).toString().toInt();
            data.endBattery = fields.value(QStringLiteral("battery")).toString().toInt();
            data.detailLines << formatDetailLine(type, timestamp, fields);
            continue;
        }

        if (type != QStringLiteral("EVENT"))
            continue;

        if (eventType == QStringLiteral("MISSION_START")) {
            data.hasMissionStart = true;
            data.startTime = timestamp;
            const int battery = fields.value(QStringLiteral("battery")).toString().toInt();
            if (battery >= 0)
                data.startBattery = battery;
        } else if (eventType == QStringLiteral("MISSION_END")) {
            data.hasMissionEnd = true;
            data.endTime = timestamp;
            const int battery = fields.value(QStringLiteral("battery")).toString().toInt();
            if (battery >= 0)
                data.endBattery = battery;
        }

        const QString detailLine = formatDetailLine(eventType, timestamp, fields);
        if (!detailLine.isEmpty())
            data.detailLines << detailLine;

        if (eventType == QStringLiteral("ERROR") || eventType == QStringLiteral("LINK_LOST"))
            data.errorLines << detailLine;
    }

    if (!data.hasMissionStart && data.sampleCount == 0 && errorMessage)
        *errorMessage = QStringLiteral("Лог полёта пуст или имеет неверный формат");

    return data;
}

QString FlightLogger::formatDetailLine(const QString &type,
                                       const QDateTime &timestamp,
                                       const QVariantMap &fields) const
{
    const QString timeText = timestamp.isValid()
            ? timestamp.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))
            : QStringLiteral("неизвестное время");

    if (type == QStringLiteral("SAMPLE")) {
        return QStringLiteral("[%1] Коорд.: %2, %3; Высота: %4 м; Скорость: %5 м/с; Батарея: %6%%; Связь: %7")
                .arg(timeText,
                     fields.value(QStringLiteral("lat")).toString(),
                     fields.value(QStringLiteral("lon")).toString(),
                     fields.value(QStringLiteral("alt")).toString(),
                     fields.value(QStringLiteral("speed")).toString(),
                     fields.value(QStringLiteral("battery")).toString(),
                     fields.value(QStringLiteral("connected")).toString() == QStringLiteral("1") ? QStringLiteral("есть") : QStringLiteral("нет"));
    }

    if (type == QStringLiteral("MISSION_START"))
        return QStringLiteral("[%1] Начало полёта. Батарея: %2%%")
                .arg(timeText, fields.value(QStringLiteral("battery")).toString());

    if (type == QStringLiteral("MISSION_END"))
        return QStringLiteral("[%1] Завершение полёта. Батарея: %2%%")
                .arg(timeText, fields.value(QStringLiteral("battery")).toString());

    if (type == QStringLiteral("WAYPOINT_REACHED"))
        return QStringLiteral("[%1] Достигнута точка маршрута №%2")
                .arg(timeText, fields.value(QStringLiteral("index")).toString());

    if (type == QStringLiteral("LINK_LOST"))
        return QStringLiteral("[%1] Ошибка: связь с дроном потеряна").arg(timeText);

    if (type == QStringLiteral("LINK_RESTORED"))
        return QStringLiteral("[%1] Связь с дроном восстановлена").arg(timeText);

    if (type == QStringLiteral("ERROR"))
        return QStringLiteral("[%1] Ошибка: %2").arg(timeText, fields.value(QStringLiteral("message")).toString());

    if (type == QStringLiteral("INFO"))
        return QStringLiteral("[%1] Событие: %2").arg(timeText, fields.value(QStringLiteral("message")).toString());

    return QStringLiteral("[%1] %2").arg(timeText, type);
}

QVariantMap FlightLogger::generateReport(const QString &directoryPath,
                                         const QString &fileName)
{
    QVariantMap result;

    if (m_lastLogPath.isEmpty() || !QFileInfo::exists(m_lastLogPath)) {
        const QString message = QStringLiteral("Нет доступного лога полёта для формирования отчёта");
        emit lastErrorChanged(message);
        result.insert(QStringLiteral("ok"), false);
        result.insert(QStringLiteral("message"), message);
        return result;
    }

    QString parseError;
    const ParsedLogData data = parseRawLog(m_lastLogPath, &parseError);
    if (!parseError.isEmpty()) {
        emit lastErrorChanged(parseError);
        result.insert(QStringLiteral("ok"), false);
        result.insert(QStringLiteral("message"), parseError);
        return result;
    }

    const QString normalizedDir = normalizeDirectory(directoryPath);
    QDir dir(normalizedDir);
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        const QString message = QStringLiteral("Не удалось создать папку: %1").arg(normalizedDir);
        emit lastErrorChanged(message);
        result.insert(QStringLiteral("ok"), false);
        result.insert(QStringLiteral("message"), message);
        return result;
    }

    const QString reportFileName = normalizeReportFileName(fileName);
    const QString fullPath = dir.filePath(reportFileName);
    QSaveFile reportFile(fullPath);
    if (!reportFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        const QString message = QStringLiteral("Не удалось открыть файл отчёта: %1").arg(fullPath);
        emit lastErrorChanged(message);
        result.insert(QStringLiteral("ok"), false);
        result.insert(QStringLiteral("message"), message);
        return result;
    }

    QTextStream out(&reportFile);
    out.setCodec("UTF-8");
    out.setGenerateByteOrderMark(true);

    const QDateTime start = data.startTime.isValid() ? data.startTime.toLocalTime() : QDateTime();
    const QDateTime end = data.endTime.isValid() ? data.endTime.toLocalTime() : QDateTime();
    const qint64 durationSecs = (start.isValid() && end.isValid()) ? start.secsTo(end) : 0;
    const int hours = int(durationSecs / 3600);
    const int minutes = int((durationSecs % 3600) / 60);
    const int seconds = int(durationSecs % 60);
    const double avgSpeed = data.sampleCount > 0 ? data.speedSum / double(data.sampleCount) : 0.0;
    const int batteryUsed = (data.startBattery >= 0 && data.endBattery >= 0) ? (data.startBattery - data.endBattery) : -1;

    out << QString::fromUtf8(u8"Отчёт о полёте\n\n");
    out << QString::fromUtf8(u8"Лог полёта: ") << m_lastLogPath << "\n";
    out << QString::fromUtf8(u8"Время начала: ") << (start.isValid() ? start.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")) : QString::fromUtf8(u8"неизвестно")) << "\n";
    out << QString::fromUtf8(u8"Время окончания: ") << (end.isValid() ? end.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")) : QString::fromUtf8(u8"неизвестно")) << "\n";
    out << QString::fromUtf8(u8"Длительность полёта: ") << hours << QString::fromUtf8(u8" ч ") << minutes << QString::fromUtf8(u8" мин ") << seconds << QString::fromUtf8(u8" с\n");
    out << QString::fromUtf8(u8"Средняя скорость: ") << QString::number(avgSpeed, 'f', 2) << QString::fromUtf8(u8" м/с\n");
    out << QString::fromUtf8(u8"Начальный заряд батареи: ") << (data.startBattery >= 0 ? QString::number(data.startBattery) + "%" : QString::fromUtf8(u8"неизвестно")) << "\n";
    out << QString::fromUtf8(u8"Конечный заряд батареи: ") << (data.endBattery >= 0 ? QString::number(data.endBattery) + "%" : QString::fromUtf8(u8"неизвестно")) << "\n";
    out << QString::fromUtf8(u8"Израсходовано батареи: ") << (batteryUsed >= 0 ? QString::number(batteryUsed) + "%" : QString::fromUtf8(u8"неизвестно")) << "\n";
    out << QString::fromUtf8(u8"Количество телеметрических записей: ") << data.sampleCount << "\n\n";

    out << QString::fromUtf8(u8"Ошибки при полёте:\n");
    if (data.errorLines.isEmpty()) {
        out << QString::fromUtf8(u8"- Не зафиксированы\n");
    } else {
        for (const QString &line : data.errorLines)
            out << "- " << line << "\n";
    }

    out << QString::fromUtf8(u8"\nПодробные данные:\n");
    for (const QString &line : data.detailLines)
        out << line << "\n";

    if (!reportFile.commit()) {
        const QString message = QStringLiteral("Не удалось сохранить отчёт: %1").arg(fullPath);
        emit lastErrorChanged(message);
        result.insert(QStringLiteral("ok"), false);
        result.insert(QStringLiteral("message"), message);
        return result;
    }

    const QString message = QStringLiteral("Отчёт сохранён: %1").arg(fullPath);
    emit infoMessage(message);
    result.insert(QStringLiteral("ok"), true);
    result.insert(QStringLiteral("message"), message);
    result.insert(QStringLiteral("filePath"), fullPath);
    return result;
}
