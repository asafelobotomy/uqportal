// What oysterAV, uQ's virus scanner, knows about the folders on show: which files it has
// flagged, when it last scanned there, and whether it watches the folder as files change.
// uQportal only asks (`oyst-cli status folder PATH --json`, which starts no scan) and shows
// the answer; without oysterAV nothing is asked and nothing is shown. Qt Core only.
#pragma once

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QVariantMap>

namespace uqportal {

namespace scan {

struct State {
    bool known = false;            // oysterAV answered for this folder
    bool watched = false;          // on-access protection covers it
    QDateTime lastScan;            // the newest whole scan over it; invalid: never
    bool lastClean = false;
    QHash<QString, QString> flagged; // path → the threat's name
    qint64 asked = 0;              // when (ms), for looking again later
};

/// The answer of `oyst-cli status folder --json` as a State; `known` is false when it isn't one.
State parse(const QByteArray &json);

/// "Scanned 3 Dec, clean", "Never scanned by oysterAV", with "watched" in front when it is.
/// "" when nothing is known. `today` decides between a time and a date.
QString summary(const State &s, const QDateTime &now);

} // namespace scan

class Scan : public QObject {
    Q_OBJECT
    /// oysterAV is installed (its `oyst-cli` is on the PATH).
    Q_PROPERTY(bool available READ available CONSTANT)
    /// Goes up whenever an answer came: bind to it to ask threat() and summary() again.
    Q_PROPERTY(int revision READ revision NOTIFY changed)

public:
    explicit Scan(QObject *parent = nullptr);

    bool available() const { return !m_program.isEmpty(); }
    int revision() const { return m_revision; }

    /// Ask oysterAV about `folder` (a plain folder on this computer), unless it was asked in
    /// the last half minute. The answer arrives later (`changed`).
    Q_INVOKABLE void look(const QString &folder);
    /// The threat oysterAV named for this file, or for something inside this folder; "" when
    /// it isn't flagged (or nothing is known).
    Q_INVOKABLE QString threat(const QString &path) const;
    /// How many flagged files are in or below `folder`.
    Q_INVOKABLE int flaggedIn(const QString &folder) const;
    /// One line for the status bar about `folder` (scan::summary).
    Q_INVOKABLE QString summary(const QString &folder) const;

signals:
    void changed();

private:
    QString m_program;
    int m_revision = 0;
    QHash<QString, scan::State> m_states;
    QHash<QString, bool> m_asking;
};

} // namespace uqportal
