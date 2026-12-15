// SPDX-FileCopyrightText: 2010-2026 Błażej Szczygieł
// SPDX-License-Identifier: LGPL-3.0-or-later

#pragma once

#include <GUIHeaders.hpp>

class OtherVFiltersW : public QListWidget
{
public:
    OtherVFiltersW(bool hw);
    ~OtherVFiltersW() = default;

    bool writeSettings();

    inline bool isDirty() const
    {
        return m_dirty;
    }
    inline void clearDirty()
    {
        m_dirty = false;
    }
private:
    void dropEvent(QDropEvent *e) override;
private:
    bool hw;
    bool m_dirty = false;
};
