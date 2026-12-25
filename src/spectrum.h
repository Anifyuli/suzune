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

public:
    explicit Spectrum(QObject *parent = nullptr);
    ~Spectrum() override;

    bool active() const { return active_; }
    void setActive(bool on);
    QList<qreal> bars() const { return bars_; }
    void setSink(const QString &sink);

signals:
    void activeChanged();
    void barsChanged();

private:
    void capture();
    void tick();

    static constexpr int kSize = 2048, kBars = 64, kRate = 48000;
    std::thread worker_;
    std::atomic<bool> quit_{false}, running_{false}, reconnect_{false};
    std::mutex m_;
    std::string source_;
    std::vector<float> ring_ = std::vector<float>(kSize);
    size_t pos_ = 0;
    bool active_ = false;
    QList<qreal> bars_ = QList<qreal>(kBars, 0.0);
    QTimer timer_;
};
