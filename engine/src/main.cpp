// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack engine, run without a Front End: follows the SDR program over TCI
// and records each Over while Armed.
//
//   kiwi-rack-engine --config rack.json [--arm]
#include "rack/Rack.h"
#include "rack/RackConfig.h"
#include "rack/RackServer.h"

#include <QCommandLineParser>
#include <QCoreApplication>

#ifdef Q_OS_UNIX
#include <QSocketNotifier>
#include <csignal>
#include <sys/socket.h>
#include <unistd.h>

namespace {
int quitPipe[2] = {-1, -1};

// SIGTERM (a Front End closing, systemd, logout) and Ctrl-C end the engine the normal way, so an
// Over being recorded is closed and saved rather than cut off.
void quitOnSignals(QCoreApplication &app) {
    if (::socketpair(AF_UNIX, SOCK_STREAM, 0, quitPipe) != 0) return;
    auto *n = new QSocketNotifier(quitPipe[1], QSocketNotifier::Read, &app);
    QObject::connect(n, &QSocketNotifier::activated, &app, [] { QCoreApplication::quit(); });
    struct sigaction sa = {};
    sa.sa_handler = [](int) {
        const char c = 1;
        [[maybe_unused]] const auto r = ::write(quitPipe[0], &c, 1);
    };
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(SIGTERM, &sa, nullptr);
    sigaction(SIGINT, &sa, nullptr);
}
}  // namespace
#endif

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <thread>

namespace {
void quitSoon() {
    QMetaObject::invokeMethod(QCoreApplication::instance(), &QCoreApplication::quit, Qt::QueuedConnection);
}

// Ctrl-C, Ctrl-Break and closing the console window end the engine the normal way, as signals
// do on Linux. Windows ends the process when the handler returns from a close, so wait for it.
BOOL WINAPI onConsoleControl(DWORD event) {
    quitSoon();
    if (event == CTRL_CLOSE_EVENT || event == CTRL_LOGOFF_EVENT || event == CTRL_SHUTDOWN_EVENT)
        Sleep(4000);
    return TRUE;
}

// Windows has no SIGTERM to send a windowless process, so the Front End that started the engine
// asks it to stop by closing its standard input.
void quitWhenStdinCloses() {
    std::thread([] {
        HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
        char buffer[256];
        DWORD n = 0;
        while (ReadFile(in, buffer, sizeof buffer, &n, nullptr) && n > 0) {
        }
        quitSoon();
    }).detach();
}
}  // namespace
#endif

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("kiwi-rack-engine"));
    QCoreApplication::setApplicationVersion(QStringLiteral(PROJECT_VERSION));

    QCommandLineParser args;
    args.setApplicationDescription(QStringLiteral("Nice Rack engine"));
    args.addHelpOption();
    args.addVersionOption();
    const QCommandLineOption config({QStringLiteral("c"), QStringLiteral("config")},
                                    QStringLiteral("Rack settings file (JSON)."),
                                    QStringLiteral("file"));
    const QCommandLineOption arm(QStringLiteral("arm"), QStringLiteral("Start Armed."));
    const QCommandLineOption port(QStringLiteral("port"),
                                  QStringLiteral("Port for the Front End screens (default 40110)."),
                                  QStringLiteral("port"), QString::number(kr::rack::RackServer::kDefaultPort));
    const QCommandLineOption stdinStop(QStringLiteral("quit-when-stdin-closes"),
                                       QStringLiteral("Stop when standard input closes (used by the Front End)."));
    args.addOption(config);
    args.addOption(arm);
    args.addOption(port);
    args.addOption(stdinStop);
    args.process(app);

#ifdef Q_OS_UNIX
    quitOnSignals(app);
#endif
#ifdef Q_OS_WIN
    SetConsoleCtrlHandler(onConsoleControl, TRUE);
    if (args.isSet(stdinStop)) quitWhenStdinCloses();
#endif
    if (!args.isSet(config)) {
        qCritical("--config is required");
        return 2;
    }
    QString error;
    auto cfg = kr::rack::loadRackConfig(args.value(config), &error);
    if (!cfg) {
        qCritical("cannot read %s: %s", qPrintable(args.value(config)), qPrintable(error));
        return 2;
    }
    if (args.isSet(arm)) cfg->armed = true;
    if (cfg->clientName == kr::rack::defaultClientName())
        qWarning("clientName is still %s: set your own callsign in %s", qPrintable(cfg->clientName),
                 qPrintable(args.value(config)));

    kr::rack::Rack rack(*cfg);
    rack.setConfigPath(args.value(config));
    QObject::connect(&rack, &kr::rack::Rack::overSaved, [](const kr::rack::OverSummary &s) {
        qInfo("Over saved in %s: %lld heard, %lld not heard", qPrintable(s.folder),
              qlonglong(s.heard.size()), qlonglong(s.notHeard.size()));
    });
    kr::rack::RackServer server(rack);
    if (!server.listen(quint16(args.value(port).toUInt()))) return 1;
    rack.start();
    qInfo("Recordings go to %s%s", qPrintable(rack.recordingsRoot()),
          rack.armed() ? " (Armed)" : "");
    const int code = app.exec();
    qInfo("Engine stopped");
    return code;
}
