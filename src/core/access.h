// A permission question from org.freedesktop.impl.portal.Access (AccessDialog): xdg-desktop-portal
// asks it before an app gets the camera, its location, a screenshot without asking and the like.
// Pure: what the window shows and the results vardict.
#pragma once

#include "request.h"

#include <QString>
#include <QVariantMap>

namespace uqportal::access {

struct Question {
    QString appId;
    QString title;    // "Allow Firefox to use the camera?"
    QString subtitle; // one line under it
    QString body;     // may be empty
    QString icon;     // a symbolic theme icon; empty: the window picks one
    QString grantLabel = QStringLiteral("Allow");
    QString denyLabel = QStringLiteral("Don't allow");
    bool modal = true;
    DBusChoices choices;
};

/// Reads AccessDialog's arguments. Unknown or wrongly typed options are ignored; an empty label
/// keeps the default.
Question parse(const QString &appId, const QString &title, const QString &subtitle,
               const QString &body, const QVariantMap &options);

/// What the window reads as `ctl.req`.
QVariantMap toMap(const Question &q);

/// The results vardict for the window's answers to the choices: {choices: a(ss)} when the
/// question had any, else empty.
QVariantMap results(const Question &q, const DBusPairs &answers);

} // namespace uqportal::access
