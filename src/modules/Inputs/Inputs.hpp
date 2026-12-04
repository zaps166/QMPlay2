// SPDX-FileCopyrightText: 2010-2026 Błażej Szczygieł
// SPDX-License-Identifier: LGPL-3.0-or-later

#pragma once

#include <InputsHeaders.hpp>

#include <Module.hpp>

class Inputs final : public Module
{
    Q_OBJECT
public:
    Inputs();
private:
    QList<Info> getModulesInfo(const bool) const override;
    void *createInstance(const QString &) override;

    QList<QAction *> getAddActions() override;

    SettingsWidget *getSettingsWidget() override;

    QIcon toneIcon, pcmIcon;
private:
    void add();
};

/**/

class HzW final : public QWidget
{
public:
    HzW(int, const QStringList &);

    QString getFreqs() const;

    template<typename F>
    void connectFreqs(const QObject *context, const F &f);
private:
    QList<QSpinBox *> hzB;
};

class ModuleSettingsWidget;

class AddD final : public QDialog
{
    Q_OBJECT
public:
    AddD(Settings &, QWidget *parent = nullptr, ModuleSettingsWidget *moduleSetsW = nullptr);

    inline int getSampleRate() const
    {
        return srateB->value();
    }
    inline QString getFreqs() const
    {
        return hzW->getFreqs();
    }

    void save();

    QString execAndGet();
private:
    void channelsChanged(int);
    void add();
private:
    ModuleSettingsWidget *moduleSetsW;
    QGridLayout *layout;
    QSpinBox *srateB;
    Settings &sets;
    HzW *hzW;
};

class ModuleSettingsWidget final : public Module::SettingsWidget
{
    Q_OBJECT
public:
    ModuleSettingsWidget(Module &);
public:
    void applyFreqs();
private:
    bool saveSettings() override;

    AddD *toneGenerator;
    QGroupBox *pcmB;
    QLineEdit *pcmExtsE;
    QList<QRadioButton *> formatB;
    QSpinBox *chnB, *srateB, *offsetB;
    QComboBox *endianB;
};
