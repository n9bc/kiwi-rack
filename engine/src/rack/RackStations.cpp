// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: the station picker and Audition mode on the Rack (ADR 0009, 0012).
#include "rack/Rack.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>

#include <algorithm>

namespace kr::rack {

namespace {
Q_LOGGING_CATEGORY(lcStations, "rack.stations")

QString keyOf(const QString &host, int port) {
    return QStringLiteral("%1:%2").arg(host.toLower()).arg(port);
}
}  // namespace

bool Rack::refusedRecently(const QString &key) const {
    const QDateTime t = refused_.value(key);
    return t.isValid() && t.secsTo(QDateTime::currentDateTimeUtc()) < 6 * 3600;
}

QSet<QString> Rack::heldKeys(int except) const {
    QSet<QString> held;
    for (int i = 0; i < int(frontEnds_.size()); ++i) {
        if (i == except) continue;
        const FavoriteConfig &f = frontEnds_[size_t(i)]->favorite();
        if (!f.host.isEmpty()) held.insert(keyOf(f.host, f.port));
    }
    return held;
}

QList<kr::directory::Station> Rack::auditionCandidates() const {
    const double hz = vfo_.tuning().centerHz;
    // Pinned Favorites are never replaced, so they are not candidates.
    QSet<QString> pinned;
    for (const auto &fe : frontEnds_) {
        const FavoriteConfig &f = fe->favorite();
        if (!f.autoPick && !f.host.isEmpty()) pinned.insert(keyOf(f.host, f.port));
    }
    // Area Audition measures from its own grid square, or from home.
    double centreLat = config_.homeLatitude, centreLon = config_.homeLongitude;
    bool hasCentre = config_.hasHome;
    if (!config_.auditionGrid.isEmpty())
        hasCentre = kr::directory::gridToLatLon(config_.auditionGrid, &centreLat, &centreLon);
    QList<kr::directory::Station> out;
    for (const auto &s : directory_->stations()) {
        if (s.offline || !s.covers(hz) || s.usersMax <= 0) continue;
        if (s.apiChannels == 0) continue;     // refuses non-browser clients
        if (s.viaProxy() && !config_.auditionUsesProxy) continue;
        if (!kr::directory::inRegion(s, kr::directory::regionFromName(config_.auditionRegion))) continue;
        if (pinned.contains(s.key()) || timedOut_.contains(s.key()) || refusedRecently(s.key())) continue;
        // Auto Front Ends' own stations compete without needing a free seat.
        bool mine = false;
        for (const auto &fe : frontEnds_)
            if (fe->favorite().autoPick && keyOf(fe->favorite().host, fe->favorite().port) == s.key()) mine = true;
        // Never take a station's last free channel.
        if (!mine && s.freeChannels() < 2) continue;
        if (config_.auditionRadiusMiles > 0 && hasCentre && s.hasGps &&
            kr::directory::milesBetween(centreLat, centreLon, s.latitude, s.longitude) >
                config_.auditionRadiusMiles)
            continue;
        out.append(s);
    }
    std::stable_sort(out.begin(), out.end(), [](const auto &a, const auto &b) { return a.snrDb > b.snrDb; });
    if (out.size() > kr::audition::Audition::kMaxCandidates)
        out = out.mid(0, kr::audition::Audition::kMaxCandidates);
    return out;
}

bool Rack::runAudition(QString *why, bool pressed) {
    using kr::audition::TxMode;
    auto fail = [why](const QString &w) { if (why) *why = w; return false; };
    if (!callsignSet()) return fail(QStringLiteral("set your callsign in Settings first"));
    if (!vfo_.known() || !vfo_.tuning().supported) return fail(QStringLiteral("no supported frequency from the radio"));
    const TxMode mode = pressed ? kr::audition::txModeFromName(config_.auditionTx) : TxMode::Listen;
    if (mode != TxMode::Listen) {
        if (overActive_ || tailPending_ || vfo_.transmitting() || vfo_.tuneOn())
            return fail(QStringLiteral("unkey first: a transmitting Audition starts from receive"));
        if (!radioConnected_) return fail(QStringLiteral("the radio is not connected"));
        if (mode == TxMode::Tune && !config_.tuneConfirmed)
            return fail(QStringLiteral("confirm TUNE Audition in Settings first"));
        if (const int rest = audition_.restRemainingMs(); rest > 0)
            return fail(QStringLiteral("the radio is resting for %1 more seconds").arg((rest + 999) / 1000));
    }
    if (overActive_ || tailPending_) {
        auditionAfterOver_ = true;
        return fail(QStringLiteral("waits until the Over ends"));
    }
    if (audition_.running()) return fail(QStringLiteral("an Audition is already running"));
    const auto candidates = auditionCandidates();
    if (candidates.isEmpty()) return fail(QStringLiteral("no stations in the directory for this region yet"));
    lastAuditionStart_ = QDateTime::currentDateTimeUtc();
    // Stations an Auto Front End is already receiving are scored from its own
    // stream, so a Kiwi with no seat left is not marked full and dropped.
    QSet<QString> held;
    for (const auto &fe : frontEnds_) {
        const FavoriteConfig &f = fe->favorite();
        if (f.autoPick && !f.host.isEmpty() && fe->status() == FrontEnd::Status::Receiving)
            held.insert(keyOf(f.host, f.port));
    }
    audition_.start(candidates, vfo_.tuning(), held, mode, config_.auditionBurstSeconds * 1000);
    emit stationsChanged();
    return true;
}

void Rack::stopAudition() {
    auditionAfterOver_ = false;
    if (!audition_.running()) return;
    audition_.cancel();
    emit stationsChanged();
}

bool Rack::restartAudition(QString *why, bool pressed) {
    stopAudition();
    return runAudition(why, pressed);
}

bool Rack::setAuditionTx(const QString &mode, bool confirmTune, QString *why) {
    auto fail = [why](const QString &w) { if (why) *why = w; return false; };
    if (mode != u"listen" && mode != u"manual" && mode != u"tune")
        return fail(QStringLiteral("%1 is not an Audition mode").arg(mode));
    if (mode == u"tune" && !radioCanTune())
        return fail(QStringLiteral("TUNE Audition needs a TCI or FlexRadio link: Hamlib cannot key a tune carrier"));
    if (mode == u"tune" && !config_.tuneConfirmed) {
        if (!confirmTune) return fail(QStringLiteral("TUNE Audition keys your radio: confirm it first"));
        config_.tuneConfirmed = true;
    }
    // Changing the mode stops a transmitting Audition at once.
    if (audition_.running() && audition_.mode() != kr::audition::TxMode::Listen) stopAudition();
    config_.auditionTx = mode;
    saveConfig();
    emit settingsChanged();
    return true;
}

void Rack::setAuditionBurstSeconds(int seconds) {
    config_.auditionBurstSeconds = std::clamp(seconds, kr::audition::Audition::kMinBurstMs / 1000,
                                              kr::audition::Audition::kHardCeilingMs / 1000);
    saveConfig();
    emit settingsChanged();
}

void Rack::setTuneDrivePercent(int percent) {
    config_.tuneDrivePercent = std::clamp(percent, 1, 25);
    saveConfig();
    emit settingsChanged();
}

void Rack::assignAutoFrontEnds() {
    if (overActive_ || tailPending_) {
        assignPending_ = true;
        return;
    }
    assignPending_ = false;
    const auto &results = audition_.results();
    if (results.isEmpty()) return;
    QHash<QString, double> score;
    for (const auto &r : results)
        if (r.measured) score.insert(r.station.key(), r.scoreDb);
    // One receiver site (host) per Front End: two channels on one owner's
    // Kiwis would hear the same thing.
    QSet<QString> taken;
    // One ear per area: where the receivers already taken are.
    QHash<QString, std::pair<double, double>> where;
    for (const auto &s : directory_->stations())
        if (s.hasGps) where.insert(s.host.toLower(), {s.latitude, s.longitude});
    for (const auto &r : results)
        if (r.station.hasGps) where.insert(r.station.host.toLower(), {r.station.latitude, r.station.longitude});
    const double spread = config_.auditionSpreadMiles;
    auto tooClose = [&](const QString &host) {
        if (spread <= 0 || !where.contains(host.toLower())) return false;
        const auto [lat, lon] = where.value(host.toLower());
        for (const QString &t : taken) {
            if (t == host.toLower() || !where.contains(t)) continue;
            const auto [tl, tn] = where.value(t);
            if (kr::directory::milesBetween(lat, lon, tl, tn) < spread) return true;
        }
        return false;
    };
    for (const auto &fe : frontEnds_)
        if (!fe->favorite().autoPick && !fe->favorite().host.isEmpty())
            taken.insert(fe->favorite().host.toLower());
    constexpr double kHysteresisDb = 3.0;
    bool changed = false;
    for (int i = 0; i < int(frontEnds_.size()); ++i) {
        FrontEnd &fe = *frontEnds_[size_t(i)];
        if (!fe.favorite().autoPick) continue;
        const QString current = keyOf(fe.favorite().host, fe.favorite().port);
        const kr::audition::Result *best = nullptr;
        for (const auto &r : results) {
            if (!r.measured || taken.contains(r.station.host.toLower()) || refusedRecently(r.station.key()) ||
                tooClose(r.station.host))
                continue;
            best = &r;
            break;
        }
        const bool keep = !fe.favorite().host.isEmpty() && score.contains(current) &&
                          !taken.contains(fe.favorite().host.toLower()) && !refusedRecently(current) &&
                          !tooClose(fe.favorite().host) &&
                          (!best || best->scoreDb < score.value(current) + kHysteresisDb ||
                           best->station.key() == current);
        if (keep) {
            taken.insert(fe.favorite().host.toLower());
            continue;
        }
        if (!best) continue;
        FavoriteConfig f = fe.favorite();
        f.host = best->station.host;
        f.port = best->station.port;
        f.name = best->station.name;
        f.poweredOn = true;
        qCInfo(lcStations) << "Auto Front End" << i << "->" << f.name << best->scoreDb << "dB";
        taken.insert(best->station.host.toLower());
        fe.setStation(f);
        if (!fe.poweredOn()) fe.powerOn();
        config_.frontEnds[i] = f;
        changed = true;
    }
    if (changed) {
        saveConfig();
        emit stationsChanged();
    }
}

bool Rack::pin(int index, const QString &host, int port, const QString &name, QString *error) {
    if (index < 0 || index >= int(frontEnds_.size()) || host.isEmpty()) {
        if (error) *error = QStringLiteral("no such Front End or station");
        return false;
    }
    // Only stations from the directory or already in the settings, so the
    // engine can never be pointed at an arbitrary host.
    bool known = false;
    for (const auto &s : directory_->stations()) if (s.key() == keyOf(host, port)) known = true;
    for (const auto &f : config_.frontEnds) if (keyOf(f.host, f.port) == keyOf(host, port)) known = true;
    if (!known) {
        if (error) *error = QStringLiteral("that receiver is not in the directory");
        return false;
    }
    if (timedOut_.contains(keyOf(host, port))) {
        if (error) *error = QStringLiteral("that receiver timed you out, so Nice Rack will not reconnect to it");
        return false;
    }
    if (heldKeys(index).contains(keyOf(host, port))) {
        if (error) *error = QStringLiteral("another Front End already has that receiver");
        return false;
    }
    if (overActive_ || tailPending_) {
        if (error) *error = QStringLiteral("wait until the Over ends");
        return false;
    }
    FavoriteConfig f = frontEnds_[size_t(index)]->favorite();
    if (keyOf(f.host, f.port) == keyOf(host, port) && frontEnds_[size_t(index)]->poweredOn()) {
        // Already on that station: only Auto goes off, with no reconnect.
        if (!f.autoPick) return true;
        f.autoPick = false;
        frontEnds_[size_t(index)]->setAutoPick(false);
        config_.frontEnds[index] = f;
        saveConfig();
        emit stationsChanged();
        return true;
    }
    f.host = host;
    f.port = port;
    f.name = name.isEmpty() ? host : name;
    f.autoPick = false;
    f.poweredOn = true;
    frontEnds_[size_t(index)]->setStation(f);
    if (!frontEnds_[size_t(index)]->poweredOn()) frontEnds_[size_t(index)]->powerOn();
    config_.frontEnds[index] = f;
    saveConfig();
    emit stationsChanged();
    return true;
}

void Rack::setAuditionRegion(const QString &region) {
    const QString name = kr::directory::regionName(kr::directory::regionFromName(region));
    if (name == config_.auditionRegion) return;
    config_.auditionRegion = name;
    saveConfig();
    emit stationsChanged();
}

void Rack::setClientName(const QString &name) {
    const QString n = normalizeClientName(name);
    if (n == config_.clientName) return;
    config_.clientName = n;
    for (auto &fe : frontEnds_) fe->setClientName(n);
    audition_.setClientName(n);
    saveConfig();
}

bool Rack::setHomeGrid(const QString &grid) {
    const QString g = grid.trimmed();
    if (g.isEmpty()) {
        config_.homeGrid.clear();
        config_.hasHome = false;
    } else {
        double lat = 0.0, lon = 0.0;
        if (!kr::directory::gridToLatLon(g, &lat, &lon)) return false;
        config_.homeGrid = g.left(2).toUpper() + g.mid(2, 2) + g.mid(4).toLower();
        config_.hasHome = true;
        config_.homeLatitude = lat;
        config_.homeLongitude = lon;
    }
    saveConfig();
    emit settingsChanged();
    emit stationsChanged();
    return true;
}

void Rack::setHearingThreshold(double db) {
    config_.hearingThresholdDb = std::clamp(db, 3.0, 40.0);
    saveConfig();
    emit settingsChanged();
}

bool Rack::setAuditionArea(const QString &grid, double radiusMiles, double spreadMiles) {
    const QString g = grid.trimmed();
    double lat = 0.0, lon = 0.0;
    if (!g.isEmpty() && !kr::directory::gridToLatLon(g, &lat, &lon)) return false;
    config_.auditionGrid = g.isEmpty() ? QString() : g.left(2).toUpper() + g.mid(2, 2) + g.mid(4).toLower();
    config_.auditionRadiusMiles = std::clamp(radiusMiles, 0.0, 12500.0);
    config_.auditionSpreadMiles = std::clamp(spreadMiles, 0.0, 5000.0);
    saveConfig();
    emit settingsChanged();
    emit stationsChanged();
    return true;
}

void Rack::setListen(int index, const ListenConfig &listen) {
    if (index < 0 || index >= int(frontEnds_.size())) return;
    frontEnds_[size_t(index)]->setListen(listen);
    config_.frontEnds[index].listen = listen;
    saveConfig();
    emit settingsChanged();
}

void Rack::setAuto(int index) {
    if (index < 0 || index >= int(frontEnds_.size())) return;
    FavoriteConfig f = frontEnds_[size_t(index)]->favorite();
    f.autoPick = true;
    // Keep the current receiver until the Audition finds a better one.
    frontEnds_[size_t(index)]->setStation(f);
    if (!f.host.isEmpty() && !frontEnds_[size_t(index)]->poweredOn()) frontEnds_[size_t(index)]->powerOn();
    config_.frontEnds[index] = f;
    saveConfig();
    const int band = int(vfo_.tuning().centerHz / 1e6);
    const QDateTime last = lastAuditionByBand_.value(band);
    if (last.isValid() && last.secsTo(QDateTime::currentDateTimeUtc()) < 15 * 60) assignAutoFrontEnds();
    else if (!audition_.running()) runAudition();
    emit stationsChanged();
}

QJsonArray Rack::stationList(int index) const {
    const double hz = vfo_.tuning().centerHz;
    QHash<QString, const kr::audition::Result *> aud;
    if (int(audition_.frequencyHz() / 1e6) == int(hz / 1e6))
        for (const auto &r : audition_.results()) aud.insert(r.station.key(), &r);
    QHash<QString, int> holder;
    for (int i = 0; i < int(frontEnds_.size()); ++i) {
        const FavoriteConfig &f = frontEnds_[size_t(i)]->favorite();
        if (!f.host.isEmpty()) holder.insert(keyOf(f.host, f.port), i);
    }
    struct Row { const kr::directory::Station *s; double miles; double aud; bool hasAud; };
    std::vector<Row> rows;
    for (const auto &s : directory_->stations()) {
        if (s.offline || !s.covers(hz)) continue;
        Row r{&s, -1.0, 0.0, false};
        if (config_.hasHome && s.hasGps)
            r.miles = kr::directory::milesBetween(config_.homeLatitude, config_.homeLongitude, s.latitude, s.longitude);
        if (const auto *a = aud.value(s.key()); a && a->measured) { r.aud = a->scoreDb; r.hasAud = true; }
        rows.push_back(r);
    }
    // Auditioned stations first, by measured signal; then nearest (or best directory SNR).
    std::stable_sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) {
        if (a.hasAud != b.hasAud) return a.hasAud;
        if (a.hasAud) return a.aud > b.aud;
        if ((a.miles >= 0) != (b.miles >= 0)) return a.miles >= 0;
        if (a.miles >= 0 && std::abs(a.miles - b.miles) > 1.0) return a.miles < b.miles;
        return a.s->snrDb > b.s->snrDb;
    });
    QJsonArray out;
    for (const Row &r : rows) {
        if (out.size() >= 60) break;
        QJsonObject o;
        o[u"name"] = r.s->name;
        o[u"host"] = r.s->host;
        o[u"port"] = r.s->port;
        o[u"location"] = r.s->location;
        o[u"antenna"] = r.s->antenna;
        o[u"viaProxy"] = r.s->viaProxy();
        o[u"snrDb"] = r.s->snrDb;
        o[u"users"] = r.s->users;
        o[u"usersMax"] = r.s->usersMax;
        if (r.miles >= 0) o[u"miles"] = qRound(r.miles);
        if (r.hasAud) o[u"auditionDb"] = std::round(r.aud * 10.0) / 10.0;
        const int h = holder.value(r.s->key(), -1);
        if (h >= 0) o[u"heldBy"] = h;
        o[u"available"] = h == index || (r.s->freeChannels() >= 1 && h < 0 && r.s->apiChannels != 0);
        out.append(o);
    }
    Q_UNUSED(lcStations);
    return out;
}

