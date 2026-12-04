// Which apps open a type of file, and which one is the default: mimeapps.list (the user's and
// the system's, in the order the MIME Applications specification gives) over the MimeType lines
// of the installed apps. This is what xdg-open, Dolphin and Nautilus read too, so a default set
// here is the default everywhere. Qt Core only.
#pragma once

#include "apps.h"

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

namespace uqportal::mimeapps {

struct Lists {
    QHash<QString, QStringList> defaults; // type → app ids (without ".desktop"), best first
    QHash<QString, QStringList> added;
    QHash<QString, QStringList> removed;
};

/// One mimeapps.list's text.
Lists parse(const QString &text);

/// The mimeapps.list files to read, most important first (`desktop` is the lowercased first
/// name of $XDG_CURRENT_DESKTOP, for "<desktop>-mimeapps.list").
QStringList files(const QString &desktop);

/// `mime` and the types it is a kind of, nearest first ("text/x-python" → "text/plain" →
/// "application/octet-stream").
QStringList chain(const QString &mime);

/// The apps that open a file whose type chain is `types`: the defaults of `lists` (earlier
/// lists first), then the added ones, then every app in `all` that names one of the types, the
/// nearest type first and by name within one. An app a list removes for a type isn't offered
/// for it, and removed (Hidden) apps never are.
QList<apps::Entry> pick(const QStringList &types, const QList<Lists> &lists, const QList<apps::Entry> &all);

/// `text` (a mimeapps.list) with `id` as the default for `mime`; everything else is kept.
QString withDefault(const QString &text, const QString &mime, const QString &id);

/// Every installed app (each id once, the first folder wins), read again when a folder changed.
QList<apps::Entry> installed();

/// pick() over what is on this system, for one type.
QList<apps::Entry> appsFor(const QString &mime);

/// Makes `id` the default for `mime` in the user's mimeapps.list. False when it couldn't be
/// written.
bool setDefault(const QString &mime, const QString &id);

} // namespace uqportal::mimeapps
