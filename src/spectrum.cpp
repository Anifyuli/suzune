#include "spectrum.h"
#include "backend.h"
#include "eq.h"
#include "pulse.h"
#include <pulse/simple.h>
#include <QCoreApplication>
#include <algorithm>
#include <chrono>
#include <cmath>

using namespace std::chrono_literals;

Spectrum::Spectrum(QObject *parent) : QObject(parent)
{
    timer_.setInterval(33); // ~30 fps
    connect(&timer_, &QTimer::timeout, this, &Spectrum::tick);
    connect(&Pulse::get(), &Pulse::inputsChanged, this, [this] { updatePlaying(); });
    worker_ = std::thread(&Spectrum::capture, this);
    updatePlaying();
}

Spectrum::~Spectrum()
{
    quit_ = true;
    worker_.join();
}

void Spectrum::setActive(bool on)
{
    if (on == wanted_) return;
    wanted_ = on;
    sync();
    emit activeChanged();
}

void Spectrum::setSink(const QString &sink)
{
    std::lock_guard l(m_);
    const std::string src = sink.toStdString() + ".monitor";
    if (src == source_) return;
    source_ = src;
    reconnect_ = true;
}

void Spectrum::updatePlaying()
{
    const QString own = QString::number(QCoreApplication::applicationPid());
    bool playing = false;
    for (const InputInfo &in : Pulse::get().inputs()) {
        const QString node = in.props.value("node.name");
        if (in.paused) continue;
        if (node.startsWith(kSink) || in.props["application.process.id"] == own) continue;
        playing = true;
        break;
    }
    if (playing == playing_) return;
    playing_ = playing;
    sync();
}

void Spectrum::sync()
{
    const bool run = wanted_ && playing_;
    running_ = run; // no capture while hidden or silent: lets the sound card idle
    if (run) timer_.start(); // when off, tick() lets the bars fall, then stops
}

void Spectrum::capture()
{
    const pa_sample_spec ss{PA_SAMPLE_FLOAT32LE, kRate, 2}; // stereo: the meter needs each channel's peak
    // PipeWire's default block: asking for less would tighten the deadline of every app playing.
    constexpr uint32_t hop = 1024;
    const pa_buffer_attr attr{uint32_t(-1), uint32_t(-1), uint32_t(-1), uint32_t(-1), 2 * hop * sizeof(float)};
    while (!quit_) {
        std::string src;
        {
            std::lock_guard l(m_);
            src = source_;
            reconnect_ = false;
        }
        if (!running_ || src.empty()) { std::this_thread::sleep_for(100ms); continue; }
        int err = 0;
        pa_simple *s = pa_simple_new(nullptr, "Suzune Simpletune", PA_STREAM_RECORD, src.c_str(),
                                     "Spectrum", &ss, nullptr, &attr, &err);
        if (!s) { std::this_thread::sleep_for(1s); continue; }
        float buf[2 * hop];
        while (!quit_ && running_ && !reconnect_ && pa_simple_read(s, buf, sizeof buf, &err) >= 0) {
            std::lock_guard l(m_);
            for (uint32_t i = 0; i < hop; ++i) {
                const float a = buf[2 * i], b = buf[2 * i + 1];
                rawPeak_ = std::max({rawPeak_, std::fabs(a), std::fabs(b)});
                ring_[pos_] = 0.5f * (a + b); // the spectrum is of the mono mix
                pos_ = (pos_ + 1) % kSize;
            }
        }
        pa_simple_free(s);
    }
}

void Spectrum::tick()
{
    std::vector<std::complex<double>> x(kSize);
    float raw = 0;
    if (running_) {
        std::lock_guard l(m_);
        raw = rawPeak_;
        rawPeak_ = 0;
        for (int i = 0; i < kSize; ++i) {
            const double hann = 0.5 - 0.5 * std::cos(2 * M_PI * i / (kSize - 1));
            x[i] = ring_[(pos_ + i) % kSize] * hann;
        }
    }
    fft(x);
    if (raw > 1e-4f) {
        QList<double> music(kMusicBands, 0.0);
        for (int k = 1; k < kSize / 2; ++k)
            if (const int b = musicBandOf(double(k) * kRate / kSize); b >= 0) music[b] += std::norm(x[k]);
        emit heard(music);
    }

    bool any = false;
    const double binHz = double(kRate) / kSize, lo = 30, hi = 16000;
    for (int b = 0; b < kBars; ++b) {
        const double f0 = lo * std::pow(hi / lo, double(b) / kBars);
        const double f1 = lo * std::pow(hi / lo, double(b + 1) / kBars);
        const int k0 = std::max(1, int(f0 / binHz));
        const int k1 = std::max(k0 + 1, int(f1 / binHz));
        double mag = 0;
        for (int k = k0; k < k1 && k < kSize / 2; ++k) mag = std::max(mag, std::abs(x[k]));
        const double db = 20 * std::log10(mag * 4 / kSize + 1e-9); // hann gain 0.5, one-sided x2
        const double v = std::clamp((db + 70) / 70, 0.0, 1.0);    // -70..0 dBFS -> 0..1
        double &bar = bars_[b];
        bar = v > bar ? bar * 0.3 + v * 0.7 : std::max(v, bar - 0.025); // fast attack, gravity fall
        any = any || bar > 0.001;
    }
    // Meter: instant rise, ~20 dB/s fall. 0 dBFS (or the float's last step below it)
    // means the output clipped; soft clip keeps it just under, so the light stays off.
    const qreal db = 20 * std::log10(raw + 1e-9);
    peak_ = db > peak_ ? db : std::max(db, peak_ - 20.0 * timer_.interval() / 1000);
    peak_ = std::max(peak_, -90.0);
    if (raw >= 0.9999f) clipHold_ = 1500 / std::max(1, timer_.interval());
    else if (clipHold_ > 0) --clipHold_;
    any = any || peak_ > -89 || clipHold_ > 0;
    emit barsChanged();
    if (!running_ && !any) timer_.stop();
}
