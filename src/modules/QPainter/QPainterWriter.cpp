// SPDX-FileCopyrightText: 2010-2026 Błażej Szczygieł
// SPDX-License-Identifier: LGPL-3.0-or-later

#include <QPainterWriter.hpp>

#include <QMPlay2OSD.hpp>
#include <Frame.hpp>
#include <Functions.hpp>

QPainterDrawable::QPainterDrawable(QPainterWriter &writer) :
    writer(writer)
{
    setAttribute(Qt::WA_OpaquePaintEvent);
    grabGesture(Qt::PinchGesture);
    setMouseTracking(true);
}
QPainterDrawable::~QPainterDrawable()
{}

void QPainterDrawable::draw(const Frame &newVideoFrame)
{
    if (!newVideoFrame.isEmpty())
    {
        videoFrame = newVideoFrame;
    }
    else if (videoFrame.isEmpty())
    {
        update();
        return;
    }

    if (!newVideoFrame.isEmpty())
        refreshImage();
    updateSmoothTransform();

    const bool hasOsd = !osd_list.isEmpty();
    QRect updateRect(X, Y, W, H);
    updateRect.translate(m_videoOffset);
    if (hasOsd || m_hasOsd)
    {
        QRect osdRect(osdX, osdY, osdW, osdH);
        osdRect.translate(m_osdOffset);
        updateRect |= osdRect;
    }
    m_hasOsd = hasOsd;
    update(updateRect);
}
void QPainterDrawable::refreshImage()
{
    if (videoFrame.isEmpty() || !imgScaler.create(videoFrame))
        return;

    auto createImg = [this](int w, int h) {
        auto imgData = reinterpret_cast<uint8_t *>(av_malloc(w * h * 4 + av_cpu_max_align()));
        img = QImage(imgData, w, h, QImage::Format_RGB32, [](void *ptr) {
            av_free(ptr);
        }, imgData);
    };
    if (img.width() != videoFrame.width() || img.height() != videoFrame.height())
    {
        createImg(videoFrame.width(), videoFrame.height());
    }
    imgScaler.scale(videoFrame, img.bits());
    if (Brightness != 0 || Contrast != 100 || Gamma != 0)
        Functions::ImageEQ(Contrast, Brightness, Gamma, img.bits(), img.bytesPerLine() * img.height());
}

void QPainterDrawable::resizeEvent(QResizeEvent *)
{
    updateSizes();
}
void QPainterDrawable::updateSizes()
{
    const qreal dpr = devicePixelRatioF();
    const double displayAspectRatio = (writer.m_rotate90 && writer.aspect_ratio > 0.0)
        ? 1.0 / writer.aspect_ratio
        : writer.aspect_ratio
    ;
    Functions::getImageSize(displayAspectRatio, writer.zoom, width(), height(), W, H, &X, &Y);
    Functions::getImageSize(writer.aspect_ratio, writer.zoom, width() * dpr, height() * dpr, imgW, imgH);
    if (writer.m_rotate90)
    {
        Functions::getImageSize(displayAspectRatio, writer.zoom, width() * dpr, height() * dpr, videoW, videoH);
    }
    else
    {
        videoW = imgW;
        videoH = imgH;
    }
    Functions::getImageSize(writer.aspect_ratio, writer.zoom, width(), height(), osdW, osdH, &osdX, &osdY);
    updateSmoothTransform();
}
void QPainterDrawable::updateSmoothTransform()
{
    if (img.isNull())
    {
        m_smoothTransform = false;
        return;
    }
    m_smoothTransform = writer.m_rotate90
        ? (videoH != img.width() || videoW != img.height())
        : (videoW != img.width() || videoH != img.height())
    ;
}

void QPainterDrawable::mousePressEvent(QMouseEvent *e)
{
    if (e->buttons() & Qt::LeftButton)
    {
        m_moveVideo = (e->modifiers() & Qt::ShiftModifier);
        m_moveOSD = (e->modifiers() & Qt::ControlModifier);
        if (m_moveVideo || m_moveOSD)
        {
            setProperty("customCursor", (int)Qt::ArrowCursor);
            setCursor(Qt::ClosedHandCursor);
            m_mousePos = e->pos();
        }
    }
    QWidget::mousePressEvent(e);
}
void QPainterDrawable::mouseMoveEvent(QMouseEvent *e)
{
    if ((m_moveVideo || m_moveOSD) && (e->buttons() & Qt::LeftButton))
    {
        const QPoint mouseDiff = e->pos() - m_mousePos;
        QRegion updateRegion;
        if (m_moveVideo)
        {
            updateRegion += QRect(X, Y, W, H).translated(m_videoOffset);
            m_videoOffset += mouseDiff;
            updateRegion += QRect(X, Y, W, H).translated(m_videoOffset);
        }
        if (m_moveOSD)
        {
            updateRegion += QRect(osdX, osdY, osdW, osdH).translated(m_osdOffset);
            m_osdOffset += mouseDiff;
            updateRegion += QRect(osdX, osdY, osdW, osdH).translated(m_osdOffset);
        }
        m_mousePos = e->pos();
        update(updateRegion);
    }
    QWidget::mouseMoveEvent(e);
}
void QPainterDrawable::mouseReleaseEvent(QMouseEvent *e)
{
    if ((m_moveVideo || m_moveOSD) && e->button() == Qt::LeftButton)
    {
        unsetCursor();
        setProperty("customCursor", QVariant());
        m_moveVideo = m_moveOSD = false;
    }
    QWidget::mouseReleaseEvent(e);
}

