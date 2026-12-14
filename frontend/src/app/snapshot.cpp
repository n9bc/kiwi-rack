// SPDX-License-Identifier: GPL-3.0-or-later
// nicerack-snapshot <style> <out.png> [width height]: renders one face to a PNG, for checks.
#include "panel/QuickBridge.h"
#include "panel/Textures.h"
#include "rack/RadioFace.h"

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
    auto *face = new rack::RadioFace(args[1], {}, &app);
    auto *studio = new panel::PanelTexture();
    studio->setImage(panel::textures::studio());

    // A little life on the face: power on, the screen blank but lit.
    face->setLeds(true, true, false, false);
    face->setLit({"power"}, {});
    for (const QString s : {"main", "sub", "meters"}) {
        const QSize sz = face->screenSize(s);
        if (sz.isEmpty()) continue;
        QImage img(sz * 2, QImage::Format_RGBA8888);
        img.fill(QColor(8, 14, 28));
        QPainter p(&img);
        p.setPen(Qt::white);
        p.setFont(QFont("DejaVu Sans", sz.height() / 6));
        p.drawText(img.rect(), Qt::AlignLeft | Qt::AlignTop, "TOP LEFT " + s);
        face->setScreen(s, img);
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
