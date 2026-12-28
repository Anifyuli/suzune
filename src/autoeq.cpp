#include "autoeq.h"
#include "backend.h"
#include "controller.h"
#include "eq.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkReply>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>
#include <memory>
#include <utility>

QString AutoEqSearch::cacheFile() const
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QDir().mkpath(dir);
    return dir + (repo_ == Laptops ? "/laptop-index.md" : repo_ == Squig ? "/squig-index.md" : "/autoeq-index.md");
}

static QNetworkRequest request(const QUrl &url)
{
    QNetworkRequest r(url);
    r.setHeader(QNetworkRequest::UserAgentHeader, "Suzune Simpletune");
    r.setTransferTimeout(20000);
    return r;
}

AutoEqSearch::AutoEqSearch(Controller *eq, Repo repo, QObject *parent)
    : QObject(parent), eq_(eq), repo_(repo),
      base_(repo == Laptops ? "https://raw.githubusercontent.com/Anifyuli/suzune-presets/main/"
            : repo == Squig ? "https://squig.link/"
                            : "https://raw.githubusercontent.com/jaakkopasanen/AutoEq/master/results/") {}

static QStringList ownCodecs()
{
    QString text;
    const QDir asound("/proc/asound");
    for (const QString &card : asound.entryList({"card*"}, QDir::Dirs))
        for (const QString &codec : QDir(asound.filePath(card)).entryList({"codec*"}, QDir::Files))
            if (QFile f(asound.filePath(card + "/" + codec)); f.open(QIODevice::ReadOnly)) text += QString::fromUtf8(f.readAll());
    return codecIds(text);
}

void AutoEqSearch::fail(const QString &message)
{
    busy_ = false;
    error_ = message;
    emit changed();
}

void AutoEqSearch::fetch(const QStringList &paths, const std::function<void(const QList<QByteArray> &, bool)> &done)
{
    struct State { QList<QByteArray> bodies; qsizetype left; bool ok = true; };
    auto state = std::make_shared<State>(State{QList<QByteArray>(paths.size()), paths.size()});
    for (int i = 0; i < paths.size(); ++i) {
        QNetworkReply *r = net_.get(request(QUrl(base_ + paths[i])));
        connect(r, &QNetworkReply::finished, this, [r, i, state, done] {
            r->deleteLater();
            qCDebug(lcSuzune).noquote() << "preset source:" << r->url().toString() << "·" << r->errorString();
            if (r->error() == QNetworkReply::NoError) state->bodies[i] = r->readAll();
            else if (r->error() != QNetworkReply::ContentNotFoundError) state->ok = false;
            if (--state->left == 0) done(state->bodies, state->ok);
        });
    }
}

void AutoEqSearch::setIndex(const QString &md)
{
    entries_ = parseAutoEqIndex(md);
}

void AutoEqSearch::loadIndex()
{
    QFile f(cacheFile());
    const bool fresh = f.exists() && QFileInfo(f).lastModified().daysTo(QDateTime::currentDateTime()) < (repo_ == Laptops ? 1 : 7);
    if (f.open(QIODevice::ReadOnly)) setIndex(QString::fromUtf8(f.readAll()));
    if (fresh && !entries_.isEmpty()) return;

    loading_ = busy_ = true;
    error_.clear();
    emit changed();
    // ponytail: only squig.link's own database (Super* Review). The 120 or so others under it
    // are 300 KB each: add them by reviewer (squigsites.json) if they're missed.
    const QStringList lists = repo_ == Squig ? QStringList{"data/phone_book.json", "headphones/data/phone_book.json"} : QStringList{"INDEX.md"};
    fetch(lists, [this](const QList<QByteArray> &bodies, bool ok) {
        loading_ = false;
        const QByteArray body = repo_ != Squig ? bodies[0]
            : (squigIndex(bodies[0], "data/", "Super* Review (in-ear)")
               + squigIndex(bodies[1], "headphones/data/", "Super* Review (over-ear)")).toUtf8();
        const QList<AutoEqEntry> parsed = parseAutoEqIndex(QString::fromUtf8(body));
        if (ok && !parsed.isEmpty()) {
            entries_ = parsed;
            QFile out(cacheFile());
            if (out.open(QIODevice::WriteOnly)) out.write(body);
        } else if (entries_.isEmpty()) { // no stale copy to fall back on either
            fail(tr("Could not reach the preset list. Check your connection and try again."));
            return;
        }
        busy_ = false;
        search(query_);
    });
}

