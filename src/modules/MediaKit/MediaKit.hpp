// SPDX-FileCopyrightText: 2010-2026 Błażej Szczygieł
// SPDX-License-Identifier: LGPL-3.0-or-later

#pragma once

#include <MediaKitHeaders.hpp>

#include <Module.hpp>

class MediaKit : public Module
{
public:
    MediaKit();
private:
    QList< Info > getModulesInfo( const bool ) const;
    void *createInstance( const QString & );

    SettingsWidget *getSettingsWidget();
};

/**/

class ModuleSettingsWidget : public Module::SettingsWidget
{
    Q_DECLARE_TR_FUNCTIONS( ModuleSettingsWidget )
public:
    ModuleSettingsWidget( Module & );
private:
    bool saveSettings() override;

    QCheckBox *enabledB;
    QDoubleSpinBox *delayB;
};
