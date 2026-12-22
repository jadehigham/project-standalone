#pragma once

#include <QDateTime>
#include <QFile>
#include <QTextStream>
#include <QTimer>
#include <memory>

#include "control/controlobject.h"
#include "waveform/waveformwidgetfactory.h"

/// Appends one CSV line every 5 seconds to the file named by the environment
/// variable RX3_PERFLOG. Does nothing when the variable is not set.
inline void startRx3PerfLog(QObject* pParent) {
    const QString path = qEnvironmentVariable("RX3_PERFLOG");
    if (path.isEmpty()) {
        return;
    }
    struct Frames {
        double sum = 0;
        double min = 0;
        int count = 0;
    };
    auto pFrames = std::make_shared<Frames>();
    QObject::connect(WaveformWidgetFactory::instance(),
            &WaveformWidgetFactory::waveformMeasured,
            pParent,
            [pFrames](float frameRate, int) {
                pFrames->min = pFrames->count == 0
                        ? frameRate
                        : qMin(pFrames->min, static_cast<double>(frameRate));
                pFrames->sum += frameRate;
                pFrames->count++;
            });
    auto* pTimer = new QTimer(pParent);
    QObject::connect(pTimer, &QTimer::timeout, pParent, [path, pFrames]() {
        QFile file(path);
        const bool isNew = !file.exists();
        if (!file.open(QIODevice::Append | QIODevice::Text)) {
            return;
        }
        QTextStream out(&file);
        if (isNew) {
            out << "time,fps_avg,fps_min,audio_dropouts_total,audio_load,playing1,playing2\n";
        }
        const QString app = QStringLiteral("[App]");
        out << QDateTime::currentDateTime().toString(Qt::ISODate) << ','
            << (pFrames->count ? pFrames->sum / pFrames->count : 0) << ','
            << pFrames->min << ','
            << ControlObject::get(ConfigKey(app, QStringLiteral("audio_latency_overload_count")))
            << ','
            << ControlObject::get(ConfigKey(app, QStringLiteral("audio_latency_usage"))) << ','
            << ControlObject::get(ConfigKey(QStringLiteral("[Channel1]"), QStringLiteral("play")))
            << ','
            << ControlObject::get(ConfigKey(QStringLiteral("[Channel2]"), QStringLiteral("play")))
            << '\n';
        *pFrames = Frames();
    });
    pTimer->start(5000);
}
