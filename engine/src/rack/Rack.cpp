// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "rack/Rack.h"

#include "dsp/Demodulator.h"
#include "record/OverFiles.h"
#include "record/WavWriter.h"

#include <QDir>
#include <QFile>
#include <QJsonObject>
#include <QLoggingCategory>

#include <algorithm>
#include <cmath>

Q_LOGGING_CATEGORY(lcRack, "kiwirack.rack")

namespace kr::rack {

namespace {
// At most 20 frequency changes a second to the SDR program while a dial spins.
constexpr int kRadioTuneGapMs = 50;
// The highest frequency a face may ask for (the radio refuses what it cannot tune).
constexpr double kMaxRadioHz = 60e6;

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
                      {"adcOverflow", r.adcOverflow},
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
        {"kiwiNoiseBlanker", r.noiseBlanker},
        {"delaySeconds", r.delaySeconds},
        {"delayMeasured", r.delayMeasured},
        {"noiseDb", h.noiseDb},
        {"signalDb", h.signalDb},
        {"snrDb", h.snrDb},
        {"thresholdDb", threshold},
        {"heard", h.heard},
        {"notHeardBecause", h.reason},
        {"onFraction", h.onFraction},
        {"afterUnkeyDb", h.afterDb},
        {"afterUnkeyFrames", h.afterFrames},
        {"flags", flags},
        {"sampleRate", kr::dsp::Demodulator::kOutputRate},
        {"seconds", double(r.audio.size()) / kr::dsp::Demodulator::kOutputRate},
    };
}
}  // namespace

