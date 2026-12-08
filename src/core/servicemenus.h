// Apps' own right-click entries: the "service menus" Dolphin shows (Extract here, Scan for
// threats, Set as wallpaper…), read from <data dir>/kio/servicemenus/*.desktop so apps written
// for Dolphin show up here unchanged. Qt Core only.
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace uqportal::servicemenus {

struct Action {
    QString file;    // the menu's file
    QString id;      // its [Desktop Action <id>]
    QString name;
    QString icon;
    QString exec;
    QString submenu; // X-KDE-Submenu: the heading these entries sit under ("" for none)
    bool terminal = false; // Terminal=true, on the menu or on this action: runs in a terminal window
};

struct Menu {
    QStringList mimes; // MimeType, with "all/all", "all/allfiles" and "image/*" forms
    int minFiles = 0;  // X-KDE-MinNumberOfUrls
    int maxFiles = 0;  // X-KDE-MaxNumberOfUrls (0: any)
    QList<Action> actions;
};

/// One service menu file's text. No actions when it isn't a Type=Service entry.
Menu parse(const QString &file, const QString &text, const QString &locale);

/// Whether a menu for `mimes` applies to one selected item whose type chain is `chain`
/// (mimeapps::chain) and which is a folder or not.
bool matches(const QStringList &mimes, const QStringList &chain, bool dir);

/// The folders service menus are read from, the user's first.
QStringList dirs();

/// Every menu on this system. A file in the user's own folder counts only when it is marked
/// executable (KDE's rule: a downloaded menu can't run anything until the user says so), and a
/// file name seen in an earlier folder hides the later ones.
QList<Menu> installed(const QStringList &searchDirs = dirs());

/// The entries for a selection: `chains` and `areDirs` describe each selected item.
QList<Action> forSelection(const QList<Menu> &menus, const QList<QStringList> &chains, const QList<bool> &areDirs);

} // namespace uqportal::servicemenus
