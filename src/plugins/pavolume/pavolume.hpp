/*
 * <one line to give the program's name and a brief idea of what it does.>
 * Copyright (C) 2014  <copyright holder> <email>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#ifndef PAVOLUME_H
#define PAVOLUME_H

#include "../../gscreen.hpp"
#include "../../plugininterface.hpp"
#include <QSettings>
#include <QtCore>
#include <QtPlugin>
#include <pulse/pulseaudio.h>
#include <string>

class PAVolume : public QObject, public PluginInterface {
    Q_OBJECT
    Q_INTERFACES(PluginInterface)
    Q_PLUGIN_METADATA(IID "your-string-here")

public:
    pa_threaded_mainloop *pa_ml = nullptr;
    pa_mainloop_api *pa_mlapi = nullptr;
    pa_context *pa_ctx = nullptr;

    // Accessed only on the PulseAudio threaded mainloop thread.
    std::string defaultSinkName;
    bool sinkInitialized = false;
    int lastVol = -1;
    bool lastMute = false;

    PAVolume();
    ~PAVolume() override;

    void lKeys(int keys) override;
    QString getName() override;
    QImage getIcon() override;
    void setActive(bool active) override;
    void setVolume(int vol, bool mute);
    bool isPopup() override;
    QObject *getQObject() override;
    void mKeys(int keys) override;

private:
    QSettings *settings = nullptr;
    Gscreen *screen = nullptr;
    bool isActive = false;
    bool hasFocus = false;
    int volume = 0;
    bool isMuted = false;
    QTimer *blinkTimer = nullptr;
    QTimer *hideTimer = nullptr;

    void paint();
    void setKeybackground();

private slots:
    void onVolumeChanged(int vol, bool mute);
    void onHideTimeout();
    void BlinkKeyBackground();

signals:
    void doAction(gAction action, void *data);
};

#endif // PAVOLUME_H
