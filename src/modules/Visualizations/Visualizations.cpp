// SPDX-FileCopyrightText: 2010-2026 Błażej Szczygieł
// SPDX-License-Identifier: LGPL-3.0-or-later

#include <Visualizations.hpp>

#include <SimpleVis.hpp>
#include <FFTSpectrum.hpp>

Visualizations::Visualizations() :
    Module("Visualizations")
{
    m_icon = QIcon(":/Visualizations.svgz");

    constexpr int ms = 17;

    init("RefreshTime", ms);
    init("SimpleVis/SoundLength", ms);
    init("FFTSpectrum/Size", 8);
    init("FFTSpectrum/LimitFreq", 20000);
    init("FFTSpectrum/LinearScale", false);
}

QList<Visualizations::Info> Visualizations::getModulesInfo(const bool) const
{
    QList<Info> modulesInfo;
    modulesInfo += Info(SimpleVisName, QMPLAY2EXTENSION);
    modulesInfo += Info(FFTSpectrumName, QMPLAY2EXTENSION);
    return modulesInfo;
}
void *Visualizations::createInstance(const QString &name)
{
    if (name == SimpleVisName)
        return new SimpleVis(*this);
    else if (name == FFTSpectrumName)
        return new FFTSpectrum(*this);
    return nullptr;
}

Visualizations::SettingsWidget *Visualizations::getSettingsWidget()
{
    return new ModuleSettingsWidget(*this);
}

QMPLAY2_EXPORT_MODULE(Visualizations)

/**/

ModuleSettingsWidget::ModuleSettingsWidget(Module &module) :
    Module::SettingsWidget(module)
{
    if (!QMPlay2Core.isGlOnWindow())
    {
        refTimeB = new QSpinBox;
        refTimeB->setRange(1, 500);
        refTimeB->setSuffix(tr(" ms"));
        refTimeB->setValue(sets().getInt("RefreshTime"));
    }

    sndLenB = new QSpinBox;
    sndLenB->setRange(1, 500);
    sndLenB->setSuffix(tr(" ms"));
    sndLenB->setValue(sets().getInt("SimpleVis/SoundLength"));

    fftSizeB = new QSpinBox;
    fftSizeB->setRange(5, 12);
    fftSizeB->setPrefix("2^");
    fftSizeB->setValue(sets().getInt("FFTSpectrum/Size"));

    const auto freqStr = tr("%1 kHz");
    m_fftLimitFreqB = new QComboBox;
    m_fftLimitFreqB->addItems({
        tr("No limit"),
        freqStr.arg(20),
        freqStr.arg(22),
    });
    m_fftLimitFreqB->setItemData(0, int(0));
    m_fftLimitFreqB->setItemData(1, 20000);
    m_fftLimitFreqB->setItemData(2, 22000);
    switch (int freq = sets().getInt("FFTSpectrum/LimitFreq"))
    {
        case 20000:
            m_fftLimitFreqB->setCurrentIndex(1);
            break;
        case 22000:
            m_fftLimitFreqB->setCurrentIndex(2);
            break;
        default:
            if (freq > 0)
            {
                m_fftLimitFreqB->addItem(freqStr.arg(freq / 1000.0));
                m_fftLimitFreqB->setCurrentIndex(3);
            }
            else
            {
                m_fftLimitFreqB->setCurrentIndex(0);
            }
            break;
    }

    m_fftLinearScaleB = new QCheckBox(tr("Linear volume scale in FFT spectrum"));
    m_fftLinearScaleB->setChecked(sets().getBool("FFTSpectrum/LinearScale"));

    QFormLayout *layout = new QFormLayout(this);
    if (refTimeB)
        layout->addRow(tr("Refresh time: "), refTimeB);
    layout->addRow(tr("Displayed sound length: "), sndLenB);
    layout->addRow(tr("FFT spectrum size: "), fftSizeB);
    layout->addRow(tr("Limit frequency in FFT spectrum"), m_fftLimitFreqB);
    layout->addRow(m_fftLinearScaleB);

    if (refTimeB)
        connect(refTimeB, qOverload<int>(&QSpinBox::valueChanged), sndLenB, &QSpinBox::setValue);
}

bool ModuleSettingsWidget::saveSettings()
{
    bool changed = false;
    if (refTimeB)
        changed |= sets().maybeSet("RefreshTime", refTimeB->value());
    changed |= sets().maybeSet("SimpleVis/SoundLength", sndLenB->value());
    changed |= sets().maybeSet("FFTSpectrum/Size", fftSizeB->value());
    changed |= sets().maybeSet("FFTSpectrum/LinearScale", m_fftLinearScaleB->isChecked());
    changed |= sets().maybeSet("FFTSpectrum/LimitFreq", m_fftLimitFreqB->currentData().toInt());
    return changed;
}
