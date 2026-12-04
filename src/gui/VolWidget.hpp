// SPDX-FileCopyrightText: 2010-2026 Błażej Szczygieł
// SPDX-License-Identifier: LGPL-3.0-or-later

#pragma once

#include <GUIHeaders.hpp>

#include <Slider.hpp>

class VolWidget : public QWidget
{
    Q_OBJECT
public:
    VolWidget(int max);

    inline int volumeL() const
    {
        return vol[0].value();
    }
    inline int volumeR() const
    {
        return vol[1].value();
    }

    void setVolume(int volL, int volR, bool first = false);
    void changeVolume(int deltaVol);
public:
    void setMaximumVolume(int max);
private:
    void customContextMenuRequested(const QPoint &pos);
    void splitTriggered(bool splitted);

    void sliderValueChanged(int v);
signals:
    void volumeChanged(int l, int r);
private:
    void setSlidersToolTip();

    QAction *splitA;
    Slider vol[2];
    QMenu menu;
};
