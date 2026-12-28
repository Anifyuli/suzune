#pragma once
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <functional>
#include <QNetworkAccessManager>
#include <QObject>
#include <QUrl>
#include <QRegularExpression>
#include <QVariant>

class Controller;

// One headphone in the AutoEQ repository's results/INDEX.md.
struct AutoEqEntry {
    QString name;   // "QKZ AK6"
    QString path;   // URL-encoded, relative to results/: "crinacle/711%20in-ear/QKZ%20AK6"
    QString source; // "crinacle on 711"
};

// Lines look like: - [QKZ AK6](./crinacle/711%20in-ear/QKZ%20AK6) by crinacle on 711
inline QList<AutoEqEntry> parseAutoEqIndex(const QString &md)
{
    static const QRegularExpression re(R"(^- \[(.+?)\]\(\./(.+)\) by (.+)$)",
                                       QRegularExpression::MultilineOption);
    QList<AutoEqEntry> out;
    for (auto it = re.globalMatch(md); it.hasNext();) {
        const auto m = it.next();
        out << AutoEqEntry{m.captured(1), m.captured(2), m.captured(3).trimmed()};
    }
    return out;
}

// A squig.link phone_book.json as lines for parseAutoEqIndex(); folder: where its files are.
// "file" and "suffix" are a string, or lists with one entry per variant.
inline QString squigIndex(const QByteArray &json, const QString &folder, const QString &source)
{
    QString md;
    const QJsonArray brands = QJsonDocument::fromJson(json.startsWith("\xEF\xBB\xBF") ? json.mid(3) : json).array();
    for (const QJsonValue &b : brands) {
        const QString brand = b["name"].toString();
        if (brand.startsWith('_')) continue; // the site's own tools
        for (const QJsonValue &p : b["phones"].toArray()) {
            const QJsonArray files = p["file"].isArray() ? p["file"].toArray() : QJsonArray{p["file"]};
            for (int i = 0; i < files.size(); ++i) {
                const QString file = files[i].toString();
                if (file.isEmpty()) continue;
                md += QString("- [%1](./%2) by %3\n")
                          .arg((brand + ' ' + p["name"].toString() + ' ' + p["suffix"][i].toString()).simplified(),
                               folder + QString::fromLatin1(QUrl::toPercentEncoding(file)), source);
            }
        }
    }
    return md;
}

// Every word of the query must appear in the name; names that start with it come first.
inline QList<int> searchAutoEq(const QList<AutoEqEntry> &all, const QString &query, int limit = 60)
{
    const QStringList words = query.simplified().split(' ', Qt::SkipEmptyParts);
    if (words.isEmpty()) return {};
    QList<int> starts, rest;
    for (int i = 0; i < all.size(); ++i) {
        const QString &n = all[i].name;
        bool ok = true;
        for (const QString &w : words) ok = ok && n.contains(w, Qt::CaseInsensitive);
        if (!ok) continue;
        (n.startsWith(words.first(), Qt::CaseInsensitive) ? starts : rest) << i;
    }
    QList<int> out = starts + rest;
    if (out.size() > limit) out.resize(limit);
    return out;
}

// This computer's codec IDs ("17aa:5092") in the text of /proc/asound/card*/codec*.
inline QStringList codecIds(const QString &text)
{
    static const QRegularExpression re("^Subsystem Id: 0x([0-9a-f]{4})([0-9a-f]{4})$", QRegularExpression::MultilineOption);
    QStringList out;
    for (auto it = re.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        out << m.captured(1) + ":" + m.captured(2);
    }
    return out;
}

// Up to `count` laptops in suzune-presets (folders: "ThinkPad/ThinkPad%20T480/…txt"),
// spread over the list so every brand shows; not the ones with a codec in `own`.
inline QStringList someLaptops(const QList<AutoEqEntry> &all, const QStringList &own, int count = 10)
{
    QStringList models, out;
    for (const AutoEqEntry &e : all)
        if (const QString m = QUrl::fromPercentEncoding(e.path.section('/', 1, 1).toUtf8()); !own.contains(e.source) && !models.contains(m)) models << m;
    count = qMin(count, int(models.size()));
    for (int i = 0; i < count; ++i) out << models[i * models.size() / count];
    return out;
}

// Search a preset repository on GitHub and import a preset in one go: AutoEQ (headphones)
// or suzune-presets (laptop speakers, whose "source" is the codec ID). squig.link has
// measurements instead of presets: the filters are worked out here.
// The index (AutoEQ's is ~1 MB) is cached; nothing is fetched until a search.
class AutoEqSearch : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QVariantList results READ results NOTIFY changed) // {index, name, source}; laptops also {heading}, and index -1 for a model to search

public:
    enum Repo { Headphones, Laptops, Squig };
    explicit AutoEqSearch(Controller *eq, Repo repo = Headphones, QObject *parent = nullptr);
    bool busy() const { return busy_; }
    QString error() const { return error_; }
    QVariantList results() const { return results_; }
    Q_INVOKABLE void search(const QString &query);
    Q_INVOKABLE void importEntry(int index);

signals:
    void changed();
    void imported(const QString &preset, bool ok);

private:
    QString cacheFile() const;
    // Bodies in the order of paths (relative to base_), empty where there's no such file;
    // ok is false if any failed otherwise.
    void fetch(const QStringList &paths, const std::function<void(const QList<QByteArray> &bodies, bool ok)> &done);
    void loadIndex();
    void setIndex(const QString &md);
    void fail(const QString &message);

    Controller *eq_;
    const Repo repo_;
    const QString base_;
    QNetworkAccessManager net_;
    QList<AutoEqEntry> entries_;
    QVariantList results_;
    QString query_, error_;
    bool busy_ = false, loading_ = false;
};
