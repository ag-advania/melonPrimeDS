/*
    Copyright 2016-2026 melonDS team

    This file is part of melonDS.

    melonDS is free software: you can redistribute it and/or modify it under
    the terms of the GNU General Public License as published by the Free
    Software Foundation, either version 3 of the License, or (at your option)
    any later version.

    melonDS is distributed in the hope that it will be useful, but WITHOUT ANY
    WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
    FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.

    You should have received a copy of the GNU General Public License along
    with melonDS. If not, see http://www.gnu.org/licenses/.
*/

#include <QGroupBox>
#include <QLabel>
#include <QKeyEvent>
#include <QDebug>
#include <QTabWidget>

#include <SDL2/SDL.h>

#include "types.h"
#include "Platform.h"

#include "InputConfigDialog.h"
#include "ui_InputConfigDialog.h"
#include "MapButton.h"

#ifdef MELONPRIME_DS
#include "MelonPrimeInputConfig.h"
#include "MelonPrimeJoystickDevice.h"
#endif

using namespace melonDS;
InputConfigDialog* InputConfigDialog::currentDlg = nullptr;

const int dskeyorder[12] = {0, 1, 10, 11, 5, 4, 6, 7, 9, 8, 2, 3};
const char* dskeylabels[12] = {"A", "B", "X", "Y", "Left", "Right", "Up", "Down", "L", "R", "Select", "Start"};

InputConfigDialog::InputConfigDialog(QWidget* parent) : QDialog(parent), ui(new Ui::InputConfigDialog)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_DeleteOnClose);

    emuInstance = ((MainWindow*)parent)->getEmuInstance();

    Config::Table& instcfg = emuInstance->getLocalConfig();
    Config::Table keycfg = instcfg.GetTable("Keyboard");
    Config::Table joycfg = instcfg.GetTable("Joystick");

#ifndef MELONPRIME_DS
    // Standard DS Keypad config
    for (int i = 0; i < keypad_num; i++)
    {
        const char* btn = EmuInstance::buttonNames[dskeyorder[i]];
        keypadKeyMap[i] = keycfg.GetInt(btn);
        keypadJoyMap[i] = joycfg.GetInt(btn);
    }
#endif

    int i = 0;
#ifndef MELONPRIME_DS
    // Standard Addons (Solar, Guitar Grip)
    for (int hotkey : hk_addons)
    {
        const char* btn = EmuInstance::hotkeyNames[hotkey];
        addonsKeyMap[i] = keycfg.GetInt(btn);
        addonsJoyMap[i] = joycfg.GetInt(btn);
        i++;
    }
#endif

    i = 0;
    for (int hotkey : hk_general)
    {
        const char* btn = EmuInstance::hotkeyNames[hotkey];
        hkGeneralKeyMap[i] = keycfg.GetInt(btn);
        hkGeneralJoyMap[i] = joycfg.GetInt(btn);
        i++;
    }

#ifndef MELONPRIME_DS
    populatePage(ui->tabAddons, hk_addons_labels, addonsKeyMap, addonsJoyMap);
#endif

    populatePage(ui->tabHotkeysGeneral, hk_general_labels, hkGeneralKeyMap, hkGeneralJoyMap);

#ifdef MELONPRIME_DS
    // MelonPrimeDS {
    // Initialize MelonPrime Config Logic & UI
    // �N���X��(MelonPrimeInputConfig)�ł͂Ȃ��ϐ���(melonPrimeInputConfig)���g�p
    melonPrimeInputConfig = new MelonPrimeInputConfig(emuInstance, this);

    // �y�d�v�z�R���e�i���͕̂\�����Ȃ��悤�ɉB���i���ꂪ�Ȃ��Ɣ�����ʂ��킳��j
    melonPrimeInputConfig->hide();

    // �I���W�i���̃^�u�iDS keypad, Add-ons�j���폜����
    // ����ɂ��AInputConfigDialog.ui ���I���W�i���̂܂܂ł�MelonPrimeDS�ł͕\������Ȃ��Ȃ�܂�
    int idxInput = ui->tabWidget->indexOf(ui->tabInput);
    if (idxInput != -1) ui->tabWidget->removeTab(idxInput);

    int idxAddons = ui->tabWidget->indexOf(ui->tabAddons);
    if (idxAddons != -1) ui->tabWidget->removeTab(idxAddons);

    // Inject MelonPrime tabs into the main TabWidget
    QTabWidget* mTab = melonPrimeInputConfig->getTabWidget();
    while (mTab->count() > 0)
    {
        QWidget* page = mTab->widget(0);
        QString title = mTab->tabText(0);
        mTab->removeTab(0);
        ui->tabWidget->addTab(page, title);
    }
    // } MelonPrimeDS
