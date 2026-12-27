#pragma once
#include <QList>
#include <QObject>
#include <QTimer>
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// CAVA-style spectrum of what the output is playing: records "<sink>.monitor"
// (post-EQ) and turns it into log-spaced bars with gravity falloff.
class Spectrum : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(QList<qreal> bars READ bars NOTIFY barsChanged)
    // Post-EQ peak level in dBFS (falls back slowly), and whether it reached 0 dBFS
    // in the last moments (held so a single clip is still seen).
    Q_PROPERTY(qreal peak READ peak NOTIFY barsChanged)
    Q_PROPERTY(bool clipped READ clipped NOTIFY barsChanged)

public:
    explicit Spectrum(QObject *parent = nullptr);
    ~Spectrum() override;

    bool active() const { return wanted_; }
    void setActive(bool on);
    QList<qreal> bars() const { return bars_; }
    qreal peak() const { return peak_; }
    bool clipped() const { return clipHold_ > 0; }
    void setSink(const QString &sink);

signals:
    void activeChanged();
    void barsChanged();
    void heard(const QList<double> &music); // what plays right now, as kMusicBands (eq.h)

private:
    void capture();
    void tick();
    void sync();
    void updatePlaying();

    static constexpr int kSize = 2048, kBars = 64, kRate = 48000;
    std::thread worker_;
    std::atomic<bool> quit_{false}, running_{false}, reconnect_{false};
    std::mutex m_;
    std::string source_;
    std::vector<float> ring_ = std::vector<float>(kSize);
    size_t pos_ = 0;
    float rawPeak_ = 0; // max |sample| since the last tick, either channel
    qreal peak_ = -90;
    int clipHold_ = 0; // ticks left to show the clip light
    bool wanted_ = false;  // the UI wants it (window visible / page showing it)
    bool playing_ = false; // a real app is playing through the sink
    QList<qreal> bars_ = QList<qreal>(kBars, 0.0);
    QTimer timer_;
};
