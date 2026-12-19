// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// nicerack: the Nice Rack window. Six radio faces, each live on its own Kiwi, fed by the engine.
//   nicerack [--engine ws://127.0.0.1:40110]
#include "EngineStarter.h"
#include "panel/QuickBridge.h"
#include "panel/Textures.h"
#include "rack/NiceRack.h"

#include <QCommandLineParser>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QPalette>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QtQuick3D/qquick3d.h>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QSurfaceFormat format = QQuick3D::idealSurfaceFormat(4);
    // NICERACK_NO_VSYNC=1 draws without waiting for the display, for machines with no real display
    // (CI), where waiting for it can hold the window up for minutes.
    if (qEnvironmentVariableIsSet("NICERACK_NO_VSYNC")) format.setSwapInterval(0);
    QSurfaceFormat::setDefaultFormat(format);
    QGuiApplication::setApplicationName("Nice Rack");
    QGuiApplication::setApplicationVersion(NICERACK_VERSION);
    QGuiApplication::setOrganizationName("NiceRack");
    QGuiApplication::setDesktopFileName("nicerack");
    // The installed theme icon on Linux; otherwise the copy built into the program.
    QIcon builtIn;
    for (int size : {16, 32, 48, 64, 128, 256})
        builtIn.addFile(QString(":/icon/nicerack-%1.png").arg(size), QSize(size, size));
    QGuiApplication::setWindowIcon(QIcon::fromTheme("nicerack", builtIn));

    QCommandLineParser args;
    args.setApplicationDescription("Nice Rack: six KiwiSDR radios on one rack, following your radio program.");
    args.addHelpOption();
    args.addVersionOption();
    QCommandLineOption engineUrl("engine", "The engine's WebSocket.", "url", "ws://127.0.0.1:40110");
    args.addOption(engineUrl);
    QCommandLineOption noEngine("no-engine", "Never start the engine; wait for one started some other way.");
    args.addOption(noEngine);
    args.process(app);

    QQuickStyle::setStyle("Fusion");
    QPalette dark;
    dark.setColor(QPalette::Window, QColor(23, 23, 23));
    dark.setColor(QPalette::WindowText, Qt::white);
    dark.setColor(QPalette::Base, QColor(16, 16, 16));
    dark.setColor(QPalette::AlternateBase, QColor(30, 30, 30));
    dark.setColor(QPalette::Text, Qt::white);
    dark.setColor(QPalette::Button, QColor(40, 40, 40));
    dark.setColor(QPalette::ButtonText, Qt::white);
    dark.setColor(QPalette::Highlight, QColor(0, 170, 200));
    dark.setColor(QPalette::HighlightedText, Qt::black);
    dark.setColor(QPalette::PlaceholderText, QColor(140, 140, 140));
    dark.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(110, 110, 110));
    dark.setColor(QPalette::Disabled, QPalette::Text, QColor(110, 110, 110));
    dark.setColor(QPalette::Disabled, QPalette::WindowText, QColor(110, 110, 110));
    QGuiApplication::setPalette(dark);

    // Start the engine now if none answers, so it gets going while the window loads. If the quick
    // look misses, a refused connection later starts it (see EngineStarter).
    EngineStarter starter;
    if (!args.isSet(noEngine)) starter.startIfNeeded(EngineStarter::answers(QUrl(args.value(engineUrl))));

    rack::NiceRack rack(QUrl(args.value(engineUrl)));
    auto *studio = new panel::PanelTexture();
    studio->setImage(panel::textures::studio());

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("nicerack", &rack);
    engine.rootContext()->setContextProperty("studio", studio);
    // The folder with rack.json, for the gear menu.
    engine.rootContext()->setContextProperty("settingsFolder", QUrl::fromLocalFile(QFileInfo(EngineStarter::configPath()).absolutePath()));
    engine.load(QUrl("qrc:/qml/Main.qml"));
    if (engine.rootObjects().isEmpty()) return 1;
    rack.start();
    if (!args.isSet(noEngine))
        QObject::connect(&rack, &rack::NiceRack::engineUnreachable, &starter, [&](const QString &why) {
            qInfo("Nice Rack: no engine answers (%s)", qPrintable(why));
            starter.startIfNeeded(false);
        });
    // NICERACK_DUMP_CONTROLS=1 lists where the controls that work a Kiwi are in the window (for checks).
    if (qEnvironmentVariableIsSet("NICERACK_DUMP_CONTROLS")) {
        QTimer::singleShot(3000, &app, [&rack] {
            for (int i = 0; i < rack::NiceRack::faces.size(); ++i) {
                auto *r = static_cast<rack::KiwiRadio *>(rack.radios()[i]);
                for (const auto &c : r->face()->layout().controls) {
                    if (!r->works(c.id)) continue;
                    const QPointF p = rack.controlPoint(i, c.id);
                    qInfo("control %d %s hit=%s %.0f %.0f", i, qPrintable(c.id), qPrintable(rack.hitAtView(p)), p.x(), p.y());
                }
            }
        });
    }
    // NICERACK_SCREENSHOT=<file.png>[:seconds] saves the window after a while and quits (for checks).
    if (qEnvironmentVariableIsSet("NICERACK_SCREENSHOT")) {
        // The seconds follow the last colon, so a Windows path (C:\shot.png) still works.
        QString file = qEnvironmentVariable("NICERACK_SCREENSHOT");
        int ms = 8000;
        bool timed = false;
        const qsizetype colon = file.lastIndexOf(':');
        const double secs = colon > 0 ? file.mid(colon + 1).toDouble(&timed) : 0.0;
        if (timed) {
            ms = int(secs * 1000);
            file.truncate(colon);
        }
        QTimer::singleShot(ms, &app, [&engine, file] {
            if (auto *w = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0))) w->grabWindow().save(file);
            QCoreApplication::quit();
        });
    }
    return app.exec();
}
