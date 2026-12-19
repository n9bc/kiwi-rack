// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// nicerack-snapshot <style> <out.png> [width height]: renders one face to a PNG, for checks.
// SNAP_LIT, SNAP_PRESS (control ids, comma-separated) and SNAP_KNOBS (id=0..1,...) light, press
// and turn controls in the picture.
#include "panel/QuickBridge.h"
#include "panel/Textures.h"
#include "rack/RadioFace.h"
#include "screens/ScreenPainter.h"

#include <QRandomGenerator>

#include <QGuiApplication>
#include <QPainter>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QTimer>
#include <QtQuick3D/qquick3d.h>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QSurfaceFormat::setDefaultFormat(QQuick3D::idealSurfaceFormat(4));
    const QStringList args = app.arguments();
    if (args.size() < 3) {
        qWarning("usage: nicerack-snapshot <style> <out.png> [width height]");
        return 2;
    }
    const int w = args.size() > 4 ? args[3].toInt() : 1600, h = args.size() > 4 ? args[4].toInt() : 600;
    auto *face = new rack::RadioFace(args[1], QStringLiteral(":/logos/hermanati-seal.png"), &app);
    auto *studio = new panel::PanelTexture();
    studio->setImage(panel::textures::studio());

    // A little life on the face: power on, the screen blank but lit.
    face->setLeds(true, true, false, false);
    {
        QSet<QString> lit{"power"};
        for (const QString &id : qEnvironmentVariable("SNAP_LIT").split(',', Qt::SkipEmptyParts)) lit.insert(id);
        face->setLit(lit, {});
        for (const QString &id : qEnvironmentVariable("SNAP_PRESS").split(',', Qt::SkipEmptyParts)) face->setPressed(id, true);
        for (const QString &kv : qEnvironmentVariable("SNAP_KNOBS").split(',', Qt::SkipEmptyParts))
            face->setKnob(kv.section('=', 0, 0), kv.section('=', 1).toDouble());
    }
    // Live-looking screens: a made-up band with a few signals, as a Kiwi would send it.
    screens::SpectrumFeed feed;
    auto painter = screens::ScreenPainter::make(args[1], feed, 2);
    screens::ScreenInput in;
    in.snapshot.phase = screens::Phase::Streaming;
    in.snapshot.main.signalDbm = -79;
    const auto &L = face->layout();
    if (const auto *m = L.screen(panel::ScreenID::Main)) in.mainView = m->views.front();
    if (const auto *s = L.screen(panel::ScreenID::Sub)) in.subView = s->views.front();
    for (const auto *c : L.softTabs(panel::ScreenID::Main, panel::TabEdge::Left)) in.leftTabs.push_back({c->printedLabel, {}, false});
    for (const auto *c : L.softTabs(panel::ScreenID::Main, panel::TabEdge::Bottom)) in.bottomTabs.push_back({c->printedLabel, {}, false});
    for (const auto *c : L.softTabs(panel::ScreenID::Main, panel::TabEdge::Right)) in.rightTabs.push_back({c->printedLabel, {}, false});
    for (const auto *c : L.softTabs(panel::ScreenID::Sub, panel::TabEdge::Bottom)) in.subTabs.push_back({c->printedLabel, {}, false});
    QRandomGenerator rng(7);
    QImage frames[3];
    for (int f = 0; f < 120; ++f) {
        QVector<float> raw(1024);
        for (int i = 0; i < raw.size(); ++i) {
            float v = -122 + float(rng.generateDouble() * 8);
            for (auto [at, lvl, w] : {std::tuple{300, -70.0, 3}, {512, -85.0, 6}, {700, -95.0, 2}, {820, -60.0, 10}})
                v = std::max(v, float(lvl - 3.0 * std::abs(i - at) / w * 10 + rng.generateDouble() * 4));
            raw[i] = v;
        }
        feed.take(raw);
        int k = 0;
        for (auto id : {panel::ScreenID::Main, panel::ScreenID::Sub, panel::ScreenID::Meters})
            frames[k++] = L.screen(id) ? painter->paint(id, in) : QImage();
    }
    if (!frames[0].isNull()) face->setScreen("main", frames[0]);
    if (!frames[1].isNull()) face->setScreen("sub", frames[1]);
    if (!frames[2].isNull()) face->setScreen("meters", frames[2]);
    if (qEnvironmentVariableIsSet("SNAPSHOT_SCREENS")) {
        const QString dir = qEnvironmentVariable("SNAPSHOT_SCREENS");
        for (int k = 0; k < 3; ++k) if (!frames[k].isNull()) frames[k].save(QString("%1/%2-%3.png").arg(dir, args[1]).arg(k));
    }

    QQuickView view;
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setInitialProperties({{"face", QVariant::fromValue<QObject *>(face)},
                               {"studio", QVariant::fromValue<QObject *>(studio)}});
    view.engine()->addImportPath("qrc:/qt/qml");
    view.setSource(QUrl("qrc:/qml/FaceSnapshot.qml"));
    if (view.status() != QQuickView::Ready) return 1;
    view.resize(w, h);
    view.show();
    const QString out = args[2];
    QTimer::singleShot(2500, &app, [&] {
        const QImage img = view.grabWindow();
        img.save(out);
        app.quit();
    });
    return app.exec();
}