Rack::Rack(RackConfig config, QObject *parent)
    : QObject(parent), config_(std::move(config)), audition_(config_.clientName) {
    radioTuneGap_.setInterval(kRadioTuneGapMs);
    radioTuneGap_.setSingleShot(true);
    connect(&radioTuneGap_, &QTimer::timeout, this, [this] {
        if (radioTunePendingHz_ > 0) sendRadioTune();
    });
    root_ = config_.recordingsRoot.isEmpty() ? kr::record::defaultRoot()
                                             : kr::record::expandHome(config_.recordingsRoot);
    for (const FavoriteConfig &f : config_.frontEnds) {
        auto fe = std::make_unique<FrontEnd>(f, config_.clientName, config_.assumedDelaySeconds);
        FrontEnd *raw = fe.get();
        connect(raw, &FrontEnd::statusChanged, this, [this, raw](FrontEnd::Status s, const QString &d) {
            qCInfo(lcRack) << raw->favorite().name << s << d;
            // An Auto Front End that is turned away (often "full" some seconds
            // after connecting) moves on to the next Audition result.
            if (s == FrontEnd::Status::Unavailable && raw->favorite().autoPick &&
                !raw->favorite().host.isEmpty()) {
                refused_.insert(QStringLiteral("%1:%2").arg(raw->favorite().host.toLower())
                                    .arg(raw->favorite().port),
                                QDateTime::currentDateTimeUtc());
                saveState();
                QTimer::singleShot(0, this, &Rack::assignAutoFrontEnds);
            }
        });
        // Never reconnect to a Station that timed the user out (ADR 0004).
        connect(raw, &FrontEnd::timedOut, this, [this](const QString &host, int port, auto reason) {
            timedOut_.insert(QStringLiteral("%1:%2").arg(host.toLower()).arg(port));
            saveState();
            qCInfo(lcRack) << host << "timed us out:" << kr::kiwi::toString(reason);
        });
        // Audition scores a station the rack already holds from this stream.
        connect(raw, &FrontEnd::iqFrame, this, [this, raw](const kr::kiwi::SndFrame &f, double rate) {
            if (!audition_.running()) return;
            const FavoriteConfig &fav = raw->favorite();
            audition_.feedHeld(QStringLiteral("%1:%2").arg(fav.host.toLower()).arg(fav.port), f, rate);
        });
        frontEnds_.push_back(std::move(fe));
    }
    connect(&vfo_, &MasterVfo::tuningChanged, this, [this](const Tuning &t) {
        if (!t.supported) qCInfo(lcRack) << "mode not supported:" << t.modeName;
        else qCInfo(lcRack) << "Master VFO" << qlonglong(t.centerHz) << "Hz" << t.modeName;
        for (auto &fe : frontEnds_) fe->setTuning(t);
    });
    directory_ = std::make_unique<kr::directory::StationDirectory>(
        config_.directoryUrl.isEmpty() ? QUrl(QString::fromLatin1(kr::directory::StationDirectory::kDefaultUrl))
                                       : QUrl(config_.directoryUrl),
        QDir(root_).filePath(QStringLiteral(".directory-cache.js")));
    connect(directory_.get(), &kr::directory::StationDirectory::updated, this, &Rack::stationsChanged);
    connect(&audition_, &kr::audition::Audition::progress, this, &Rack::stationsChanged);
    connect(&audition_, &kr::audition::Audition::phaseChanged, this, &Rack::stationsChanged);
    connect(&audition_, &kr::audition::Audition::keyWanted, this, &Rack::keyTune);
    connect(&audition_, &kr::audition::Audition::unkeyWanted, this, &Rack::unkeyTune);
    connect(&audition_, &kr::audition::Audition::notice, this, &Rack::notice);
    // Whatever asked for the carrier, one key-down never lasts past the hard ceiling.
    tuneCeiling_.setSingleShot(true);
    connect(&tuneCeiling_, &QTimer::timeout, this, [this] {
        qCWarning(lcRack) << "TUNE reached the" << kr::audition::Audition::kHardCeilingMs << "ms ceiling";
        unkeyTune();
    });
    connect(&audition_, &kr::audition::Audition::finished, this, [this] {
        // Never connect again to a Station that timed the user out (ADR 0004).
        for (const auto &r : audition_.results())
            if (r.timedUserOut) timedOut_.insert(r.station.key());
        lastAuditionByBand_[int(audition_.frequencyHz() / 1e6)] = QDateTime::currentDateTimeUtc();
        saveState();
        assignAutoFrontEnds();
        emit stationsChanged();
    });
    // Automatic Audition on a band change, at most once per 15 minutes per band.
    bandWatch_.setSingleShot(true);
    bandWatch_.setInterval(3000);
    connect(&bandWatch_, &QTimer::timeout, this, [this] {
        const bool anyAuto = std::any_of(frontEnds_.begin(), frontEnds_.end(),
                                         [](const auto &fe) { return fe->favorite().autoPick; });
        if (!anyAuto || audition_.running()) return;
        const int band = int(vfo_.tuning().centerHz / 1e6);
        const QDateTime last = lastAuditionByBand_.value(band);
        if (last.isValid() && last.secsTo(QDateTime::currentDateTimeUtc()) < 15 * 60) {
            assignAutoFrontEnds();
            return;
        }
        runAudition();
    });
    connect(&vfo_, &MasterVfo::tuningChanged, this, [this](const Tuning &t) {
        const int band = int(t.centerHz / 1e6);
        if (t.supported && band != lastBand_) {
            lastBand_ = band;
            bandWatch_.start();
        }
    });
    // The user keyed during a TUNE Audition (armed or not): drop the carrier at once.
    connect(&vfo_, &MasterVfo::overStarted, this, [this] {
        if (!audition_.running() || audition_.mode() != kr::audition::TxMode::Tune) return;
        // Some SDR programs report trx before tune for the carrier Nice Rack keyed itself.
        if (tuneOwned_) return;
        audition_.stopEarly();
        emit notice(QStringLiteral("TUNE Audition stopped because you keyed the radio"));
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

Rack::~Rack() {
    // Never leave the radio keyed behind.
    audition_.disconnect(this);
    tuneCeiling_.stop();
    if (tuneOwned_ && tci_) tci_->send(QStringLiteral("tune:0,false;"));
}

void Rack::keyTune(int ms) {
    if (!tci_ || !radioConnected_ || !config_.tuneConfirmed || vfo_.keyed()) {
        audition_.stopEarly();
        emit notice(QStringLiteral("TUNE Audition stopped: the radio is not ready"));
        return;
    }
    driveBeforeTune_ = vfo_.tuneDrive();
    tci_->send(QStringLiteral("tune_drive:0,%1;").arg(std::clamp(config_.tuneDrivePercent, 1, 25)));
    tci_->send(QStringLiteral("tune:0,true;"));
    tuneOwned_ = true;
    tuneCeiling_.start(std::min(ms + 500, kr::audition::Audition::kHardCeilingMs));
    qCInfo(lcRack) << "TUNE on for Audition," << ms << "ms at" << config_.tuneDrivePercent << "% drive";
}

void Rack::unkeyTune() {
    tuneCeiling_.stop();
    if (!tuneOwned_) return;
    tuneOwned_ = false;
    if (!tci_ || !radioConnected_) {
        unkeyOnReconnect_ = true;     // sent again as soon as the radio is back
        return;
    }
    tci_->send(QStringLiteral("tune:0,false;"));
    if (driveBeforeTune_ >= 0) tci_->send(QStringLiteral("tune_drive:0,%1;").arg(driveBeforeTune_));
    driveBeforeTune_ = -1;
    qCInfo(lcRack) << "TUNE off";
}

void Rack::updateAuditionTx() {
    audition_.setTransmitting(vfo_.transmitting() || vfo_.tuneOn());
}

void Rack::start() {
    kr::record::purgeNotHeard(root_, QDateTime::currentDateTimeUtc());
    purge_.start();
    loadState();
    directory_->start();
    for (auto &fe : frontEnds_) {
        if (fe->favorite().poweredOn) fe->powerOn();
    }
    openTci();
}

void Rack::openTci() {
    tci_ = std::make_unique<kr::tci::TciClient>(config_.tci);
    connect(tci_.get(), &kr::tci::TciClient::command, &vfo_, &MasterVfo::apply);
    connect(tci_.get(), &kr::tci::TciClient::command, this, [this](const kr::tci::Command &c) {
        // Lamps on the faces follow the radio's transmit state.
        if (c.name == u"trx" || c.name == u"tune" || c.name == u"split_enable") emit settingsChanged();
        if (c.name == u"trx" || c.name == u"tune") updateAuditionTx();
    });
    connect(tci_.get(), &kr::tci::TciClient::connectedChanged, this, [this](bool c) {
        // The Rack keeps receiving on the last Master VFO while the radio is gone.
        qCInfo(lcRack) << (c ? "radio connected" : "radio disconnected");
        radioConnected_ = c;
        if (c && unkeyOnReconnect_) {
            unkeyOnReconnect_ = false;
            tci_->send(QStringLiteral("tune:0,false;"));
        }
        // A transmitting Audition stops the moment the radio is gone.
        if (!c && audition_.running() && audition_.mode() != kr::audition::TxMode::Listen) {
            if (tuneOwned_) unkeyOnReconnect_ = true;
            audition_.stopEarly();
            emit notice(QStringLiteral("Audition stopped: lost the connection to the radio"));
        }
        emit radioConnectedChanged(c);
    });
    tci_->open();
}

bool Rack::tuneRadio(double hz, QString *why) {
    const auto fail = [why](const QString &w) {
        if (why) *why = w;
        return false;
    };
    if (!tci_ || !radioConnected_) return fail(QStringLiteral("the radio is not connected"));
    // Never move the radio during an Over: the Recording and the Kiwis stay put (ADR 0003).
    if (vfo_.keyed()) return fail(QStringLiteral("not while transmitting"));
    if (!vfo_.known()) return fail(QStringLiteral("the radio has not sent its frequency yet"));
    if (!(hz > 0 && hz <= kMaxRadioHz)) return fail(QStringLiteral("no such frequency"));
    radioTunePendingHz_ = std::round(hz);
    if (!radioTuneGap_.isActive()) sendRadioTune();
    return true;
}

void Rack::sendRadioTune() {
    // The radio may have keyed or gone away while this waited for its gap.
    if (tci_ && radioConnected_ && !vfo_.keyed())
        tci_->send(QStringLiteral("vfo:0,0,%1;").arg(qlonglong(radioTunePendingHz_)));
    radioTunePendingHz_ = 0.0;
    radioTuneGap_.start();
}

bool Rack::setTciUrl(const QString &url) {
    const QUrl u(url.trimmed());
    if (!u.isValid() || (u.scheme() != u"ws" && u.scheme() != u"wss") || u.host().isEmpty()) return false;
    if (u == config_.tci) return true;
    config_.tci = u;
    saveConfig();
    if (tci_) {
        tci_.reset();
        if (radioConnected_) {
            radioConnected_ = false;
            emit radioConnectedChanged(false);
        }
        openTci();
    }
    emit settingsChanged();
    return true;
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
    // An Audition never runs during an Over (ADR 0012).
    // Whatever it has scored is kept and used after the Over; it starts again
    // only if too little was scored to fill the Front Ends.
    // A Manual TX Audition is the exception: this Over is what it measures (ADR 0014).
    using kr::audition::TxMode;
    // (A TUNE Audition has already stopped: see the constructor.)
    if (audition_.running() && audition_.mode() != TxMode::Listen) {
        // Manual: this Over is what it measures; it is recorded as usual.
    } else if (audition_.running() && audition_.stopEarly() < int(frontEnds_.size())) {
        auditionAfterOver_ = true;
    }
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
    // Wait at least the tail, and long enough for every Kiwi's after-unkey
    // check in the Hearing test (its delay plus the check window). The
    // Recordings themselves still end at unkey + tail.
    double wait = config_.tailSeconds;
    for (auto &fe : frontEnds_)
        if (fe->recording())
            wait = std::max(wait, (fe->delayMeasured() ? fe->delaySeconds()
                                                       : kr::hearing::HearingMeter::kUnknownMaxDelay) +
                                      kr::hearing::HearingMeter::kAfterEnd + 0.15);
    tail_.start(int(wait * 1000));
}

void Rack::finishOver() {
    tailPending_ = false;
    // Station changes and Auditions wait until the Over has ended.
    QTimer::singleShot(0, this, [this] {
        if (overActive_ || tailPending_) return;
        if (assignPending_) assignAutoFrontEnds();
        if (auditionAfterOver_) {
            auditionAfterOver_ = false;
            lastAuditionStart_ = {};     // resuming an interrupted one is not a new run
            runAudition();
        }
    });
    std::vector<OverRecording> recs;
    for (auto &fe : frontEnds_) {
        if (auto r = fe->finishOver(config_.hearingThresholdDb, config_.tailSeconds)) recs.push_back(std::move(*r));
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
                       << "SNR" << r.hearing.snrDb << "dB" << r.hearing.reason;
    }
    lastOver_ = summary;
    emit overSaved(summary);
}

}  // namespace kr::rack
