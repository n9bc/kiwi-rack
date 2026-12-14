// SPDX-License-Identifier: GPL-3.0-or-later
#include "EngineStarter.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

EngineStarter::EngineStarter(QObject *parent) : QObject(parent)
{
    m_engine.setProcessChannelMode(QProcess::ForwardedChannels);
}

EngineStarter::~EngineStarter()
{
    if (m_engine.state() == QProcess::NotRunning) return;
    m_engine.terminate();
    if (!m_engine.waitForFinished(5000)) m_engine.kill();
}

QString EngineStarter::configPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/nice-rack/rack.json";
}

void EngineStarter::startIfNeeded(bool connected)
{
    if (connected || m_engine.state() != QProcess::NotRunning) return;
    QString exe = QCoreApplication::applicationDirPath() + "/kiwi-rack-engine";
#ifdef Q_OS_WIN
    exe += ".exe";
#endif
    if (!QFileInfo(exe).isExecutable()) exe = QStandardPaths::findExecutable("kiwi-rack-engine");
    if (exe.isEmpty()) {
        qWarning("Nice Rack: no engine is running and kiwi-rack-engine was not found");
        return;
    }
    const QString config = configPath();
    if (!QFileInfo::exists(config)) {
        // Six radios for Audition to fill. homeGrid (a Maidenhead locator) gives the picker distances.
        QJsonArray fronts;
        for (int i = 1; i <= 6; ++i) fronts.append(QJsonObject{{"name", QString("Radio %1").arg(i)}, {"auto", true}});
        QDir().mkpath(QFileInfo(config).absolutePath());
        QFile f(config);
        if (f.open(QIODevice::WriteOnly))
            f.write(QJsonDocument(QJsonObject{{"tci", "ws://127.0.0.1:40001"}, {"frontEnds", fronts}}).toJson());
    }
    qInfo("Nice Rack: starting %s --config %s", qPrintable(exe), qPrintable(config));
    m_engine.start(exe, {"--config", config});
}
