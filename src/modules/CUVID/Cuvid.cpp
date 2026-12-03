// SPDX-FileCopyrightText: 2010-2026 Błażej Szczygieł
// SPDX-License-Identifier: LGPL-3.0-or-later

#include <Cuvid.hpp>
#include <CuvidDec.hpp>

Cuvid::Cuvid() :
    Module("CUVID")
{
    m_icon = QIcon(":/CUVID.svgz");

    init("Enabled", true);
    init("DeintMethod", 2);
    init("DecodeMPEG4", true);
#ifdef Q_OS_WIN
    init("CheckFirstGPU", true);
#endif

    m_deintMethodB = new QComboBox;
    m_deintMethodB->addItems({"Bob", tr("Adaptive")});
    m_deintMethodB->setCurrentIndex(getInt("DeintMethod") - 1);
    if (m_deintMethodB->currentIndex() < 0)
        m_deintMethodB->setCurrentIndex(1);
    m_deintMethodB->setProperty("text", QString(tr("Deinterlacing method") + " (CUVID): "));
    m_deintMethodB->setProperty("module", QVariant::fromValue((void *)this));
    QMPlay2Core.addVideoDeintMethod(m_deintMethodB);
}
Cuvid::~Cuvid()
{
    delete m_deintMethodB;
}

QList<Module::Info> Cuvid::getModulesInfo(const bool showDisabled) const
{
    QList<Info> modulesInfo;
    if (showDisabled || getBool("Enabled"))
        modulesInfo += Info(CuvidName, DECODER, m_icon);
    return modulesInfo;
}
void *Cuvid::createInstance(const QString &name)
{
    if (name == CuvidName && getBool("Enabled"))
    {
        if (CuvidDec::canCreateInstance())
            return new CuvidDec(*this);
    }
    return nullptr;
}

Module::SettingsWidget *Cuvid::getSettingsWidget()
{
    return new ModuleSettingsWidget(*this);
}

bool Cuvid::videoDeintSave()
{
    bool changed = false;
    changed |= maybeSet("DeintMethod", m_deintMethodB->currentIndex() + 1);
    setInstance<CuvidDec>();
    return changed;
}

QMPLAY2_EXPORT_MODULE(Cuvid)

/**/

ModuleSettingsWidget::ModuleSettingsWidget(Module &module) :
    Module::SettingsWidget(module)
{
    m_enabledB = new QCheckBox(tr("Decoder enabled"));
    m_enabledB->setChecked(sets().getBool("Enabled"));

    m_decodeMPEG4 = new QCheckBox(tr("Decode MPEG4 videos"));
    m_decodeMPEG4->setChecked(sets().getBool("DecodeMPEG4"));
    m_decodeMPEG4->setToolTip(tr("Disable if you have problems with decoding MPEG4 (DivX5) videos"));

#ifdef Q_OS_WIN
    m_checkFirstGPU = new QCheckBox(tr("Use CUVID only when primary GPU is NVIDIA"));
    m_checkFirstGPU->setChecked(sets().getBool("CheckFirstGPU"));
#endif

    QGridLayout *layout = new QGridLayout(this);
    layout->addWidget(m_enabledB);
    layout->addWidget(m_decodeMPEG4);
#ifdef Q_OS_WIN
    layout->addWidget(m_checkFirstGPU);
#endif
}

bool ModuleSettingsWidget::saveSettings()
{
    bool changed = false;
    changed |= sets().maybeSet("Enabled", m_enabledB->isChecked());
    changed |= sets().maybeSet("DecodeMPEG4", m_decodeMPEG4->isChecked());
#ifdef Q_OS_WIN
    changed |= sets().maybeSet("CheckFirstGPU", m_checkFirstGPU->isChecked());
#endif
    return changed;
}
