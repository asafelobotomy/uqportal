// image://thumb/<encoded path>?<mime>&<modified>: a file's thumbnail (thumbnails.h), made on a
// pool of its own, never on the window's thread (a video thumbnailer can take seconds). The
// modified time in the URL makes a changed file load afresh. No thumbnail: an empty image, and
// the delegate keeps showing the file's icon. A game has two more parts, "&<icon>&<cover>", and
// gets its cartridge, card or disc with the cover on it (romart.h). A fifth part, a number, asks
// for that page of a PDF instead (media.h; Quick look).
#pragma once

#include <QAtomicInt>
#include <QQuickAsyncImageProvider>
#include <QQuickImageResponse>
#include <QQuickTextureFactory>
#include <QRunnable>
#include <QThreadPool>
#include <QUrl>

#include "media.h"
#include "romart.h"
#include "thumbnails.h"

namespace uqportal {

class ThumbResponse : public QQuickImageResponse, public QRunnable {
public:
    ThumbResponse(const QString &id, const QSize &requested)
    {
        setAutoDelete(false);
        const qsizetype q = id.indexOf(QLatin1Char('?'));
        m_path = QUrl::fromPercentEncoding(id.left(q < 0 ? id.size() : q).toUtf8());
        const QStringList parts = q < 0 ? QStringList() : id.mid(q + 1).split(QLatin1Char('&'));
        m_mime = parts.value(0);
        m_icon = parts.value(2);
        m_cover = QUrl::fromPercentEncoding(parts.value(3).toUtf8());
        m_page = parts.value(4).toInt();
        m_px = requested.isValid() ? qMax(requested.width(), requested.height()) : 128;
    }
    QQuickTextureFactory *textureFactory() const override { return QQuickTextureFactory::textureFactoryForImage(m_image); }
    // The view no longer wants it (scrolled past, the folder left): a request still waiting
    // ends without work, so the thumbnails on screen don't queue behind hundreds gone by.
    void cancel() override { m_cancelled.storeRelaxed(1); }
    void run() override
    {
        if (!m_cancelled.loadRelaxed() && m_page > 0)
            m_image = media::pdfPage(m_path, m_page, m_px);
        else if (!m_cancelled.loadRelaxed())
            m_image = m_icon.isEmpty() ? thumbs::get(m_path, m_mime, m_px) : romart::get(m_path, m_icon, m_cover, m_px);
        emit finished();
    }

private:
    QAtomicInt m_cancelled;
    QString m_path, m_mime, m_icon, m_cover;
    int m_px = 128;
    int m_page = 0;
    QImage m_image;
};

class ThumbProvider : public QQuickAsyncImageProvider {
public:
    ThumbProvider() { m_pool.setMaxThreadCount(3); }
    ~ThumbProvider() override { m_pool.clear(); m_pool.waitForDone(); }
    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &requested) override
    {
        auto *r = new ThumbResponse(id, requested);
        m_pool.start(r);
        return r;
    }

private:
    QThreadPool m_pool;
};

} // namespace uqportal
