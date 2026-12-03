// SPDX-FileCopyrightText: 2010-2026 Błażej Szczygieł
// SPDX-License-Identifier: LGPL-3.0-or-later

#include <Subtitles.hpp>
#include <SRT.hpp>
#include <Classic.hpp>
#include <Settings.hpp>

Subtitles::Subtitles() :
    Module("Subtitles")
{
    m_icon = QIcon(":/Subtitles.svgz");

    init("SRT_enabled", true);
    init("Classic_enabled", true);
    init("Use_mDVD_FPS", true);
    init("Sub_max_s", 5.0);
}

QList<Subtitles::Info> Subtitles::getModulesInfo(const bool showDisabled) const
{
    QList<Info> modulesInfo;
    if (showDisabled || getBool("SRT_enabled"))
        modulesInfo += Info(SRTSubsName, SUBSDEC, QStringList{"srt", "vtt", "webvtt"});
    if (showDisabled || getBool("Classic_enabled"))
        modulesInfo += Info(ClassicSubsName, SUBSDEC, QStringList{"sub", "txt", "tmp"});
    return modulesInfo;
}
void *Subtitles::createInstance(const QString &name)
{
    if (name == SRTSubsName && getBool("SRT_enabled"))
        return new SRT;
    else if (name == ClassicSubsName && getBool("Classic_enabled"))
        return new Classic(getBool("Use_mDVD_FPS"), getDouble("Sub_max_s"));
    return nullptr;
}

Subtitles::SettingsWidget *Subtitles::getSettingsWidget()
{
    return new ModuleSettingsWidget(*this);
}

QMPLAY2_EXPORT_MODULE(Subtitles)

/**/

ModuleSettingsWidget::ModuleSettingsWidget(Module &module) :
    Module::SettingsWidget(module)
{
    srtEB = new QCheckBox(tr("SRT reading"));
    srtEB->setChecked(sets().getBool("SRT_enabled"));

    classicEB = new QCheckBox(tr("Classic subtitles reading"));
    classicEB->setChecked(sets().getBool("Classic_enabled"));

    mEB = new QCheckBox(tr("Use the specified FPS in MicroDVD subtitles (if exists)"));
    mEB->setChecked(sets().getBool("Use_mDVD_FPS"));

    QLabel *maxLenL = new QLabel(tr("The maximum duration of subtitles without a specified length") + ": ");

    maxLenB = new QDoubleSpinBox;
    maxLenB->setRange(0.5, 9.5);
    maxLenB->setDecimals(1);
    maxLenB->setSingleStep(0.1);
    maxLenB->setSuffix(" " + tr("sec"));
    maxLenB->setValue(sets().getDouble("Sub_max_s"));

    QGridLayout *layout = new QGridLayout(this);
    layout->addWidget(srtEB, 0, 0, 1, 2);
    layout->addWidget(classicEB, 1, 0, 1, 2);
    layout->addWidget(mEB, 2, 0, 1, 2);
    layout->addWidget(maxLenL, 3, 0, 1, 1);
    layout->addWidget(maxLenB, 3, 1, 1, 1);
}

bool ModuleSettingsWidget::saveSettings()
{
    bool changed = false;
    changed |= sets().maybeSet("SRT_enabled", srtEB->isChecked());
    changed |= sets().maybeSet("Classic_enabled", classicEB->isChecked());
    changed |= sets().maybeSet("Use_mDVD_FPS", mEB->isChecked());
    changed |= sets().maybeSet("Sub_max_s", maxLenB->value());
    return changed;
}
