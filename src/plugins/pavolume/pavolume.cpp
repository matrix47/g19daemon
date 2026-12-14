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

#include "pavolume.hpp"
#include "../../g19daemon.hpp"
#include <QImage>
#include <QMetaObject>
#include <QPainter>
#include <QSettings>
#include <QString>
#include <QtCore>
#include <algorithm>
#include <cmath>
#include <pulse/pulseaudio.h>
#include <pulse/thread-mainloop.h>

namespace {

void sink_cb(pa_context * /*c*/, const pa_sink_info *info, int eol, void *userdata) {
    auto *pav = static_cast<PAVolume *>(userdata);
    if (eol > 0 || !info) {
        return;
    }

    // Ignore events from non-default sinks (e.g. hardware outputs kept at 100%).
    if (!pav->defaultSinkName.empty()) {
        if (!info->name || pav->defaultSinkName != info->name) {
            return;
        }
    }

    const pa_volume_t avg = pa_cvolume_avg(&info->volume);
    const int vol = static_cast<int>(std::lround(
        static_cast<double>(avg) * 100.0 / static_cast<double>(PA_VOLUME_NORM)));
    const bool mute = (info->mute != 0);

    if (!pav->sinkInitialized) {
        pav->lastVol = vol;
        pav->lastMute = mute;
        pav->sinkInitialized = true;
        return;
    }

    if (vol != pav->lastVol || mute != pav->lastMute) {
        pav->lastVol = vol;
        pav->lastMute = mute;
        pav->setVolume(vol, mute);
    }
}

void server_info_cb(pa_context *c, const pa_server_info *info, void *userdata) {
    auto *pav = static_cast<PAVolume *>(userdata);
    if (!info || !info->default_sink_name || info->default_sink_name[0] == '\0') {
        return;
    }

    const std::string newDefault(info->default_sink_name);
    if (newDefault != pav->defaultSinkName) {
        pav->defaultSinkName = newDefault;
        pav->sinkInitialized = false;
        if (pa_operation *o = pa_context_get_sink_info_by_name(
                c, pav->defaultSinkName.c_str(), sink_cb, pav)) {
            pa_operation_unref(o);
        }
    }
}

void subscribe_cb(pa_context *c, pa_subscription_event_type_t t, uint32_t index,
                  void *userdata) {
    auto *pav = static_cast<PAVolume *>(userdata);
    const auto facility = t & PA_SUBSCRIPTION_EVENT_FACILITY_MASK;
    const auto type = t & PA_SUBSCRIPTION_EVENT_TYPE_MASK;

    if (facility == PA_SUBSCRIPTION_EVENT_SERVER) {
        if (pa_operation *o = pa_context_get_server_info(c, server_info_cb, pav)) {
            pa_operation_unref(o);
        }
    } else if (facility == PA_SUBSCRIPTION_EVENT_SINK && type != PA_SUBSCRIPTION_EVENT_REMOVE) {
        if (pa_operation *o = pa_context_get_sink_info_by_index(c, index, sink_cb, pav)) {
            pa_operation_unref(o);
        }
    }
}

void state_cb(pa_context *c, void *userdata) {
    auto *pav = static_cast<PAVolume *>(userdata);

    switch (pa_context_get_state(c)) {
        case PA_CONTEXT_READY: {
            pa_context_set_subscribe_callback(c, subscribe_cb, pav);
            const auto mask = static_cast<pa_subscription_mask_t>(
                PA_SUBSCRIPTION_MASK_SINK | PA_SUBSCRIPTION_MASK_SERVER);
            if (pa_operation *o = pa_context_subscribe(c, mask, nullptr, nullptr)) {
                pa_operation_unref(o);
            } else {
                qDebug() << "pa_context_subscribe() failed";
            }
            if (pa_operation *o = pa_context_get_server_info(c, server_info_cb, pav)) {
                pa_operation_unref(o);
            }
            break;
        }
        case PA_CONTEXT_FAILED:
            pav->sinkInitialized = false;
            pav->defaultSinkName.clear();
            break;
        case PA_CONTEXT_UNCONNECTED:
        case PA_CONTEXT_CONNECTING:
        case PA_CONTEXT_AUTHORIZING:
        case PA_CONTEXT_SETTING_NAME:
        case PA_CONTEXT_TERMINATED:
        default:
            break;
    }
}

}  // namespace