#endif

    joystickID = instcfg.GetInt("JoystickID");

#ifdef MELONPRIME_DS
    const auto joysticks = MelonPrime::MelonPrimeJoystickDevice::EnumerateJoysticks();
    const int njoy = static_cast<int>(joysticks.size());
#else
    const int njoy = SDL_NumJoysticks();
#endif
    if (njoy > 0)
    {
#ifdef MELONPRIME_DS
        for (const auto& joystick : joysticks)
        {
            ui->cbxJoystick->addItem(QString::fromUtf8(joystick.name.c_str()));
        }
#else
        for (int i = 0; i < njoy; i++)
        {
            const char* name = SDL_JoystickNameForIndex(i);
            ui->cbxJoystick->addItem(QString(name));
        }
#endif
        ui->cbxJoystick->setCurrentIndex(joystickID);
    }
    else
    {
        ui->cbxJoystick->addItem("(no joysticks available)");
        ui->cbxJoystick->setEnabled(false);
    }

#ifndef MELONPRIME_DS
    setupKeypadPage();
#endif

    int inst = emuInstance->getInstanceID();
    if (inst > 0)
        ui->lblInstanceNum->setText(QString("Configuring mappings for instance %1").arg(inst + 1));
    else
        ui->lblInstanceNum->hide();
}

InputConfigDialog::~InputConfigDialog()
{
    delete ui;
}

#ifndef MELONPRIME_DS
void InputConfigDialog::setupKeypadPage()
{
    for (int i = 0; i < keypad_num; i++)
    {
        QPushButton* pushButtonKey = this->findChild<QPushButton*>(QStringLiteral("btnKey") + dskeylabels[i]);
        QPushButton* pushButtonJoy = this->findChild<QPushButton*>(QStringLiteral("btnJoy") + dskeylabels[i]);

        KeyMapButton* keyMapButtonKey = new KeyMapButton(&keypadKeyMap[i], false);
        JoyMapButton* keyMapButtonJoy = new JoyMapButton(&keypadJoyMap[i], false);

        pushButtonKey->parentWidget()->layout()->replaceWidget(pushButtonKey, keyMapButtonKey);
        pushButtonJoy->parentWidget()->layout()->replaceWidget(pushButtonJoy, keyMapButtonJoy);

        delete pushButtonKey;
        delete pushButtonJoy;

        if (ui->cbxJoystick->isEnabled())
        {
            ui->stackMapping->setCurrentIndex(1);
        }
    }
}
#endif

void InputConfigDialog::populatePage(QWidget* page,
    const std::initializer_list<const char*>& labels,
    int* keymap, int* joymap)
{
#ifndef MELONPRIME_DS
    // kind of a hack
    bool ishotkey = (page != ui->tabInput);
#else
    bool ishotkey = true;
#endif

    QHBoxLayout* main_layout = new QHBoxLayout();

    QGroupBox* group;
    QGridLayout* group_layout;

#ifdef MELONPRIME_DS
    group = new QGroupBox("Keyboard && mouse mappings:");
#else
    group = new QGroupBox("Keyboard mappings:");
#endif
    main_layout->addWidget(group);
    group_layout = new QGridLayout();
    group_layout->setSpacing(1);
    int i = 0;
    for (const char* labelStr : labels)
    {
        QLabel* label = new QLabel(QString(labelStr) + ":");
        KeyMapButton* btn = new KeyMapButton(&keymap[i], ishotkey);

        group_layout->addWidget(label, i, 0);
        group_layout->addWidget(btn, i, 1);
        i++;
    }
    group_layout->setRowStretch(labels.size(), 1);
    group->setLayout(group_layout);
    group->setMinimumWidth(275);

    group = new QGroupBox("Joystick mappings:");
    main_layout->addWidget(group);
    group_layout = new QGridLayout();
    group_layout->setSpacing(1);
    i = 0;
    for (const char* labelStr : labels)
    {
        QLabel* label = new QLabel(QString(labelStr) + ":");
        JoyMapButton* btn = new JoyMapButton(&joymap[i], ishotkey);

        group_layout->addWidget(label, i, 0);
        group_layout->addWidget(btn, i, 1);
        i++;
    }
    group_layout->setRowStretch(labels.size(), 1);
    group->setLayout(group_layout);
    group->setMinimumWidth(275);

    page->setLayout(main_layout);
}

#ifdef MELONPRIME_DS
void InputConfigDialog::accept()
{
    if (melonPrimeInputConfig && !melonPrimeInputConfig->validateAimYAxisScale())
        return;
    QDialog::accept();
}
#endif

