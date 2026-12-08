// "Send by email" from org.freedesktop.impl.portal.Email (ComposeEmail): no window, the default
// mail app (x-scheme-handler/mailto) opens with the message filled in. Pure: the options read,
// the mailto: URI and the command for the app's Exec line.
#pragma once

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace uqportal::email {

struct Message {
    QStringList to;
    QStringList cc;
    QStringList bcc;
    QString subject;
    QString body;
    QStringList attachments; // local paths
};

/// Reads ComposeEmail's options: address and addresses (both go to `to`), cc, bcc, subject,
/// body, attachments (paths or file:// URIs; anything else is left out). Wrongly typed keys are
/// ignored.
Message parse(const QVariantMap &options);

/// The RFC 6068 mailto: URI, with one attach= per attachment (a file:// URI), as Evolution,
/// KMail, Claws and Geary read it.
QString mailto(const Message &m);

/// The command that opens a compose window in the mail app `appId` whose Exec line is `exec`:
/// Thunderbird and Betterbird get `-compose` with every field (their mailto: handling drops
/// attachments), any other app the mailto: URI in place of its %u. Empty when the line is broken.
QStringList command(const QString &appId, const QString &exec, const Message &m);

} // namespace uqportal::email
