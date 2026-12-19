// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

// Starts the engine when none answers, so one launcher opens the whole rack: kiwi-rack-engine from
// beside this program (or the PATH), with nice-rack/rack.json in the config folder (~/.config on Linux, ~/Library/Preferences on macOS), written with six Auto
// radios the first time. The engine it started is asked to stop (and saves any Over it is
// recording) when the window closes; an engine started some other way is left alone.

#include <QObject>
#include <QProcess>
#include <QUrl>

class EngineStarter : public QObject {
    Q_OBJECT
public:
    explicit EngineStarter(QObject *parent = nullptr);
    ~EngineStarter() override;
    /// Starts the engine unless `connected` says one already answers, or it started one already.
    /// It gives up after three starts, so an engine that can't run isn't restarted forever.
    void startIfNeeded(bool connected);
    static QString configPath();
    /// Whether something accepts connections at the engine's address, looking for half a second.
    static bool answers(const QUrl &engine);

private:
    QProcess m_engine;
    int m_starts = 0;
};