void InputConfigDialog::on_InputConfigDialog_accepted()
{
    Config::Table& instcfg = emuInstance->getLocalConfig();
    Config::Table keycfg = instcfg.GetTable("Keyboard");
    Config::Table joycfg = instcfg.GetTable("Joystick");

#ifndef MELONPRIME_DS
    for (int i = 0; i < keypad_num; i++)
    {
        const char* btn = EmuInstance::buttonNames[dskeyorder[i]];
        keycfg.SetInt(btn, keypadKeyMap[i]);
        joycfg.SetInt(btn, keypadJoyMap[i]);
    }

    int i = 0;
    for (int hotkey : hk_addons)
    {
        const char* btn = EmuInstance::hotkeyNames[hotkey];
        keycfg.SetInt(btn, addonsKeyMap[i]);
        joycfg.SetInt(btn, addonsJoyMap[i]);
        i++;
    }
#endif

    int i = 0;
    for (int hotkey : hk_general)
    {
        const char* btn = EmuInstance::hotkeyNames[hotkey];
        keycfg.SetInt(btn, hkGeneralKeyMap[i]);
        joycfg.SetInt(btn, hkGeneralJoyMap[i]);
        i++;
    }

#ifdef MELONPRIME_DS
    // MelonPrimeDS { saveConfig
    if (melonPrimeInputConfig) {
        melonPrimeInputConfig->saveConfig();
    }
    // } MelonPrimeDS
#endif

    instcfg.SetInt("JoystickID", joystickID);
    Config::Save();

    emuInstance->inputLoadConfig();

    closeDlg();
}

void InputConfigDialog::on_InputConfigDialog_rejected()
{
    Config::Table& instcfg = emuInstance->getLocalConfig();
    emuInstance->setJoystick(instcfg.GetInt("JoystickID"));

#ifdef MELONPRIME_DS
    // Cancel must not touch stale widgets if tab pages were already torn down.
    if (melonPrimeInputConfig && ui)
        melonPrimeInputConfig->restoreVisualSnapshot();
#endif

    closeDlg();
}

#ifndef MELONPRIME_DS
void InputConfigDialog::on_btnKeyMapSwitch_clicked()
{
    ui->stackMapping->setCurrentIndex(0);
}

void InputConfigDialog::on_btnJoyMapSwitch_clicked()
{
    ui->stackMapping->setCurrentIndex(1);
}
#endif

void InputConfigDialog::on_cbxJoystick_currentIndexChanged(int id)
{
    // prevent a spurious change
    if (ui->cbxJoystick->count() < 2) return;

    joystickID = id;
    emuInstance->setJoystick(id);
}

#ifdef MELONPRIME_DS
bool InputConfigDialog::pollJoystickMapping(
    int oldMapping, const int* axesRest, int& outMapping)
{
    return emuInstance->pollJoystickMapping(oldMapping, axesRest, outMapping);
}

void InputConfigDialog::captureJoystickAxisRest(int* axesRest, int count)
{
    emuInstance->captureJoystickAxisRest(axesRest, count);
}
#else
SDL_Joystick* InputConfigDialog::getJoystick()
{
    return emuInstance->getJoystick();
}

std::shared_ptr<SDL_mutex> InputConfigDialog::getJoyMutex()
{
    return emuInstance->getJoyMutex();
}
#endif

#ifdef MELONPRIME_DS
/* MelonPrimeDS { */
void InputConfigDialog::switchTabToAddons() {
    QWidget* tab = ui->tabWidget->findChild<QWidget*>("tabAddonsMetroid");
    if (tab) ui->tabWidget->setCurrentWidget(tab);
}

void InputConfigDialog::switchTabToMetroid() {
    QWidget* tab = ui->tabWidget->findChild<QWidget*>("tabMetroid");
    if (tab) ui->tabWidget->setCurrentWidget(tab);
}

void InputConfigDialog::switchTabToMetroid2() {
    QWidget* tab = ui->tabWidget->findChild<QWidget*>("tabMetroid2");
    if (tab) ui->tabWidget->setCurrentWidget(tab);
}

void InputConfigDialog::switchTabToCustomHud() {
    QWidget* tab = ui->tabWidget->findChild<QWidget*>("tabCrosshair");
    if (tab) ui->tabWidget->setCurrentWidget(tab);
}

void InputConfigDialog::refreshAfterHudEditSave()
{
    if (melonPrimeInputConfig) {
        melonPrimeInputConfig->refreshAfterHudEditSave();
    }
    show();
}
/* } MelonPrimeDS */
#endif