PAVolume::PAVolume() {
    Q_INIT_RESOURCE(pavolume);

    QImage icon(QStringLiteral(":/pavolume/icon.png"));
    screen = new Gscreen(icon, tr("Volume"));
    settings = new QSettings(QStringLiteral("G19Daemon"), QStringLiteral("G19Daemon"));

    blinkTimer = new QTimer(this);
    blinkTimer->setInterval(100);
    connect(blinkTimer, &QTimer::timeout, this, &PAVolume::BlinkKeyBackground);

    hideTimer = new QTimer(this);
    hideTimer->setSingleShot(true);
    hideTimer->setInterval(2000);
    connect(hideTimer, &QTimer::timeout, this, &PAVolume::onHideTimeout);

    pa_ml = pa_threaded_mainloop_new();
    if (pa_ml) {
        pa_mlapi = pa_threaded_mainloop_get_api(pa_ml);
        pa_ctx = pa_context_new(pa_mlapi, "g19daemon-volume");
        if (pa_ctx) {
            pa_context_set_state_callback(pa_ctx, state_cb, this);
            pa_context_connect(pa_ctx, nullptr, PA_CONTEXT_NOFLAGS, nullptr);
            pa_threaded_mainloop_start(pa_ml);
        }
    }
}

PAVolume::~PAVolume() {
    if (blinkTimer) blinkTimer->stop();
    if (hideTimer) hideTimer->stop();

    if (pa_ml) {
        pa_threaded_mainloop_lock(pa_ml);
        if (pa_ctx) {
            pa_context_set_state_callback(pa_ctx, nullptr, nullptr);
            pa_context_set_subscribe_callback(pa_ctx, nullptr, nullptr);
            pa_context_disconnect(pa_ctx);
            pa_context_unref(pa_ctx);
            pa_ctx = nullptr;
        }
        pa_threaded_mainloop_unlock(pa_ml);
        pa_threaded_mainloop_stop(pa_ml);
        pa_threaded_mainloop_free(pa_ml);
        pa_ml = nullptr;
    }

    delete screen;
    delete settings;
}

void PAVolume::setVolume(int vol, bool mute) {
    QMetaObject::invokeMethod(
        this,
        [this, vol, mute]() { onVolumeChanged(vol, mute); },
        Qt::QueuedConnection);
}

void PAVolume::onVolumeChanged(int vol, bool mute) {
    volume = vol;
    isMuted = mute;

    if (!hasFocus) {
        hasFocus = true;
        emit doAction(grabFocus, nullptr);
    }

    if (!isMuted) {
        if (blinkTimer->isActive()) {
            blinkTimer->stop();
        }
        setKeybackground();
    } else if (!blinkTimer->isActive()) {
        blinkTimer->start();
    }

    paint();
    hideTimer->start();
}

void PAVolume::onHideTimeout() {
    if (blinkTimer->isActive()) {
        blinkTimer->stop();
    }
    if (hasFocus) {
        hasFocus = false;
        emit doAction(restoreKeyBackground, nullptr);
        emit doAction(releaseFocus, nullptr);
    }
}

void PAVolume::setKeybackground() {
    QColor color;
    const int clamped = std::clamp(volume, 0, 100);

    color.setBlue(0);
    if (clamped < 50) {
        color.setRed(static_cast<int>(clamped * 5.1));
        color.setGreen(255);
    } else if (clamped > 50) {
        color.setRed(255);
        color.setGreen(static_cast<int>(255 - ((clamped - 50) * 5.1)));
    } else {
        color.setRed(255);
        color.setGreen(255);
    }

    emit doAction(setKeyBackground, &color);
}

QString PAVolume::getName() { return tr("Volume"); }

void PAVolume::lKeys(int /*keys*/) {}

void PAVolume::mKeys(int /*keys*/) {}

void PAVolume::setActive(bool active) {
    isActive = active;
    if (isActive) {
        paint();
    }
}

void PAVolume::paint() {
    QFont header(QStringLiteral("DejaVuSans"), 20);
    QString s;
    int pos;

    QImage sound(QStringLiteral(":/pavolume/sound.png"));

    QPainter *p = screen->begin();
    p->drawImage((320 - sound.width()) / 2, (146 - sound.height()) / 2, sound);
    p->setFont(header);

    if (isMuted) {
        s = QStringLiteral("Muted");
        pos = 0;
    } else {
        s = QString::number(volume) + QStringLiteral("%");
        pos = std::clamp(volume, 0, 100);
    }

    screen->drawVGuage(5, 171, 310, 30, pos);
    p->setPen(qRgb(255, 255, 255));
    p->drawText(5, 171, 310, 30, Qt::AlignCenter, s);
    screen->end();
    emit doAction(displayScreen, screen);
}

void PAVolume::BlinkKeyBackground() {
    static int red = 0;
    static bool up = true;
    QColor color;

    if (up && (red < 255)) {
        red += 20;
    } else {
        red -= 20;
    }

    if (red >= 255) {
        up = false;
        red = 255;
    }

    if (red <= 0) {
        up = true;
        red = 0;
    }

    color.setRed(red);
    color.setGreen(0);
    color.setBlue(0);
    emit doAction(setKeyBackground, &color);
}

bool PAVolume::isPopup() { return true; }

QImage PAVolume::getIcon() { return QImage(QStringLiteral(":/pavolume/menu_icon.png")); }

QObject *PAVolume::getQObject() { return this; }
