// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "EngineStarter.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QNetworkProxy>
#include <QTcpSocket>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

EngineStarter::EngineStarter(QObject *parent) : QObject(parent)
{
#ifdef Q_OS_WIN
    // The window has no console to share, so the engine runs without one and writes a log.
    m_engine.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) {
        a->flags |= CREATE_NO_WINDOW;
    });
    m_engine.setProcessChannelMode(QProcess::MergedChannels);
#else
    m_engine.setProcessChannelMode(QProcess::ForwardedChannels);
#endif
}

EngineStarter::~EngineStarter()
{
    if (m_engine.state() == QProcess::NotRunning) return;
#ifdef Q_OS_WIN
    m_engine.closeWriteChannel();  // the engine stops when its input closes (no SIGTERM here)
#else
    m_engine.terminate();
#endif
    if (!m_engine.waitForFinished(5000)) m_engine.kill();
}

bool EngineStarter::answers(const QUrl &engine)
{
    QTcpSocket probe;
    probe.setProxy(QNetworkProxy::NoProxy);
    probe.connectToHost(engine.host(), quint16(engine.port(40110)));
    return probe.waitForConnected(500);
}

QString EngineStarter::configPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/nice-rack/rack.json";
}

void EngineStarter::startIfNeeded(bool connected)
{
    if (connected || m_engine.state() != QProcess::NotRunning || m_starts >= 3) return;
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
            f.write(QJsonDocument(QJsonObject{{"tci", "ws://127.0.0.1:40001"},
                                               {"clientName", "KA0XYZ"},  // the user's callsign goes here
                                               {"frontEnds", fronts}})
                        .toJson());
    }
    QStringList args{"--config", config};
#ifdef Q_OS_WIN
    args << "--quit-when-stdin-closes";
    m_engine.setStandardOutputFile(QFileInfo(config).absolutePath() + "/engine.log", QIODevice::Truncate);
#endif
    qInfo("Nice Rack: starting %s %s", qPrintable(exe), qPrintable(args.join(' ')));
    ++m_starts;
    m_engine.start(exe, args);
}
