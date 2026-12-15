// SPDX-FileCopyrightText: 2010-2026 Błażej Szczygieł
// SPDX-License-Identifier: LGPL-3.0-or-later

#include <FileAssociation.hpp>

#include <Version.hpp>

#define VER 6

FileAssociation::FileAssociation() :
    Module("FileAssociation")
{
    m_icon = QIcon(":/FileAssociation.svgz");

    init("Associate", true);
    init("Dirs", true);
    init("Drvs", true);
    init("AudioCD", true);
    if (!Version::isPortable() && QMPlay2Core.getSettingsProfile() == "/" && getUInt("Ver") < VER)
    {
        reallyFirsttime = contains("Ver");
        set("Ver", VER);
        QMetaObject::invokeMethod(this, [this] {
            firsttime();
        }, Qt::QueuedConnection);
    }
}

QList<FileAssociation::Info> FileAssociation::getModulesInfo(const bool) const
{
    return QList<Info>();
}
void *FileAssociation::createInstance(const QString &)
{
    return NULL;
}

FileAssociation::SettingsWidget *FileAssociation::getSettingsWidget()
{
    return new ModuleSettingsWidget(*this);
}

void FileAssociation::firsttime()
{
    if (QMessageBox::question(NULL, tr("File association"), tr("Do you want to associate files with QMPlay2"), QMessageBox::Yes, QMessageBox::No) == QMessageBox::Yes)
    {
        QDialog d;
        QDialogButtonBox bb;
        QVBoxLayout layout(&d);
        ModuleSettingsWidget *settingsW = (ModuleSettingsWidget *)getSettingsWidget();
        bb.setStandardButtons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        connect(&bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
        connect(&bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
        if (!settingsW->selectAllB->isChecked())
            settingsW->selectAllB->click();
        layout.addWidget(settingsW);
        layout.addWidget(&bb);
        layout.setContentsMargins(2, 2, 2, 2);
        d.resize(0, 380);
        if (d.exec() == QDialog::Accepted)
            settingsW->saveSettings();
    }
    else if (reallyFirsttime)
        set("Associate", false);
}

QMPLAY2_EXPORT_MODULE(FileAssociation)

/**/

enum ShellContextMenu {DIRECTORY, DRIVE};

static void AddStringToReg(const QString &regPath, const QString &value)
{
    HKEY key;
    if (!RegCreateKeyW(HKEY_CURRENT_USER, (WCHAR *)QString("Software\\Classes\\" + regPath).utf16(), &key))
    {
        RegSetValueExW(key, NULL, 0, REG_SZ, (const BYTE *)value.utf16(), value.size() * sizeof(WCHAR) + 2);
        RegCloseKey(key);
    }
}
static void CreateQMPlay2Key(const QString &name, const QString &path, const unsigned icon, const QString &enqueueInQMPlay2)
{
    AddStringToReg(name + "\\DefaultIcon", path + "," + QString::number(icon));
    AddStringToReg(name + "\\Shell\\Open\\command", "\"" + path + "\" \"%1\"");
    AddStringToReg(name + "\\Shell\\" + enqueueInQMPlay2 + "\\command", "\"" + path + "\" --enqueue \"%1\"");
}
static void CreateShellContextMenu(const ShellContextMenu shellContextMenu, const QString &path, const QString &playInQMPlay2)
{
    QString name, p1;
    switch (shellContextMenu)
    {
        case DIRECTORY:
            name = "Directory";
            p1 = "\"%1\"";
            break;
        case DRIVE:
            name = "Drive";
            p1 = "%1";
            break;
    }
    AddStringToReg(name + "\\shell\\QMPlay2", playInQMPlay2);
    AddStringToReg(name + "\\shell\\QMPlay2\\command", "\"" + path + "\" " + p1);
}
static QStringList EnumExtensionKeys()
{
    HKEY key;
    QStringList keys;
    if (!RegOpenKeyW(HKEY_CURRENT_USER, L"Software\\Classes", &key))
    {
        WCHAR name[256];
        for (DWORD d = 0; !RegEnumKeyW(key, d, name, sizeof name / sizeof *name); ++d)
        {
            WCHAR value[16];
            DWORD valueLen = sizeof value;
            QString keyName = QString::fromUtf16((const ushort *)name);
            if (!SHGetValueW(HKEY_CURRENT_USER, (WCHAR *)QString("Software\\Classes\\" + keyName).utf16(), NULL, NULL, value, &valueLen) && !wcsncmp(value, L"QMPlay2", 7))
                keys += keyName;
        }
        RegCloseKey(key);
    }
    return keys;
}
static void RemoveQMPlay2Keys()
{
    SHDeleteKeyW(HKEY_CURRENT_USER, L"Software\\Classes\\QMPlay2");
    SHDeleteKeyW(HKEY_CURRENT_USER, L"Software\\Classes\\AudioCD");
    SHDeleteKeyW(HKEY_CURRENT_USER, L"Software\\Classes\\QMPlay2Playlist");
    SHDeleteKeyW(HKEY_CURRENT_USER, L"Software\\Classes\\Drive\\shell\\QMPlay2");
    SHDeleteKeyW(HKEY_CURRENT_USER, L"Software\\Classes\\Directory\\shell\\QMPlay2");
    for (const QString &extension : EnumExtensionKeys())
        SHDeleteKeyW(HKEY_CURRENT_USER, (WCHAR *)QString("Software\\Classes\\" + extension).utf16());
}

/**/

ModuleSettingsWidget::ModuleSettingsWidget(Module &module) :
    Module::SettingsWidget(module),
    ignoreCheck(false)
{
    associateB = new QGroupBox(tr("Associate files with QMPlay2"));
    associateB->setCheckable(true);
    associateB->setChecked(sets().getBool("Associate"));

    selectAllB = new QPushButton(tr("Select all"));
    connect(selectAllB, &QAbstractButton::clicked, this, &ModuleSettingsWidget::selectAll);
    selectAllB->setCheckable(true);

    extensionLW = new QListWidget;
    connect(extensionLW, &QListWidget::itemChanged, this, &ModuleSettingsWidget::checkSelected);
    extensionLW->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    extensionLW->setResizeMode(QListView::Adjust);
    extensionLW->setSortingEnabled(true);
    extensionLW->setWrapping(true);

    static constexpr const char *defaultVideoExtensions[] = {"mkv", "mp4", "mpg", "mpeg", "asf", "wmv", "ogv", "ogm", "webm", "3gp", "dv", "mts", "m2t", "m2ts", "ts", "m4v", "vob", "qt", "mov", "flv", "avi", "divx", "rmvb", "rm", "bik"};
    static constexpr const char *defaultAudioExtensions[] = {"ogg", "mp3", "m4a", "wma", "aac", "ac3", "amr", "wav", "flac", "alac", "ape", "wv", "wvp", "mp2", "aiff", "aif", "mus", "cue", "opus"};
    static constexpr size_t defaultVideoCount = sizeof defaultVideoExtensions / sizeof *defaultVideoExtensions;
    static constexpr size_t defaultAudioCount = sizeof defaultAudioExtensions / sizeof *defaultAudioExtensions;

    for (const QString &extension : EnumExtensionKeys())
        addExtension(extension.right(extension.length() - 1), true);
    for (size_t s = 0; s < defaultAudioCount; ++s)
        addExtension(defaultAudioExtensions[s], false);
    for (size_t s = 0; s < defaultVideoCount; ++s)
        addExtension(defaultVideoExtensions[s], false);
    for (Module *module : QMPlay2Core.getPluginsInstance())
            for (const Module::Info &mod : module->getModulesInfo())
                if (mod.type == Module::PLAYLIST || mod.type == Module::DEMUXER)
                    for (const QString &extension : mod.extensions)
                        addExtension(extension, false, mod.type == Module::PLAYLIST);

    addDirB = new QCheckBox(tr("Add entry to the directories context menu"));
    addDirB->setChecked(sets().getBool("Dirs"));

    addDrvB = new QCheckBox(tr("Add entry to the drives context menu"));
    addDrvB->setChecked(sets().getBool("Drvs"));

    audioCDB = new QCheckBox(tr("Set as default AudioCD player"));
    audioCDB->setChecked(sets().getBool("AudioCD"));

    QVBoxLayout *aLayout = new QVBoxLayout(associateB);
    aLayout->addWidget(selectAllB);
    aLayout->addWidget(extensionLW);
    aLayout->addWidget(addDirB);
    aLayout->addWidget(addDrvB);
    aLayout->addWidget(audioCDB);

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addWidget(associateB);
    layout->setContentsMargins(2, 2, 2, 2);

    const auto markRegistryDirty = [this] {
        m_registryDirty = true;
    };
    connect(associateB, &QGroupBox::toggled, this, markRegistryDirty);
    connect(addDirB, &QCheckBox::toggled, this, markRegistryDirty);
    connect(addDrvB, &QCheckBox::toggled, this, markRegistryDirty);
    connect(audioCDB, &QCheckBox::toggled, this, markRegistryDirty);
    connect(extensionLW, &QListWidget::itemChanged, this, markRegistryDirty);
}

bool ModuleSettingsWidget::saveSettings()
{
    bool changed = false;
    if (m_registryDirty)
    {
        RemoveQMPlay2Keys();
        if (associateB->isChecked())
        {
            const QString QMPlay2Path = QCoreApplication::applicationFilePath().replace('/', '\\');
            CreateQMPlay2Key("QMPlay2", QMPlay2Path, 1, tr("Enqueue in QMPlay2"));
            CreateQMPlay2Key("QMPlay2Playlist", QMPlay2Path, 2, tr("Enqueue in QMPlay2"));
            if (addDirB->isChecked())
                CreateShellContextMenu(DIRECTORY, QMPlay2Path, tr("Play in QMPlay2"));
            if (addDrvB->isChecked())
                CreateShellContextMenu(DRIVE, QMPlay2Path, tr("Play in QMPlay2"));
            if (audioCDB->isChecked())
                AddStringToReg("AudioCD\\shell\\play\\command", "\"" + QMPlay2Path + "\"" + " AudioCD://%L");
            for (int i = 0; i < extensionLW->count(); ++i)
            {
                QListWidgetItem *lWI = extensionLW->item(i);
                if (lWI->checkState() == Qt::Checked)
                    AddStringToReg("." + lWI->text(), lWI->data(Qt::UserRole).toBool() ? "QMPlay2Playlist" : "QMPlay2");
            }
        }
        m_registryDirty = false;
    }
    changed |= sets().maybeSet("Associate", associateB->isChecked());
    changed |= sets().maybeSet("Dirs", addDirB->isChecked());
    changed |= sets().maybeSet("Drvs", addDrvB->isChecked());
    changed |= sets().maybeSet("AudioCD", audioCDB->isChecked());
    return changed;
}
void ModuleSettingsWidget::addExtension(const QString &extension, const bool isChecked, const bool isPlaylist)
{
    QList<QListWidgetItem *> items = extensionLW->findItems(extension, Qt::MatchCaseSensitive);
    if (items.isEmpty())
    {
        QListWidgetItem *lWI = new QListWidgetItem(extension, extensionLW);
        lWI->setCheckState(isChecked ? Qt::Checked : Qt::Unchecked);
        lWI->setData(Qt::UserRole, isPlaylist);
    }
    else
        items[0]->setData(Qt::UserRole, isPlaylist);
}

void ModuleSettingsWidget::selectAll()
{
    ignoreCheck = true;
    for (int i = 0; i < extensionLW->count(); ++i)
        extensionLW->item(i)->setCheckState(selectAllB->isChecked() ? Qt::Checked : Qt::Unchecked);
    ignoreCheck = false;
}
void ModuleSettingsWidget::checkSelected()
{
    if (!ignoreCheck)
    {
        for (int i = 0; i < extensionLW->count(); ++i)
            if (extensionLW->item(i)->checkState() != Qt::Checked)
            {
                selectAllB->setChecked(false);
                return;
            }
        selectAllB->setChecked(true);
    }
}