QString Rack::statePath() const { return QDir(root_).filePath(QStringLiteral(".rack-state.json")); }

void Rack::saveState() const {
    QJsonObject o;
    o[u"timedOut"] = QJsonArray::fromStringList(QStringList(timedOut_.begin(), timedOut_.end()));
    QJsonObject refused;
    for (auto it = refused_.begin(); it != refused_.end(); ++it)
        refused[it.key()] = it.value().toString(Qt::ISODate);
    o[u"refused"] = refused;
    const int band = int(audition_.frequencyHz() / 1e6);
    if (!audition_.results().isEmpty() && lastAuditionByBand_.contains(band)) {
        QJsonObject a;
        a[u"frequencyHz"] = audition_.frequencyHz();
        a[u"when"] = lastAuditionByBand_.value(band).toString(Qt::ISODate);
        QJsonArray list;
        for (const auto &r : audition_.results()) {
            QJsonObject j;
            j[u"name"] = r.station.name;
            j[u"host"] = r.station.host;
            j[u"port"] = r.station.port;
            j[u"snrDb"] = r.station.snrDb;
            j[u"measured"] = r.measured;
            j[u"scoreDb"] = r.scoreDb;
            j[u"reason"] = r.reason;
            list.append(j);
        }
        a[u"results"] = list;
        o[u"audition"] = a;
    }
    QDir().mkpath(root_);
    QFile f(statePath());
    if (f.open(QIODevice::WriteOnly)) f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
}

