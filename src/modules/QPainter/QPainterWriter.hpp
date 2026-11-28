// SPDX-FileCopyrightText: 2010-2026 Błażej Szczygieł
// SPDX-License-Identifier: LGPL-3.0-or-later

#pragma once

#include <QPainterHeaders.hpp>

#include <VideoWriter.hpp>
#include <Frame.hpp>
#include <ImgScaler.hpp>

class QPainterDrawable final : public QWidget
{
public:
    QPainterDrawable(class QPainterWriter &);
    ~QPainterDrawable();

    void draw(const Frame &newVideoFrame, bool, bool);

    void resizeEvent(QResizeEvent *) override;

    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;

    void resetOffsets();

    Frame videoFrame;
    QMPlay2OSDList osd_list;
    int Brightness {}, Contrast {}, Gamma {};
private:
    void paintEvent(QPaintEvent *) override;
    bool event(QEvent *) override;

    int X {}, Y {}, W {}, H {}, imgW {}, imgH {};
    int osdX {}, osdY {}, osdW {}, osdH {};
    QPainterWriter &writer;
    QImage img;
    ImgScaler imgScaler;
    QPoint m_videoOffset {}, m_osdOffset {}, m_mousePos {};
    bool m_smoothTransform {}, m_moveVideo {}, m_moveOSD {};
};

/**/

class QPainterWriter final : public VideoWriter
{
    friend class QPainterDrawable;
public:
    QPainterWriter(Module &);
private:
    ~QPainterWriter();

    bool set() override;

    bool readyWrite() const override;

    bool processParams(bool *paramsCorrected) override;

    AVPixelFormats supportedPixelFormats() const override;

    void writeVideo(const Frame &videoFrame, QMPlay2OSDList &&osdList) override;

    QString name() const override;

    bool open() override;

    /**/

    int outW {-1}, outH {-1}, flip {};
    bool m_rotate90 {};
    double aspect_ratio {}, zoom {};

    QPainterDrawable *drawable {};
};

#define QPainterWriterName "QPainter"