void AutoEqSearch::search(const QString &query)
{
    query_ = query;
    if (entries_.isEmpty() && !loading_) { loadIndex(); if (loading_) return; }
    if (loading_) return; // searched again when the list arrives
    results_.clear();
    if (repo_ == Laptops && query.trimmed().isEmpty()) { // nothing typed: this very laptop, then some others
        const QStringList own = ownCodecs();
        for (int i = 0; i < entries_.size(); ++i)
            if (own.contains(entries_[i].source))
                results_ << QVariantMap{{"index", i}, {"name", entries_[i].name}, {"source", entries_[i].source}, {"heading", results_.isEmpty() ? "own" : ""}};
        bool first = true;
        for (const QString &m : someLaptops(entries_, own))
            results_ << QVariantMap{{"index", -1}, {"name", m}, {"source", ""}, {"heading", std::exchange(first, false) ? "other" : ""}};
    }
    for (int i : searchAutoEq(entries_, query))
        results_ << QVariantMap{{"index", i}, {"name", entries_[i].name}, {"source", entries_[i].source}};
    error_.clear();
    emit changed();
}

void AutoEqSearch::importEntry(int index)
{
    if (index < 0 || index >= entries_.size() || busy_) return;
    const AutoEqEntry e = entries_[index];
    // AutoEQ lists the folder, which has the file's name; suzune-presets the file itself.
    QStringList paths{repo_ == Laptops ? e.path : e.path + "/" + e.path.section('/', -1) + "%20ParametricEQ.txt"};
    if (repo_ == Squig) { // target, calibration (in-ear only), then each side: over-ears were measured three times
        const bool overEar = e.path.startsWith("headphones/");
        paths = overEar ? QStringList{"headphones/data/KEMAR%20DF%20(KB006x)%2010dB%20Tilt%20Target.txt"}
                        : QStringList{"data/Harman%20IE%202019%20Target.txt", "data/IEF%202023%20Cal.txt"};
        for (const char *side : {"L", "R"})
            for (const char *n : overEar ? std::initializer_list<const char *>{"1", "2", "3"} : std::initializer_list<const char *>{""})
                paths << e.path + "%20" + side + n + ".txt";
    }
    busy_ = true;
    error_.clear();
    emit changed();
    fetch(paths, [this, e](const QList<QByteArray> &bodies, bool ok) {
        busy_ = false;
        QByteArray text = bodies[0];
        QString name = e.name;
        if (repo_ == Squig && ok) {
            const bool overEar = e.path.startsWith("headphones/");
            QList<Curve> sides;
            for (int i = overEar ? 1 : 2; i < bodies.size(); ++i)
                if (const Curve c = parseCurve(QString::fromUtf8(bodies[i])); c.size() > 1) sides << c;
            const Preset p = fromMeasurement(sides, parseCurve(QString::fromUtf8(bodies[0])),
                                             overEar ? Curve() : parseCurve(QString::fromUtf8(bodies[1])));
            text = p.bands.isEmpty() ? QByteArray() : toAutoEq(p).toUtf8();
            name += " (squig.link)"; // not over AutoEQ's preset for the same model
        }
        if (!ok || text.isEmpty()) {
            fail(tr("Could not download \"%1\". Check your connection and try again.").arg(e.name));
            emit imported(e.name, false);
            return;
        }
        // importFile names the preset after the file, so keep AutoEQ's file name.
        QTemporaryDir dir;
        const QString path = dir.path() + "/" + QString(name).replace('/', '-') + " ParametricEQ.txt";
        QFile f(path);
        const bool done = f.open(QIODevice::WriteOnly) && f.write(text) > 0 && (f.close(), true)
                          && eq_->importFile(QUrl::fromLocalFile(path));
        emit changed();
        emit imported(done ? eq_->preset() : e.name, done);
    });
}
