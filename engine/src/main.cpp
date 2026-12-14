// Nice Rack engine, run without a Front End: follows the SDR program over TCI
// and records each Over while Armed.
//
//   kiwi-rack-engine --config rack.json [--arm]
#include "rack/Rack.h"
#include "rack/RackConfig.h"
#include "rack/RackServer.h"

#include <QCommandLineParser>
#include <QCoreApplication>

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
    args.addOption(config);
    args.addOption(arm);
    args.addOption(port);
    args.process(app);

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
    return app.exec();
}
