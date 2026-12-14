#include "rack/Rack.h"

#include "dsp/Demodulator.h"
#include "record/OverFiles.h"
#include "record/WavWriter.h"

#include <QDir>
#include <QFile>
#include <QJsonObject>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(lcRack, "kiwirack.rack")

namespace kr::rack {

namespace {
QString modeLabel(DemodMode m) {
    switch (m) {
    case DemodMode::LSB: return QStringLiteral("LSB");
    case DemodMode::USB: return QStringLiteral("USB");
    case DemodMode::CWL: return QStringLiteral("CWL");
    case DemodMode::CWU: return QStringLiteral("CWU");
    case DemodMode::AM: return QStringLiteral("AM");
    }
    return {};
}

QJsonObject infoJson(const OverRecording &r, const QString &file, const QDateTime &keyUp,
                     double threshold) {
    const auto &h = r.hearing;
    QJsonObject flags{{"noiseUnreliable", h.noiseUnreliable},
                      {"clipping", h.clipped},
                      {"dropped", r.dropped}};
    return QJsonObject{
        {"remoteReceiver", r.frontEndName},
        {"kiwi", QStringLiteral("%1:%2").arg(r.host).arg(r.port)},
        {"role", "Favorite"},       // Stand-ins come in a later milestone
        {"file", file},
        {"keyUpUtc", keyUp.toUTC().toString(Qt::ISODateWithMs)},
        {"masterVfoHz", r.tuning.centerHz},
        {"mode", modeLabel(r.tuning.mode)},
        {"filterLowHz", r.tuning.filterLowHz},
        {"filterHighHz", r.tuning.filterHighHz},
        {"kiwiFrequencyHz", r.kiwiFrequencyHz},
        {"localOffsetHz", r.offsetHz},
        {"manualGain", r.manualGain},
        {"agc", "medium"},
        {"delaySeconds", r.delaySeconds},
        {"delayMeasured", r.delayMeasured},
        {"noiseDb", h.noiseDb},
        {"signalDb", h.signalDb},
        {"snrDb", h.snrDb},
        {"thresholdDb", threshold},
        {"heard", h.heard},
        {"flags", flags},
        {"sampleRate", kr::dsp::Demodulator::kOutputRate},
        {"seconds", double(r.audio.size()) / kr::dsp::Demodulator::kOutputRate},
    };
}
}  // namespace

Rack::Rack(RackConfig config, QObject *parent) : QObject(parent), config_(std::move(config)) {
    root_ = config_.recordingsRoot.isEmpty() ? kr::record::defaultRoot()
                                             : kr::record::expandHome(config_.recordingsRoot);
    for (const FavoriteConfig &f : config_.frontEnds) {
        auto fe = std::make_unique<FrontEnd>(f, config_.clientName, config_.assumedDelaySeconds);
        FrontEnd *raw = fe.get();
        connect(raw, &FrontEnd::statusChanged, this, [raw](FrontEnd::Status s, const QString &d) {
            qCInfo(lcRack) << raw->favorite().name << s << d;
        });
        // Never reconnect to a Station that timed the user out (ADR 0004).
        connect(raw, &FrontEnd::timedOut, this, [this](const QString &host, int port, auto reason) {
            timedOut_.insert(QStringLiteral("%1:%2").arg(host.toLower()).arg(port));
            qCInfo(lcRack) << host << "timed us out:" << kr::kiwi::toString(reason);
        });
        frontEnds_.push_back(std::move(fe));
    }
    connect(&vfo_, &MasterVfo::tuningChanged, this, [this](const Tuning &t) {
        if (!t.supported) qCInfo(lcRack) << "mode not supported:" << t.modeName;
        else qCInfo(lcRack) << "Master VFO" << qlonglong(t.centerHz) << "Hz" << t.modeName;
        for (auto &fe : frontEnds_) fe->setTuning(t);
    });
    connect(&vfo_, &MasterVfo::overStarted, this, &Rack::onOverStarted);
    connect(&vfo_, &MasterVfo::overEnded, this, &Rack::onOverEnded);

    tail_.setSingleShot(true);
    connect(&tail_, &QTimer::timeout, this, &Rack::finishOver);
    // "Not heard" Recordings are deleted after 24 hours (ADR 0005).
    purge_.setInterval(15 * 60 * 1000);
    connect(&purge_, &QTimer::timeout, this, [this] {
        kr::record::purgeNotHeard(root_, QDateTime::currentDateTimeUtc());
    });
    armed_ = config_.armed;
}

Rack::~Rack() = default;

void Rack::start() {
    kr::record::purgeNotHeard(root_, QDateTime::currentDateTimeUtc());
    purge_.start();
    for (auto &fe : frontEnds_) {
        if (fe->favorite().poweredOn) fe->powerOn();
    }
    tci_ = std::make_unique<kr::tci::TciClient>(config_.tci);
    connect(tci_.get(), &kr::tci::TciClient::command, &vfo_, &MasterVfo::apply);
    connect(tci_.get(), &kr::tci::TciClient::connectedChanged, this, [this](bool c) {
        // The Rack keeps receiving on the last Master VFO while the radio is gone.
        qCInfo(lcRack) << (c ? "radio connected" : "radio disconnected");
        radioConnected_ = c;
        emit radioConnectedChanged(c);
    });
    tci_->open();
}

void Rack::setMuteOnTx(bool on) {
    if (muteOnTx_ == on) return;
    muteOnTx_ = on;
    emit settingsChanged();
}

void Rack::setSolo(int index) {
    if (index < -1 || index >= int(frontEnds_.size())) return;
    if (solo_ == index) return;
    solo_ = index;
    emit settingsChanged();
}

void Rack::setArmed(bool armed) {
    if (armed_ == armed) return;
    armed_ = armed;
    emit armedChanged(armed);
}

void Rack::onOverStarted() {
    if (!armed_ || overActive_) return;
    if (tailPending_) {
        // Keyed again inside the last Over's tail: save that one first.
        tail_.stop();
        finishOver();
    }
    overActive_ = true;
    keyUpUtc_ = QDateTime::currentDateTimeUtc();
    overFrequencyHz_ = vfo_.tuning().centerHz;
    const double now = steadySeconds();
    for (auto &fe : frontEnds_) fe->startOver(now);
    emit overStarted();
}

void Rack::onOverEnded() {
    if (!overActive_) return;
    overActive_ = false;
    tailPending_ = true;
    const double now = steadySeconds();
    for (auto &fe : frontEnds_) fe->endOver(now);
    tail_.start(int(config_.tailSeconds * 1000));
}

void Rack::finishOver() {
    tailPending_ = false;
    std::vector<OverRecording> recs;
    for (auto &fe : frontEnds_) {
        if (auto r = fe->finishOver(config_.hearingThresholdDb)) recs.push_back(std::move(*r));
    }
    if (recs.empty()) return;

    OverSummary summary;
    const QDir overDir(QDir(root_).filePath(kr::record::overFolderName(keyUpUtc_, overFrequencyHz_)));
    if (!QDir().mkpath(overDir.path())) {
        qCWarning(lcRack) << "cannot create" << overDir.path();
        return;
    }
    summary.folder = overDir.path();
    for (const OverRecording &r : recs) {
        QDir dir = overDir;
        if (!r.hearing.heard) {
            dir.mkpath(QLatin1String(kr::record::kNotHeardFolder));
            dir.cd(QLatin1String(kr::record::kNotHeardFolder));
        }
        const QString base = kr::record::uniqueBaseName(dir, r.frontEndName);
        const QString wav = dir.filePath(base + QStringLiteral(".wav"));
        QString err;
        if (!kr::record::writeWavFloat(wav, r.audio, kr::dsp::Demodulator::kOutputRate, &err)) {
            qCWarning(lcRack) << "cannot write" << wav << err;
            continue;
        }
        kr::record::writeJson(dir.filePath(base + QStringLiteral(".json")),
                              infoJson(r, base + QStringLiteral(".wav"), keyUpUtc_,
                                       config_.hearingThresholdDb));
        (r.hearing.heard ? summary.heard : summary.notHeard).append(wav);
        qCInfo(lcRack) << r.frontEndName << (r.hearing.heard ? "heard" : "not heard")
                       << "SNR" << r.hearing.snrDb << "dB";
    }
    lastOver_ = summary;
    emit overSaved(summary);
}

}  // namespace kr::rack