void QPainterDrawable::resetOffsets()
{
    m_videoOffset = QPoint();
    m_osdOffset = QPoint();
    m_mousePos = QPoint();
    if (m_moveVideo || m_moveOSD)
    {
        unsetCursor();
        setProperty("customCursor", QVariant());
        m_moveVideo = m_moveOSD = false;
    }
    update();
}

void QPainterDrawable::paintEvent(QPaintEvent *)
{
    QPainter p(this);

    QRegion clearRegion(rect());
    if (!img.isNull())
        clearRegion -= QRect(X, Y, W, H).translated(m_videoOffset);
    for (const QRect &r : clearRegion.rects())
        p.fillRect(r, Qt::black);

    if (m_smoothTransform)
        p.setRenderHint(QPainter::SmoothPixmapTransform);

    p.save();
    p.translate(X + W / 2.0 + m_videoOffset.x(), Y + H / 2.0 + m_videoOffset.y());
    if (writer.flip & Qt::Horizontal)
        p.scale(-1.0, 1.0);
    if (writer.flip & Qt::Vertical)
        p.scale(1.0, -1.0);
    if (writer.m_rotate90)
    {
        p.rotate(90.0);
        p.drawImage(QRectF(-H / 2.0, -W / 2.0, H, W), img);
    }
    else
    {
        p.drawImage(QRectF(-W / 2.0, -H / 2.0, W, H), img);
    }
    p.restore();

    if (!osd_list.isEmpty())
    {
        p.translate(osdX + m_osdOffset.x(), osdY + m_osdOffset.y());
        const qreal dpr = devicePixelRatioF();
        if (!qFuzzyCompare(dpr, 1.0))
            p.scale(1.0 / dpr, 1.0 / dpr);
        p.setClipRect(0, 0, imgW, imgH);
        Functions::paintOSD(true, osd_list, osdW * dpr / writer.outW, osdH * dpr / writer.outH, p);
    }
}
bool QPainterDrawable::event(QEvent *e)
{
    /* Pass gesture and touch event to the parent */
    switch (e->type())
    {
        case QEvent::TouchBegin:
        case QEvent::TouchUpdate:
        case QEvent::TouchEnd:
        case QEvent::Gesture:
            return QCoreApplication::sendEvent(parent(), e);
        default:
            return QWidget::event(e);
    }
}

/**/

QPainterWriter::QPainterWriter(Module &module)
{
    addParam("W");
    addParam("H");
    addParam("AspectRatio");
    addParam("Zoom");
    addParam("Flip");
    addParam("Rotate90");
    addParam("ResetOther");
    addParam("Brightness");
    addParam("Contrast");
    addParam("Gamma");

    SetModule(module);
}
QPainterWriter::~QPainterWriter()
{
    delete drawable;
}

bool QPainterWriter::set()
{
    return sets().getBool("Enabled");
}

bool QPainterWriter::readyWrite() const
{
    return drawable;
}

bool QPainterWriter::processParams(bool *)
{
    if (!drawable)
        drawable = new QPainterDrawable(*this);

    bool doResizeEvent = false;
    bool doRefreshImage = false;

    const double _aspect_ratio = getParam("AspectRatio").toDouble();
    const double _zoom = getParam("Zoom").toDouble();
    const int _flip = getParam("Flip").toInt();
    const bool rotate90 = getParam("Rotate90").toBool();
    const int Contrast = getParam("Contrast").toInt() + 100;
    const int Brightness = getParam("Brightness").toInt() * 256 / 100;
    const int Gamma = getParam("Gamma").toInt();
    if (_aspect_ratio != aspect_ratio || _zoom != zoom || _flip != flip || rotate90 != m_rotate90)
    {
        zoom = _zoom;
        aspect_ratio = _aspect_ratio;
        flip = _flip;
        m_rotate90 = rotate90;
        doResizeEvent = true;
    }
    if (Contrast != drawable->Contrast || Brightness != drawable->Brightness || Gamma != drawable->Gamma)
    {
        drawable->Contrast = Contrast;
        drawable->Brightness = Brightness;
        drawable->Gamma = Gamma;
        doRefreshImage = true;
    }

    const int _outW = getParam("W").toInt();
    const int _outH = getParam("H").toInt();
    if (_outW != outW || _outH != outH)
    {
        drawable->videoFrame.clear();
        if (_outW > 0 && _outH > 0)
        {
            outW = _outW;
            outH = _outH;
            emit QMPlay2Core.dockVideo(drawable);
        }
    }

    if (getParam("ResetOther").toBool())
    {
        drawable->resetOffsets();
        modParam("ResetOther", false);
    }

    if (doResizeEvent)
    {
        drawable->updateSizes();
        drawable->update();
    }
    if (doRefreshImage)
    {
        drawable->refreshImage();
        drawable->update();
    }

    return readyWrite();
}

AVPixelFormats QPainterWriter::supportedPixelFormats() const
{
    return {
        AV_PIX_FMT_YUV420P,
        AV_PIX_FMT_YUVJ420P,
        AV_PIX_FMT_YUV422P,
        AV_PIX_FMT_YUVJ422P,
        AV_PIX_FMT_YUV444P,
        AV_PIX_FMT_YUVJ444P,
        AV_PIX_FMT_YUV410P,
        AV_PIX_FMT_YUV411P,
        AV_PIX_FMT_YUVJ411P,
        AV_PIX_FMT_YUV440P,
        AV_PIX_FMT_YUVJ440P,
    };
}

void QPainterWriter::writeVideo(const Frame &videoFrame, QMPlay2OSDList &&osdList)
{
    drawable->osd_list = std::move(osdList);
    drawable->draw(videoFrame);
}

QString QPainterWriter::name() const
{
    return QPainterWriterName;
}

bool QPainterWriter::open()
{
    return true;
}
