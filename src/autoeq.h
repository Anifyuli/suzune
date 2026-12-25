#pragma once
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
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

// Search the AutoEQ repository and import a headphone's ParametricEQ.txt in one go.
// The index (~1 MB) is cached for a week; nothing is fetched until a search.
class AutoEqSearch : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QVariantList results READ results NOTIFY changed) // {index, name, source}

public:
    explicit AutoEqSearch(Controller *eq, QObject *parent = nullptr);
    bool busy() const { return busy_; }
    QString error() const { return error_; }
    QVariantList results() const { return results_; }
    Q_INVOKABLE void search(const QString &query);
    Q_INVOKABLE void importEntry(int index);

signals:
    void changed();
    void imported(const QString &preset, bool ok);

private:
    void loadIndex();
    void setIndex(const QString &md);
    void fail(const QString &message);

    Controller *eq_;
    QNetworkAccessManager net_;
    QList<AutoEqEntry> entries_;
    QVariantList results_;
    QString query_, error_;
    bool busy_ = false, loading_ = false;
};