void Rack::loadState() {
    QFile f(statePath());
    if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    for (const QJsonValue &v : o.value(u"timedOut").toArray()) timedOut_.insert(v.toString());
    const QJsonObject refused = o.value(u"refused").toObject();
    for (auto it = refused.begin(); it != refused.end(); ++it)
        refused_.insert(it.key(), QDateTime::fromString(it.value().toString(), Qt::ISODate));
    const QJsonObject a = o.value(u"audition").toObject();
    const QDateTime when = QDateTime::fromString(a.value(u"when").toString(), Qt::ISODate);
    if (when.isValid() && when.secsTo(QDateTime::currentDateTimeUtc()) < 15 * 60) {
        QList<kr::audition::Result> results;
        for (const QJsonValue &v : a.value(u"results").toArray()) {
            const QJsonObject j = v.toObject();
            kr::audition::Result r;
            r.station.name = j.value(u"name").toString();
            r.station.host = j.value(u"host").toString();
            r.station.port = j.value(u"port").toInt(8073);
            r.station.snrDb = j.value(u"snrDb").toDouble();
            r.measured = j.value(u"measured").toBool();
            r.scoreDb = j.value(u"scoreDb").toDouble();
            r.reason = j.value(u"reason").toString();
            results.append(r);
        }
        const double hz = a.value(u"frequencyHz").toDouble();
        audition_.restore(results, hz);
        lastAuditionByBand_[int(hz / 1e6)] = when;
        qCInfo(lcStations) << "reusing the Audition from" << when.toString(Qt::ISODate);
    }
}

void Rack::saveConfig() {
    if (configPath_.isEmpty()) return;
    QString err;
    if (!saveRackConfig(configPath_, config_, &err))
        qCWarning(lcStations) << "cannot save" << configPath_ << err;
}

}  // namespace kr::rack
