#include "autoeq.h"
#include "backend.h"
#include "controller.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkReply>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>
#include <utility>

QString AutoEqSearch::cacheFile() const
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QDir().mkpath(dir);
    return dir + (repo_ == Laptops ? "/laptop-index.md" : "/autoeq-index.md");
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
    QNetworkReply *r = net_.get(request(QUrl(base_ + "INDEX.md")));
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        loading_ = false;
        qCDebug(lcSuzune).noquote() << "preset list:" << r->url().toString() << "·" << r->errorString();
        const QByteArray body = r->readAll();
        const QList<AutoEqEntry> parsed = parseAutoEqIndex(QString::fromUtf8(body));
        if (r->error() == QNetworkReply::NoError && !parsed.isEmpty()) {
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
    const QString path = repo_ == Laptops ? e.path : e.path + "/" + e.path.section('/', -1) + "%20ParametricEQ.txt";
    busy_ = true;
    error_.clear();
    emit changed();
    QNetworkReply *r = net_.get(request(QUrl(base_ + path)));
    connect(r, &QNetworkReply::finished, this, [this, r, e] {
        r->deleteLater();
        busy_ = false;
        qCDebug(lcSuzune).noquote() << "preset file:" << r->url().toString() << "·" << r->errorString();
        if (r->error() != QNetworkReply::NoError) {
            fail(tr("Could not download \"%1\". Check your connection and try again.").arg(e.name));
            emit imported(e.name, false);
            return;
        }
        // importFile names the preset after the file, so keep AutoEQ's file name.
        QTemporaryDir dir;
        const QString path = dir.path() + "/" + QString(e.name).replace('/', '-') + " ParametricEQ.txt";
        QFile f(path);
        const bool ok = f.open(QIODevice::WriteOnly) && f.write(r->readAll()) > 0 && (f.close(), true)
                        && eq_->importFile(QUrl::fromLocalFile(path));
        emit changed();
        emit imported(ok ? eq_->preset() : e.name, ok);
    });
}
