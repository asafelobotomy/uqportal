#include "clipboard.h"

#include "execline.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QFileInfo>
#include <QGuiApplication>
#include <QBuffer>
#include <QImage>
#include <QMimeData>
#include <QStandardPaths>
#include <QUrl>

namespace uqportal {

namespace {

const QString kGnome = QStringLiteral("x-special/gnome-copied-files");
const QString kKdeCut = QStringLiteral("application/x-kde-cutselection");

} // namespace

Clipboard::Clipboard(QObject *parent) : QObject(parent)
{
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, &Clipboard::changed);
}

bool Clipboard::hasFiles() const { return !files().value(QStringLiteral("paths")).toStringList().isEmpty(); }

void Clipboard::copyFiles(const QStringList &paths, bool cut)
{
    auto *data = new QMimeData;
    QList<QUrl> urls;
    QStringList lines{cut ? QStringLiteral("cut") : QStringLiteral("copy")};
    for (const QString &p : paths) {
        urls << QUrl::fromLocalFile(p);
        lines << urls.last().toString(QUrl::FullyEncoded);
    }
    data->setUrls(urls);
    data->setData(kGnome, lines.join(QLatin1Char('\n')).toUtf8());
    data->setData(kKdeCut, cut ? "1" : "0");
    data->setText(paths.join(QLatin1Char('\n')));
    QGuiApplication::clipboard()->setMimeData(data);
}

QVariantMap Clipboard::files() const
{
    const QMimeData *data = QGuiApplication::clipboard()->mimeData();
    QStringList paths;
    bool cut = false;
    if (data) {
        for (const QUrl &u : data->urls())
            if (u.isLocalFile())
                paths << u.toLocalFile();
        if (data->hasFormat(kGnome))
            cut = data->data(kGnome).startsWith("cut");
        else if (data->hasFormat(kKdeCut))
            cut = data->data(kKdeCut).startsWith('1');
    }
    return {{QStringLiteral("paths"), paths}, {QStringLiteral("cut"), cut}};
}

QVariantMap Clipboard::content() const
{
    const QMimeData *data = QGuiApplication::clipboard()->mimeData();
    if (!data || !data->urls().isEmpty())
        return {};
    if (data->hasImage()) {
        const QImage image = qvariant_cast<QImage>(data->imageData());
        QByteArray png;
        QBuffer out(&png);
        if (!image.isNull() && out.open(QIODevice::WriteOnly) && image.save(&out, "PNG"))
            return {{QStringLiteral("kind"), QStringLiteral("picture")}, {QStringLiteral("bytes"), png}};
    }
    if (data->hasText() && !data->text().isEmpty())
        return {{QStringLiteral("kind"), QStringLiteral("text")}, {QStringLiteral("bytes"), data->text().toUtf8()}};
    return {};
}

QVariantMap Clipboard::heldKeys() const
{
    const Qt::KeyboardModifiers m = QGuiApplication::queryKeyboardModifiers();
    return {{QStringLiteral("ctrl"), m.testFlag(Qt::ControlModifier)}, {QStringLiteral("shift"), m.testFlag(Qt::ShiftModifier)}};
}

void Clipboard::clear() { QGuiApplication::clipboard()->clear(); }

void Clipboard::copyText(const QString &text) { QGuiApplication::clipboard()->setText(text); }

bool Clipboard::openExternally(const QString &path)
{
    // xdg-open, started with execline's environment, so the app it opens doesn't inherit what
    // uqportal set only for itself (QDesktopServices would hand it our whole environment).
    const QString xdgOpen = QStandardPaths::findExecutable(QStringLiteral("xdg-open"));
    if (!xdgOpen.isEmpty())
        return execline::detach({xdgOpen, QString::fromLatin1(QUrl::fromLocalFile(path).toEncoded())},
                                QFileInfo(path).absolutePath());
    return QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

} // namespace uqportal
