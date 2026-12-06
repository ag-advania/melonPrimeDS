/*
    Copyright 2016-2025 melonDS team
    (MelonPrime specific configuration extension)
*/

#include <QGroupBox>
#include <QLabel>
#include <QGridLayout>
#include <QTabWidget>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QDoubleValidator>
#include <QLocale>
#include <QMessageBox>
#include <limits>
#include <QLineEdit>
#include <QComboBox>
#include <QFontComboBox>
#include <QFontDialog>
#include <QFileDialog>
#include <QPushButton>
#include <QTimer>
#include <QGuiApplication>
#include <QClipboard>
#include <QFormLayout>
#include <QCheckBox>
#include <QFrame>
#include <QAbstractItemView>
#include <QScrollBar>
#include <QTextLayout>
#include <QWheelEvent>
#include "../MelonPrimeColorDialogPrefs.h"
#include "../MelonPrime.h"
#include "../EmuThread.h"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QSlider>
#include <QPainter>
#include <QPainterPath>
#include <QImageReader>
#include <QVariant>
#include <QApplication>
#include <QEvent>
#include <QWheelEvent>
#include <QAbstractSpinBox>
#include <QAbstractScrollArea>
#include <QSignalBlocker> // MELONPRIME_RESET_SENSITIVITY_SECTION_FROM_CONFIG_V17
#include <algorithm>
#include <initializer_list>
#include <memory>

#include <QVector>
#include <cmath>
#include <sstream>

#include "MelonPrimeInputConfig.h"
#include "MelonPrimeInputConfigInternal.h"
#include "ui_MelonPrimeInputConfig.h"
#include "Config.h"
#include "MelonPrimeDef.h"
#include "../MelonPrimeAimScale.h"
#include "../MelonPrimeHudGeometry.h"
#include "../MelonPrimeHudPropSchema.inc"
#include "MelonPrimeLocalization.h"
#include "toml/toml.hpp"
#ifdef MELONPRIME_CUSTOM_HUD
#include "MelonPrimeHudEdit.h"
#endif

#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
#define MELONPRIME_CHECKBOX_STATE_CHANGED_SIGNAL &QCheckBox::checkStateChanged
#else
#define MELONPRIME_CHECKBOX_STATE_CHANGED_SIGNAL QOverload<int>::of(&QCheckBox::stateChanged)
#endif

// InputConfigDialog must be fully defined before including MapButton.h.
// MapButton accesses parentDialog directly, so a forward declaration is not enough.
#include "InputConfigDialog.h" 

#include "MapButton.h"
#include "../Window.h"
#include "Platform.h"
#include "VideoSettingsDialog.h"
#if defined(__APPLE__) && defined(MELONPRIME_ENABLE_METAL) // scatter-budget-exempt: native Metal preset UI, not input dispatch
#include "../MelonPrimeMetalFeatureCheck.h"
#endif

using namespace melonDS;

namespace {
#ifdef MELONPRIME_ENABLE_DEVELOPER_FEATURES
    constexpr bool kDeveloperOnlyFeaturesEnabled = true;
#else
    constexpr bool kDeveloperOnlyFeaturesEnabled = false;
#endif

    [[nodiscard]] int ClampLowLatencyAimMode(int mode) noexcept
    {
        const int clamped = std::clamp(
            mode,
            MelonPrime::LowLatencyAimMode::Off,
            MelonPrime::LowLatencyAimMode::InstantAimFollow);
        // InstantAimFollow is retained as a legacy value for the independent
        // FPS camera-lock feature. Never reinterpret it as ImmediateSync.
        return clamped;
    }

    void SetComboCurrentData(QComboBox* combo, int value)
    {
        if (!combo)
            return;
        const int index = combo->findData(value);
        combo->setCurrentIndex(index >= 0 ? index : 0);
    }

    void ConfigureScreenSyncControlsForPlatform(
        QComboBox* combo,
        QLabel* description)
    {
#ifndef _WIN32
        if (combo) {
            if (combo->count() > 2)
                combo->removeItem(2);
            combo->setToolTip(MelonPrime::UiText::Tr(
                "Screen Sync Mode: Off = no sync call, glFinish = wait for GL commands to complete"));
        }
        if (description) {
            description->setText(MelonPrime::UiText::Tr(
                "Off: No sync (lowest latency, but the display may look choppy). glFinish: Smoother display by waiting for rendering to fully complete each frame. Automatically disabled during FastForward/SlowMo."));
        }
#else
        (void)combo;
        (void)description;
#endif
    }

#ifdef __APPLE__ // scatter-budget-exempt: video-quality preset UI gate, not input dispatch
    // macOS OpenGL does not support the compute renderer path used by the
    // High2 preset (Screen.cpp / GPU3D_Compute), so the preset button is
    // disabled to avoid selecting a renderer that can crash on this platform.
    // See melonprime_macos_compute_renderer_restriction.md for background.
    void DisableMacComputeVideoQualityButton(Ui::MelonPrimeInputConfig* ui)
    {
        if (!ui || !ui->metroidSetVideoQualityToHigh2)
            return;

        ui->metroidSetVideoQualityToHigh2->setEnabled(false);
        ui->metroidSetVideoQualityToHigh2->setToolTip(
            MelonPrime::UiText::Tr(
                "High2 / Compute render is unavailable on macOS because macOS OpenGL does not support the required compute renderer path."));
    }
#endif

}

MelonPrimeInputConfig::MelonPrimeInputConfig(EmuInstance* emu, QWidget* parent) :
    QWidget(parent),
    ui(new Ui::MelonPrimeInputConfig),
    emuInstance(emu)
{
    ui->setupUi(this);
    auto* aimScaleValidator = new QDoubleValidator(
        MelonPrime::AimScale::kMinCustom, MelonPrime::AimScale::kMaxCustom, -1,
        ui->metroidAimYAxisScaleEdit);
    QLocale aimScaleLocale = QLocale::c();
    aimScaleLocale.setNumberOptions(QLocale::RejectGroupSeparator | QLocale::OmitGroupSeparator);
    aimScaleValidator->setLocale(aimScaleLocale);
    aimScaleValidator->setNotation(QDoubleValidator::ScientificNotation);
    ui->metroidAimYAxisScaleEdit->setValidator(aimScaleValidator);
    ui->metroidAimYAxisScaleEdit->setText(QString::number(
        MelonPrime::AimScale::kEqual, 'g', std::numeric_limits<double>::max_digits10));
    connect(ui->metroidAimYAxisScaleModeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) { updateAimYAxisScaleEditor(); });
    updateAimYAxisScaleEditor();

#ifdef __APPLE__ // scatter-budget-exempt: video-quality preset UI gate, not input dispatch
    DisableMacComputeVideoQualityButton(ui);
#endif

#if defined(__APPLE__) && defined(MELONPRIME_ENABLE_METAL) // scatter-budget-exempt: native Metal preset UI, not input dispatch
    metroidSetVideoQualityToMetal = new QPushButton(ui->sectionVideo);
    metroidSetVideoQualityToMetal->setObjectName(QStringLiteral("metroidSetVideoQualityToMetal"));
    metroidSetVideoQualityToMetal->setText(QStringLiteral("Video quality: High (Mac Metal)"));
    ui->videoButtonsLayout->insertWidget(3, metroidSetVideoQualityToMetal);
    connect(
        metroidSetVideoQualityToMetal,
        &QPushButton::clicked,
        this,
        &MelonPrimeInputConfig::on_metroidSetVideoQualityToMetal_clicked);

    metroidSetVideoQualityToMetalCompute = new QPushButton(ui->sectionVideo);
    metroidSetVideoQualityToMetalCompute->setObjectName(
        QStringLiteral("metroidSetVideoQualityToMetalCompute"));
    metroidSetVideoQualityToMetalCompute->setText(
        QStringLiteral("Video quality: High (Mac Metal Compute Shader)"));
    ui->videoButtonsLayout->insertWidget(4, metroidSetVideoQualityToMetalCompute);
    connect(
        metroidSetVideoQualityToMetalCompute,
        &QPushButton::clicked,
        this,
        &MelonPrimeInputConfig::on_metroidSetVideoQualityToMetalCompute_clicked);

    const bool metalSupported = MelonPrime::Metal::SupportsRequiredBaseline();
    metroidSetVideoQualityToMetal->setEnabled(metalSupported);
    metroidSetVideoQualityToMetalCompute->setEnabled(metalSupported);
    // MELONPRIME_MAC_METAL_PRESETS_V2
#endif

    Config::Table& instcfg = emuInstance->getLocalConfig();
    Config::Table keycfg = instcfg.GetTable("Keyboard");
    Config::Table joycfg = instcfg.GetTable("Joystick");

    MelonPrime::UiText::SetMenuLanguageSelection(
        MelonPrime::UiText::NormalizeMenuLanguageConfig(
            instcfg.GetInt(MelonPrime::CfgKey::MenuLanguage)));
    setupMenuLanguageControl(instcfg);
    setupKeyBindings(instcfg, keycfg, joycfg);
    setupSensitivityAndToggles(instcfg);
    setupInputMethodSection(instcfg);
    setupSettingsOrganization();
    setupCollapsibleSections(instcfg);
    setupCustomHudWidgets(instcfg);
    setupPreviewConnections();
    setupCustomHudCode();
    MelonPrime::UiText::LocalizeWidgetTree(this);
    refreshSettingsPresentation();
#if defined(__APPLE__) && defined(MELONPRIME_ENABLE_METAL) // scatter-budget-exempt: native Metal preset UI, not input dispatch
    refreshMacMetalPresetText();
#endif
#ifdef __APPLE__ // scatter-budget-exempt: video-quality preset UI gate, not input dispatch
    DisableMacComputeVideoQualityButton(ui);
#endif
    ConfigureScreenSyncControlsForPlatform(
        ui->comboMetroidScreenSyncMode,
        ui->labelMetroidScreenSyncDesc);

    snapshotVisualConfig();

    // Must run after every widget (UI-defined and programmatic) exists so the
    // guard reaches all of them.
    installWheelScrollGuards();
    m_settingsViewport = ui->scrollSettings->viewport();
    if (m_settingsViewport)
        m_settingsViewport->installEventFilter(this);

    m_applyPreviewEnabled = true;
}

#if defined(__APPLE__) && defined(MELONPRIME_ENABLE_METAL) // scatter-budget-exempt: native Metal preset UI, not input dispatch
void MelonPrimeInputConfig::refreshMacMetalPresetText()
{
    if (!metroidSetVideoQualityToMetal || !metroidSetVideoQualityToMetalCompute)
        return;

    metroidSetVideoQualityToMetal->setText(
        MelonPrime::UiText::Tr("Video quality: High (Mac Metal)"));
    metroidSetVideoQualityToMetalCompute->setText(
        MelonPrime::UiText::Tr("Video quality: High (Mac Metal Compute Shader)"));

    const bool metalSupported = MelonPrime::Metal::SupportsRequiredBaseline();
    metroidSetVideoQualityToMetal->setEnabled(metalSupported);
    metroidSetVideoQualityToMetalCompute->setEnabled(metalSupported);

    if (!metalSupported)
    {
        const QString reason = QString::fromStdString(
            MelonPrime::Metal::CachedFeatureInfo().unavailableReason);
        metroidSetVideoQualityToMetal->setToolTip(reason);
        metroidSetVideoQualityToMetalCompute->setToolTip(reason);
        return;
    }

    const QString internalResolution =
        MelonPrime::UiText::Tr("Internal resolution:");
    const QString betterPolygons =
        MelonPrime::UiText::Tr("Improved polygon splitting");
    const QString hiresCoordinates =
        MelonPrime::UiText::Tr("Use high resolution coordinates");
    const QString enabled = MelonPrime::UiText::Tr("ON");

    const auto makeTooltip = [&](const QString& rendererName) {
        return QStringLiteral("%1\n%2 4x\n%3: %5\n%4: %5")
            .arg(rendererName)
            .arg(internalResolution)
            .arg(betterPolygons)
            .arg(hiresCoordinates)
            .arg(enabled);
    };

    metroidSetVideoQualityToMetal->setToolTip(
        makeTooltip(QStringLiteral("Metal")));
    metroidSetVideoQualityToMetalCompute->setToolTip(
        makeTooltip(QStringLiteral("Metal Compute Shader")));
}
#endif

void MelonPrimeInputConfig::installWheelScrollGuards()
{
    // Combo boxes, spin boxes and sliders default to Qt::WheelFocus, which both
    // steals focus on hover and changes their value when the wheel is turned.
    // Demote them to Qt::StrongFocus (click/tab only) and install this object as
    // an event filter so wheel scrolling over an unfocused control is forwarded
    // to the surrounding scroll area instead. QFontComboBox derives from
    // QComboBox, and QSpinBox/QDoubleSpinBox from QAbstractSpinBox, so these
    // three queries cover every wheel-sensitive settings control.
    const auto guard = [this](QWidget* w)
    {
        if (w->focusPolicy() == Qt::WheelFocus)
            w->setFocusPolicy(Qt::StrongFocus);
        w->installEventFilter(this);
    };

    for (QComboBox* w : findChildren<QComboBox*>())
        guard(w);
    for (QAbstractSpinBox* w : findChildren<QAbstractSpinBox*>())
        guard(w);
    for (QSlider* w : findChildren<QSlider*>())
        guard(w);
}

bool MelonPrimeInputConfig::eventFilter(QObject* obj, QEvent* event)
{
    // The tab pages are reparented into InputConfigDialog after this object is
    // constructed. QObject destruction can therefore deliver a final event
    // while the generated UI wrapper or the scroll area is already tearing
    // down. Never dereference either through a raw ui pointer in that window.
    if (!m_eventFilterActive || !event)
        return QWidget::eventFilter(obj, event);

    if (m_settingsViewport && obj == m_settingsViewport.data()
        && event->type() == QEvent::Resize)
    {
        refreshSettingsPresentation();
    }

    if (event->type() == QEvent::Wheel)
    {
        QWidget* w = qobject_cast<QWidget*>(obj);
        if (w && !w->hasFocus())
        {
            // The user is scrolling the page, not adjusting this control.
            // Update the enclosing area's scrollbar directly. Re-dispatching
            // the same QWheelEvent synchronously can re-enter Qt's event path
            // while the original control is still handling it.
            for (QWidget* p = w->parentWidget(); p; p = p->parentWidget())
            {
                if (auto* area = qobject_cast<QAbstractScrollArea*>(p))
                {
                    auto* wheel = static_cast<QWheelEvent*>(event);
                    QScrollBar* const bar = area->verticalScrollBar();
                    int distance = wheel->pixelDelta().y();
                    if (distance == 0) {
                        const int steps = wheel->angleDelta().y() / 120;
                        distance = steps * bar->singleStep() * 3;
                    }
                    bar->setValue(bar->value() - distance);
                    break;
                }
            }
            return true;
        }
    }
    return QWidget::eventFilter(obj, event);
}



void MelonPrimeInputConfig::setupKeyBindings(Config::Table& instcfg, Config::Table& keycfg, Config::Table& joycfg)
{
    for (int i = 0; i < kMetroidHotkeyCount; ++i)
    {
        const char* btn = EmuInstance::hotkeyNames[kMetroidHotkeys[i].id];
        addonsMetroidKeyMap[i] = keycfg.GetInt(btn);
        addonsMetroidJoyMap[i] = joycfg.GetInt(btn);
    }

    for (int i = 0; i < kMetroidHotkey2Count; ++i)
    {
        const char* btn = EmuInstance::hotkeyNames[kMetroidHotkeys2[i].id];
        addonsMetroid2KeyMap[i] = keycfg.GetInt(btn);
        addonsMetroid2JoyMap[i] = joycfg.GetInt(btn);
    }

    populatePage(ui->tabAddonsMetroid,  kMetroidHotkeys,  kMetroidHotkeyCount,  addonsMetroidKeyMap,  addonsMetroidJoyMap);
    populatePage(ui->tabAddonsMetroid2, kMetroidHotkeys2, kMetroidHotkey2Count, addonsMetroid2KeyMap, addonsMetroid2JoyMap);
}

void MelonPrimeInputConfig::setupMenuLanguageControl(Config::Table& instcfg)
{
    if (m_menuLanguageGroup)
        return;

    m_menuLanguageGroup = new QGroupBox(QStringLiteral("Language"), ui->scrollSettingsContents);
    m_menuLanguageGroup->setObjectName(QStringLiteral("groupMetroidMenuLanguage"));
    auto* layout = new QHBoxLayout(m_menuLanguageGroup);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(6);

    m_lblMenuLanguage = new QLabel(QStringLiteral("Menu Language"), m_menuLanguageGroup);
    m_comboMenuLanguage = new QComboBox(m_menuLanguageGroup);
    m_comboMenuLanguage->setObjectName(QStringLiteral("comboMetroidMenuLanguage"));
    m_comboMenuLanguage->setSizeAdjustPolicy(
        QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_comboMenuLanguage->setMinimumContentsLength(22);
    m_comboMenuLanguage->setMinimumWidth(260);
    m_comboMenuLanguage->setMaximumWidth(420);
    m_comboMenuLanguage->view()->setMinimumWidth(260);
    m_comboMenuLanguage->view()->setMaximumWidth(420);
    m_comboMenuLanguage->view()->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    const MelonPrime::UiText::MenuLangId systemLang = MelonPrime::UiText::DetectSystemMenuLanguage();
    const QString systemLabel = MelonPrime::UiText::MenuLanguageDisplayName(systemLang);
    m_comboMenuLanguage->addItem(
        QStringLiteral("System default (%1)").arg(systemLabel),
        MelonPrime::UiText::kMenuLanguageSystemDefault);
    m_comboMenuLanguage->insertSeparator(1);

    for (MelonPrime::UiText::MenuLangId lang : MelonPrime::UiText::AllSelectableMenuLanguages())
    {
        m_comboMenuLanguage->addItem(
            MelonPrime::UiText::MenuLanguageDisplayName(lang),
            static_cast<int>(lang));
    }

    SetComboCurrentData(
        m_comboMenuLanguage,
        MelonPrime::UiText::NormalizeMenuLanguageConfig(
            instcfg.GetInt(MelonPrime::CfgKey::MenuLanguage)));

    layout->addWidget(m_lblMenuLanguage);
    layout->addWidget(m_comboMenuLanguage);
    layout->addStretch(1);

    ui->metroidVLayout->insertWidget(0, m_menuLanguageGroup);

    connect(
        m_comboMenuLanguage,
        QOverload<int>::of(&QComboBox::currentIndexChanged),
        this,
        [this](int) {
            MelonPrime::UiText::SetMenuLanguageSelection(
                m_comboMenuLanguage->currentData().toInt());
            MelonPrime::UiText::LocalizeWidgetTree(this);
            refreshSettingsPresentation();
#if defined(__APPLE__) && defined(MELONPRIME_ENABLE_METAL) // scatter-budget-exempt: native Metal preset UI, not input dispatch
            refreshMacMetalPresetText();
#endif
            if (InputConfigDialog::currentDlg)
                MelonPrime::UiText::LocalizeMelonDsDialog(InputConfigDialog::currentDlg);
            if (auto* mw = qobject_cast<MainWindow*>(window()); mw && mw->panel)
                mw->panel->reloadNoRomSplashLocalization();
        });
}

// Non-HUD settings binding table (Phase 5b)
// Single source of truth for simple settings: load and save both iterate
// the same rows. CheckBoolInverted is the explicit negative-UI/positive-key
// transform; all other rows are plain mirrors. More complex transforms, gates,
// migrations and coupled saves stay outside the table. // MELONPRIME_DISABLE_CHECKBOX_SEMANTICS_V15
//
// Order is IDENTICAL to the original setupSensitivityAndToggles load order so
// the segmented load below reproduces the exact sequence of widget loads
// (slot side-effects and parent/child enable wiring are observable). The named
// segment-boundary constants index this table.
void MelonPrimeInputConfig::buildSettingBindings()
{
    using K = SettingKind;
    namespace C = MelonPrime::CfgKey;
    m_settingBindings = {
        // Segment 1: sensitivities + toggles, up to (not incl.) the dynamic
        // Low-Latency Aim Mode combo block.
        { C::MphSens,        K::DoubleSpinDouble, ui->metroidMphSensitvitySpinBox },     // 0
        { C::AimSens,        K::SpinInt,          ui->metroidAimSensitvitySpinBox },     // 1
        { C::AimYScale,      K::AimYAxisScale,   ui->metroidAimYAxisScaleModeCombo },   // 2
        { C::AimAdjust,      K::DoubleSpinDouble, ui->metroidAimAdjustSpinBox },         // 3
        { C::SnapTap,        K::CheckBool,        ui->cbMetroidEnableSnapTap },          // 4
        { C::DataUnlock,     K::CheckBool,        ui->cbMetroidUnlockAll },              // 5
        { C::Headphone,      K::CheckBool,        ui->cbMetroidApplyHeadphone },         // 6
        { C::UseFwName,      K::CheckBool,        ui->cbMetroidUseFirmwareName },        // 7
        { C::HunterApply,    K::CheckBool,        ui->cbMetroidApplyHunter },            // 8
        { C::HunterSel,      K::ComboIndexInt,    ui->comboMetroidSelectedHunter },      // 9
        { C::LicColorApply,  K::CheckBool,        ui->cbMetroidApplyColor },             // 10
        { C::LicColorSel,    K::ComboIndexInt,    ui->comboMetroidSelectedColor },       // 11
        { C::SfxVolApply,    K::CheckBool,        ui->cbMetroidApplySfxVolume },         // 12
        { C::SfxVol,         K::SpinInt,          ui->spinMetroidVolumeSFX },            // 13
        { C::MusicVolApply,  K::CheckBool,        ui->cbMetroidApplyMusicVolume },       // 14
        { C::MusicVol,       K::SpinInt,          ui->spinMetroidVolumeMusic },          // 15
        { C::Joy2Key,        K::CheckBool,        ui->cbMetroidApplyJoy2KeySupport },    // 16
        { C::StylusMode,     K::CheckBool,        ui->cbMetroidEnableStylusMode },       // 17
        { C::DisableMphAimSmoothing, K::CheckBool, ui->cbMetroidDisableMphAimSmoothing }, // 18
        { C::AimAccumulator, K::CheckBool,        ui->cbMetroidEnableAimAccumulator },   // 19
        { C::ZoomAimScaleEnable, K::CheckBool,    m_cbMetroidZoomAimScaleEnable },       // 20
        { C::ZoomAimScalePct, K::SpinInt,         m_spinMetroidZoomAimScalePct },         // 21
        // Segment 2: Screen Sync Mode (after the native-hook block).
        { C::ScreenSyncMode, K::ComboIndexInt,    ui->comboMetroidScreenSyncMode },      // 22
        // Segment 3a: bug fixes (before the developer-only tooltip block).
        { C::WifiBitset,     K::CheckBool,        ui->cbMetroidFixWifiBitset },          // 23
        { C::FixShadowFreeze, K::CheckBool,       ui->cbMetroidFixShadowFreeze },        // 24
        { C::FixNoxusBladePersistence, K::CheckBool, ui->cbMetroidFixNoxusBladePersistence }, // 25
        // Segment 3b: more bug fixes + game features (before the
        // ExpandStageMatrixExtra enable line). ExpandStageMatrix MUST precede
        // ExpandStageMatrixExtra so its slot doesn't clobber the loaded Extra.
        { C::UseFirmwareLanguage, K::CheckBool,   ui->cbMetroidUseFirmwareLanguage },    // 26
        { C::ShowHeadshotOnline, K::CheckBool,    ui->cbMetroidShowHeadshotOnline },     // 27
        { C::ShowEnemyHpMeterOnline, K::CheckBool, ui->cbMetroidShowEnemyHpMeterOnline }, // 28
        { C::ExpandStageMatrix, K::CheckBool,     ui->cbMetroidExpandStageMatrix },      // 29
        { C::ExpandStageMatrixExtra, K::CheckBool, ui->cbMetroidExpandStageMatrixExtra }, // 30
        // Segment 3c: double-damage pair (before the parent/child sync wiring).
        { C::DisableDoubleDamageMultiplier, K::CheckBool, ui->cbMetroidDisableDoubleDamageMultiplier }, // 31
        { C::DamageNotifyPurple, K::CheckBool,    ui->cbMetroidDamageNotifyPurple },     // 32
        // Segment 3d: pickup toggles (before the pickup parent/child wiring).
        { C::PowerUpPickupNoEffectPowerUps, K::CheckBool, ui->cbMetroidDisablePickupPowerUps }, // 33
        { C::PowerUpPickupNoEffectDoubleDamage, K::CheckBool, ui->cbMetroidDisablePickupDoubleDamage }, // 34
        { C::PowerUpPickupNoEffectCloak, K::CheckBool, ui->cbMetroidDisablePickupCloak }, // 35
        { C::PowerUpPickupNoEffectDeathalt, K::CheckBool, ui->cbMetroidDisablePickupDeathalt }, // 36
        // Segment 3e: in-game scaling.
        { C::InGameAspectRatio, K::CheckBool,     ui->cbMetroidInGameAspectRatio },      // 37
        { C::InGameAspectRatioMode, K::ComboIndexInt, ui->comboMetroidInGameAspectRatioMode }, // 38
        // Segment 3f: Low HP warning (before updateLowHpWarningControls).
        { C::LowHpWarningMode,   K::ComboIndexInt, ui->comboMetroidLowHpWarningMode },   // 39
        { C::LowHpWarningFixed,  K::SpinInt,       ui->spinMetroidLowHpWarningFixed },   // 40
        { C::LowHpWarningLow,    K::SpinInt,       ui->spinMetroidLowHpWarningLow },     // 41
        { C::LowHpWarningMedium, K::SpinInt,       ui->spinMetroidLowHpWarningMedium },  // 42
        { C::LowHpWarningHigh,   K::SpinInt,       ui->spinMetroidLowHpWarningHigh },    // 43
        { C::LowHpWarningAutoBase, K::SpinInt,     ui->spinMetroidLowHpWarningAutoBase }, // 44
        // V11: direct required movement remains in the symmetric load/save path.
        // The existing widget/member names are retained to avoid needless UI ABI churn.
        // Appended position preserves all historical binding indices and load order.
        { C::MorphBoostSwipeDistance, K::SpinInt, m_spinMetroidMorphBoostMouseSensitivity }, // 45
        { C::MorphBoostSwipeEnabled, K::CheckBoolInverted, m_cbMetroidDisableMorphBoostSwipe }, // 46 MELONPRIME_DISABLE_CHECKBOX_SEMANTICS_V15
        { C::MorphBoostCustomRawThreshold, K::CheckBool, m_cbMetroidMorphBoostCustomRawThreshold }, // 47
        // Appended so every historical binding index stays put. This checkbox has no
        // slots and nothing cross-reads it, so its load position is not observable; it
        // is loaded with the other bug fixes in segment 3a.
        { C::WifiReconnect,  K::CheckBool,        ui->cbMetroidFixWifiReconnect },       // 48
        // GUI-only touch routing has no load-time side effects. Keep it appended so
        // every historical binding index and observable load order remains stable.
        { C::TopScreenTouch, K::CheckBool,        ui->cbMetroidEnableTopScreenTouch },   // 49
        // Battle in-match touch-screen HUD hit-test patch. Registry-applied at
        // battle runtime / config reload, so this row only mirrors the checkbox.
        { C::TouchScreenAimOnly, K::CheckBool,    ui->cbMetroidEnableTouchScreenAimOnly }, // 50
        // GUI-only cursor presentation; reconciled by the panel, no load-time side effects.
        { C::StylusHideCursorInGame, K::CheckBool, ui->cbMetroidEnableStylusHideCursorInGame }, // 51
        { C::StylusConfineCursorToTopScreen, K::CheckBool, ui->cbMetroidEnableStylusConfineCursorToTopScreen }, // 52
        { C::StylusHoldCursorAtCenterWhenNotClicking, K::CheckBool, ui->cbMetroidEnableStylusHoldCursorAtCenterWhenNotClicking }, // 53
        // Sub-option of TouchScreenAimOnly. Appended so every historical binding
        // index stays stable; only the tail load range grows.
        { C::TouchScreenAimOnlySuspendForTransform, K::CheckBool,
          ui->cbMetroidEnableTouchScreenAimOnlySuspendForTransform }, // 54
        // Direct relative aim remains a Stylus Mode sub-option. Appended so
        // every historical binding index and its observable load order stay put.
        { C::StylusDirectAimWhileTouching, K::CheckBool,
          ui->cbMetroidEnableStylusDirectAimWhileTouching }, // 55
        // Opt-in pen/tablet ingress for the direct-aim sub-mode. GUI-only:
        // the panel and the frame projection read it from the runtime config
        // snapshot, so this row has no load-time side effects either.
        { C::StylusDirectAimAllowTabletInput, K::CheckBool,
          ui->cbMetroidEnableStylusDirectAimAllowTabletInput }, // 56
    };
}

void MelonPrimeInputConfig::loadBindingsRange(Config::Table& instcfg, int begin, int end)
{
    for (int i = begin; i < end; ++i) {
        const SettingBinding& b = m_settingBindings[i];
        switch (b.kind) {
        case SettingKind::CheckBool:
            static_cast<QCheckBox*>(b.widget)->setChecked(instcfg.GetBool(b.key));
            break;
        case SettingKind::CheckBoolInverted:
            static_cast<QCheckBox*>(b.widget)->setChecked(!instcfg.GetBool(b.key));
            break; // MELONPRIME_DISABLE_CHECKBOX_SEMANTICS_V15
        case SettingKind::ComboIndexInt:
        {
            auto* combo = static_cast<QComboBox*>(b.widget);
            int index = instcfg.GetInt(b.key);
#ifndef _WIN32
            if (combo == ui->comboMetroidScreenSyncMode && index == 2)
                index = 0;
#endif
            combo->setCurrentIndex((index >= 0 && index < combo->count()) ? index : 0);
            break;
        }
        case SettingKind::SpinInt:
            static_cast<QSpinBox*>(b.widget)->setValue(instcfg.GetInt(b.key));
            break;
        case SettingKind::DoubleSpinDouble:
            static_cast<QDoubleSpinBox*>(b.widget)->setValue(instcfg.GetDouble(b.key));
            break;
        case SettingKind::AimYAxisScale:
            loadAimYAxisScale(instcfg);
            break;
        }
    }
}

void MelonPrimeInputConfig::saveBindings(Config::Table& instcfg)
{
    for (const SettingBinding& b : m_settingBindings) {
        switch (b.kind) {
        case SettingKind::CheckBool:
            instcfg.SetBool(b.key,
                static_cast<QCheckBox*>(b.widget)->checkState() == Qt::Checked);
            break;
        case SettingKind::CheckBoolInverted:
            instcfg.SetBool(b.key,
                static_cast<QCheckBox*>(b.widget)->checkState() != Qt::Checked);
            break; // MELONPRIME_DISABLE_CHECKBOX_SEMANTICS_V15
        case SettingKind::ComboIndexInt:
            instcfg.SetInt(b.key, static_cast<QComboBox*>(b.widget)->currentIndex());
            break;
        case SettingKind::SpinInt:
            instcfg.SetInt(b.key, static_cast<QSpinBox*>(b.widget)->value());
            break;
        case SettingKind::DoubleSpinDouble:
            instcfg.SetDouble(b.key, static_cast<QDoubleSpinBox*>(b.widget)->value());
            break;
        case SettingKind::AimYAxisScale:
            saveAimYAxisScale(instcfg);
            break;
        }
    }
}

void MelonPrimeInputConfig::loadAimYAxisScale(Config::Table& instcfg)
{
    using namespace MelonPrime;
    const double stored = instcfg.GetDouble(CfgKey::AimYScale);
    const int savedMode = instcfg.HasKey(CfgKey::AimYScaleMode)
        ? instcfg.GetInt(CfgKey::AimYScaleMode) : -1;
    const auto mode = AimScale::ResolveMode(savedMode, stored);
    const double value = AimScale::ResolveScale(mode, stored);
    const QSignalBlocker blocker(ui->metroidAimYAxisScaleModeCombo);
    ui->metroidAimYAxisScaleModeCombo->setCurrentIndex(static_cast<int>(mode));
    ui->metroidAimYAxisScaleEdit->setText(QString::number(
        value, 'g', std::numeric_limits<double>::max_digits10));
    updateAimYAxisScaleEditor();
}

void MelonPrimeInputConfig::updateAimYAxisScaleEditor()
{
    const bool custom = ui->metroidAimYAxisScaleModeCombo->currentIndex()
        == static_cast<int>(MelonPrime::AimScale::Mode::Custom);
    ui->metroidAimYAxisScaleEdit->setVisible(custom);
}

bool MelonPrimeInputConfig::validateAimYAxisScale()
{
    if (ui->metroidAimYAxisScaleModeCombo->currentIndex()
        != static_cast<int>(MelonPrime::AimScale::Mode::Custom))
        return true;
    bool ok = false;
    const double value = QLocale::c().toDouble(ui->metroidAimYAxisScaleEdit->text(), &ok);
    if (ok && ui->metroidAimYAxisScaleEdit->hasAcceptableInput()
        && MelonPrime::AimScale::ValidCustom(value))
        return true;
    QMessageBox::warning(this, ui->metroidAimYAxisScaleLabel->text(),
        QStringLiteral("0.000001 ≤ Y ≤ 2"));
    ui->metroidAimYAxisScaleEdit->setFocus();
    return false;
}

void MelonPrimeInputConfig::saveAimYAxisScale(Config::Table& instcfg)
{
    using namespace MelonPrime;
    const auto mode = static_cast<AimScale::Mode>(ui->metroidAimYAxisScaleModeCombo->currentIndex());
    bool ok = false;
    const double custom = QLocale::c().toDouble(ui->metroidAimYAxisScaleEdit->text(), &ok);
    if (mode == AimScale::Mode::Custom && (!ok || !AimScale::ValidCustom(custom)))
        return; // Defensive; dialog accept validates before any settings are saved.
    instcfg.SetInt(CfgKey::AimYScaleMode, static_cast<int>(mode));
    instcfg.SetDouble(CfgKey::AimYScale, AimScale::ResolveScale(mode, custom));
}

void MelonPrimeInputConfig::setupSensitivityAndToggles(Config::Table& instcfg)
{
    if (!m_cbMetroidZoomAimScaleEnable) {
        m_cbMetroidZoomAimScaleEnable = new QCheckBox(
            QStringLiteral("Scale aim sensitivity while zoomed"),
            ui->sectionSensitivity);
        m_cbMetroidZoomAimScaleEnable->setObjectName(
            QStringLiteral("cbMetroidZoomAimScaleEnable"));

        m_spinMetroidZoomAimScalePct = new QSpinBox(ui->sectionSensitivity);
        m_spinMetroidZoomAimScalePct->setObjectName(
            QStringLiteral("spinMetroidZoomAimScalePct"));
        m_spinMetroidZoomAimScalePct->setRange(10, 300);
        m_spinMetroidZoomAimScalePct->setSingleStep(1);
        m_spinMetroidZoomAimScalePct->setSuffix(QStringLiteral("%"));

        m_lblMetroidZoomAimScalePct = new QLabel(
            QStringLiteral("Zoom Aim Scale %"),
            ui->sectionSensitivity);
        m_lblMetroidZoomAimScalePct->setObjectName(
            QStringLiteral("lblMetroidZoomAimScalePct"));
        m_lblMetroidZoomAimScalePct->setBuddy(m_spinMetroidZoomAimScalePct);

        m_lblMetroidZoomAimScaleDesc = new QLabel(
            QStringLiteral(
                "Applies only while the game's native zoom state is active. "
                "100% keeps normal mouse sensitivity; lower values slow down zoom aiming and higher values speed it up."),
            ui->sectionSensitivity);
        m_lblMetroidZoomAimScaleDesc->setObjectName(
            QStringLiteral("lblMetroidZoomAimScaleDesc"));
        m_lblMetroidZoomAimScaleDesc->setWordWrap(true);
        m_lblMetroidZoomAimScaleDesc->setStyleSheet(QStringLiteral("QLabel { margin-left: 20px; }"));

        if (auto* form = qobject_cast<QFormLayout*>(ui->sectionSensitivity->layout())) {
            form->insertRow(14, m_cbMetroidZoomAimScaleEnable);
            form->insertRow(15, m_lblMetroidZoomAimScalePct, m_spinMetroidZoomAimScalePct);
            form->insertRow(16, m_lblMetroidZoomAimScaleDesc);
        }

        connect(
            m_cbMetroidZoomAimScaleEnable,
            &QCheckBox::toggled,
            this,
            [this](bool) {
                updateAimControlsForStylusMode(ui->cbMetroidEnableStylusMode->isChecked());
            });
    }

    if (!m_cbMetroidDisableMorphBoostSwipe) {
        m_cbMetroidDisableMorphBoostSwipe = new QCheckBox(
            QStringLiteral("Disable Morph Ball Swipe Boost"),
            ui->sectionSensitivity);
        m_cbMetroidDisableMorphBoostSwipe->setObjectName(
            QStringLiteral("cbMetroidDisableMorphBoostSwipe"));

        m_lblMetroidDisableMorphBoostSwipeDesc = new QLabel(
            QStringLiteral(
                "Mouse mode only. Check this to disable mouse swipe boost. "
                "Right-click R boost, the Shift auto-cycle, and Stylus Mode are unchanged."),
            ui->sectionSensitivity);
        m_lblMetroidDisableMorphBoostSwipeDesc->setObjectName(
            QStringLiteral("lblMetroidDisableMorphBoostSwipeDesc"));
        m_lblMetroidDisableMorphBoostSwipeDesc->setWordWrap(true);
        m_lblMetroidDisableMorphBoostSwipeDesc->setStyleSheet(
            QStringLiteral("QLabel { margin-left: 20px; }"));

        m_cbMetroidMorphBoostCustomRawThreshold = new QCheckBox(
            QStringLiteral("Use Custom Raw Mouse Movement Threshold for Morph Ball Boost"),
            ui->sectionSensitivity);
        m_cbMetroidMorphBoostCustomRawThreshold->setObjectName(
            QStringLiteral("cbMetroidMorphBoostCustomRawThreshold"));

        m_lblMetroidMorphBoostCustomRawThresholdDesc = new QLabel(
            QStringLiteral(
                "Off uses only the game's internal swipe amount. On requires the current frame's raw mouse movement "
                "to reach the value below and uses that same vector for the native swipe pulse."),
            ui->sectionSensitivity);
        m_lblMetroidMorphBoostCustomRawThresholdDesc->setObjectName(
            QStringLiteral("lblMetroidMorphBoostCustomRawThresholdDesc"));
        m_lblMetroidMorphBoostCustomRawThresholdDesc->setWordWrap(true);
        m_lblMetroidMorphBoostCustomRawThresholdDesc->setStyleSheet(
            QStringLiteral("QLabel { margin-left: 20px; }"));

        m_spinMetroidMorphBoostMouseSensitivity = new QSpinBox(ui->sectionSensitivity);
        m_spinMetroidMorphBoostMouseSensitivity->setObjectName(
            QStringLiteral("spinMetroidMorphBoostMouseSensitivity"));
        m_spinMetroidMorphBoostMouseSensitivity->setRange(1, 46339); // MELONPRIME_DISABLE_CHECKBOX_SEMANTICS_V15
        m_spinMetroidMorphBoostMouseSensitivity->setSingleStep(1);

        m_lblMetroidMorphBoostMouseSensitivity = new QLabel(
            QStringLiteral("Morph Ball Boost Required Mouse Movement"),
            ui->sectionSensitivity);
        m_lblMetroidMorphBoostMouseSensitivity->setObjectName(
            QStringLiteral("lblMetroidMorphBoostMouseSensitivity"));
        m_lblMetroidMorphBoostMouseSensitivity->setBuddy(
            m_spinMetroidMorphBoostMouseSensitivity);

        m_lblMetroidMorphBoostMouseSensitivityDesc = new QLabel(
            QStringLiteral(
                "Mouse mode only. Range 1–46339; the MelonPrime default is 90. "
                "Smaller values trigger more easily; larger values require more movement. "
                "This raw-input value is used only with the custom threshold and is not MPH's native swipe threshold."),
            ui->sectionSensitivity);
        m_lblMetroidMorphBoostMouseSensitivityDesc->setObjectName(
            QStringLiteral("lblMetroidMorphBoostMouseSensitivityDesc"));
        m_lblMetroidMorphBoostMouseSensitivityDesc->setWordWrap(true);
        m_lblMetroidMorphBoostMouseSensitivityDesc->setStyleSheet(
            QStringLiteral("QLabel { margin-left: 20px; }"));

        if (auto* form = qobject_cast<QFormLayout*>(ui->sectionSensitivity->layout())) {
            // MELONPRIME_MORPH_SETTINGS_BELOW_SUBPIXEL_V16
            // Dynamic rows (for example Zoom Aim Scale) may shift the original
            // .ui row numbers. Anchor this group to the actual sub-pixel
            // accumulator widget instead of relying on a fragile fixed index.
            int subpixelRow = -1;
            QFormLayout::ItemRole subpixelRole = QFormLayout::SpanningRole;
            form->getWidgetPosition(
                ui->cbMetroidEnableAimAccumulator,
                &subpixelRow,
                &subpixelRole);
            if (subpixelRow < 0) {
                qWarning("Morph Boost settings: Aim Sub-pixel Accumulator row was not found");
            }
            else {
                int morphRow = subpixelRow + 1;
                form->insertRow(morphRow++, m_cbMetroidDisableMorphBoostSwipe);
                form->insertRow(morphRow++, m_lblMetroidDisableMorphBoostSwipeDesc);
                form->insertRow(morphRow++, m_cbMetroidMorphBoostCustomRawThreshold);
                form->insertRow(morphRow++, m_lblMetroidMorphBoostCustomRawThresholdDesc);
                form->insertRow(morphRow++,
                    m_lblMetroidMorphBoostMouseSensitivity,
                    m_spinMetroidMorphBoostMouseSensitivity);
                form->insertRow(morphRow++, m_lblMetroidMorphBoostMouseSensitivityDesc);
            }
        }

        const auto updateMorphBoostControls = [this]() {
            const bool swipeEnabled = !m_cbMetroidDisableMorphBoostSwipe->isChecked();
            m_cbMetroidMorphBoostCustomRawThreshold->setEnabled(swipeEnabled);
            m_lblMetroidMorphBoostCustomRawThresholdDesc->setEnabled(swipeEnabled);
            const bool customEnabled = swipeEnabled
                && m_cbMetroidMorphBoostCustomRawThreshold->isChecked();
            m_lblMetroidMorphBoostMouseSensitivity->setEnabled(customEnabled);
            m_spinMetroidMorphBoostMouseSensitivity->setEnabled(customEnabled);
            m_lblMetroidMorphBoostMouseSensitivityDesc->setEnabled(customEnabled);
        };
        connect(m_cbMetroidDisableMorphBoostSwipe, &QCheckBox::toggled,
            this, [updateMorphBoostControls](bool) { updateMorphBoostControls(); });
        connect(m_cbMetroidMorphBoostCustomRawThreshold, &QCheckBox::toggled,
            this, [updateMorphBoostControls](bool) { updateMorphBoostControls(); });
        updateMorphBoostControls();
    }

    buildSettingBindings();
    // V15 appended bindings 45..47: distance, inverted disable parent, custom mode.
    // Mouse-wheel weapon cycling is now Next/Previous Weapon (Secondary) bindings.
    loadBindingsRange(instcfg, 45, 48); // MELONPRIME_DISABLE_CHECKBOX_SEMANTICS_V15
    loadBindingsRange(instcfg, 49, 57); // top-screen touch, touch-screen aim-only (+ sub-options), stylus cursor/direct-aim options (+ tablet ingress)
    if (!instcfg.HasKey(MelonPrime::CfgKey::MorphBoostSwipeEnabled)
        && instcfg.GetInt(MelonPrime::CfgKey::MorphBoostSwipeDistance) <= 0) {
        m_cbMetroidDisableMorphBoostSwipe->setChecked(true);
        m_spinMetroidMorphBoostMouseSensitivity->setValue(90);
    }
    const bool morphSwipeEnabled = !m_cbMetroidDisableMorphBoostSwipe->isChecked();
    m_cbMetroidMorphBoostCustomRawThreshold->setEnabled(morphSwipeEnabled);
    m_lblMetroidMorphBoostCustomRawThresholdDesc->setEnabled(morphSwipeEnabled);
    const bool morphCustomEnabled = morphSwipeEnabled
        && m_cbMetroidMorphBoostCustomRawThreshold->isChecked();
    m_lblMetroidMorphBoostMouseSensitivity->setEnabled(morphCustomEnabled);
    m_spinMetroidMorphBoostMouseSensitivity->setEnabled(morphCustomEnabled);
    m_lblMetroidMorphBoostMouseSensitivityDesc->setEnabled(morphCustomEnabled);

    // Segment 1 [0,22): sensitivities + toggles, up to the dynamic
    // Low-Latency Aim Mode combo block. (setChecked on stylus/smoothing fires
    // slots that cross-read each other; order is preserved by the table order.)
    loadBindingsRange(instcfg, 0, 22);
    if (!m_comboMetroidLowLatencyAimMode) {
        m_comboMetroidLowLatencyAimMode = new QComboBox(ui->sectionSensitivity);
        m_comboMetroidLowLatencyAimMode->addItem(
            QStringLiteral("MPH native"),
            MelonPrime::LowLatencyAimMode::Off);
        m_comboMetroidLowLatencyAimMode->addItem(
            QStringLiteral("Immediate Sync"),
            MelonPrime::LowLatencyAimMode::ImmediateSync);
        m_comboMetroidLowLatencyAimMode->addItem(
            QStringLiteral("MoonLike Aim"),
            MelonPrime::LowLatencyAimMode::MoonLikeAim);
        m_comboMetroidLowLatencyAimMode->setToolTip(
            QStringLiteral("Controls how the game's current aim direction follows the target aim direction."));
        int lowLatencyAimMode = ClampLowLatencyAimMode(
            instcfg.GetInt(MelonPrime::CfgKey::LowLatencyAimMode));
        // Legacy key migration. Keep until the first post-V3 release gives
        // old configs a save cycle; see the Phase 4 migration ledger.
        // Do not add new reads.
        SetComboCurrentData(m_comboMetroidLowLatencyAimMode, lowLatencyAimMode);

        m_lblMetroidLowLatencyAimMode = new QLabel(QStringLiteral("Aim Follow Mode"), ui->sectionSensitivity);
        m_lblMetroidLowLatencyAimMode->setToolTip(m_comboMetroidLowLatencyAimMode->toolTip());
        QString lowLatencyAimDesc = QStringLiteral(
            "MPH native keeps the game's own aim follow. That is the recommended setting and is unrelated to aim smoothing. "
            "Immediate Sync syncs currentAim to targetAim at the ARM9 hook point. "
            "MoonLike Aim applies small aim movements immediately and limits only large aim jumps with a max-step chase. "
            "Both work on Touch and Dual control presets alike.");
        m_lblMetroidLowLatencyAimDesc = new QLabel(lowLatencyAimDesc, ui->sectionSensitivity);
        m_lblMetroidLowLatencyAimDesc->setObjectName(QStringLiteral("lblMetroidLowLatencyAimDesc"));
        m_lblMetroidLowLatencyAimDesc->setWordWrap(true);
        m_lblMetroidLowLatencyAimDesc->setStyleSheet(QStringLiteral("QLabel { margin-left: 20px; }"));

        m_cbMetroidFpsCameraLock = new QCheckBox(
            QStringLiteral("FPS Camera Lock (Instant Aim Follow)"),
            ui->sectionSensitivity);
        m_cbMetroidFpsCameraLock->setObjectName(QStringLiteral("cbMetroidFpsCameraLock"));
        m_cbMetroidFpsCameraLock->setToolTip(QStringLiteral(
            "Checked: the body always faces exactly where the gun points. "
            "Unchecked (recommended): the game's own free-aim lead is kept."));
        m_cbMetroidFpsCameraLock->setChecked(
            instcfg.GetBool(MelonPrime::CfgKey::FpsCameraLock)
            || instcfg.GetBool(MelonPrime::CfgKey::InstantAimFollow)
            || lowLatencyAimMode == MelonPrime::LowLatencyAimMode::InstantAimFollow);

        m_lblMetroidFpsCameraLockDesc = new QLabel(
            QStringLiteral(
                "Keeps the body aligned with the gun at all times, removing the "
                "game's free-aim lead of about 15 degrees. Off is recommended: that "
                "lag is deliberate design that softens sudden movement, and removing "
                "it can cause motion sickness."),
            ui->sectionSensitivity);
        m_lblMetroidFpsCameraLockDesc->setObjectName(QStringLiteral("lblMetroidFpsCameraLockDesc"));
        m_lblMetroidFpsCameraLockDesc->setWordWrap(true);
        m_lblMetroidFpsCameraLockDesc->setStyleSheet(QStringLiteral("QLabel { margin-left: 20px; }"));

        if (auto* form = qobject_cast<QFormLayout*>(ui->sectionSensitivity->layout())) {
            form->insertRow(3, m_lblMetroidLowLatencyAimMode, m_comboMetroidLowLatencyAimMode);
            form->insertRow(4, m_lblMetroidLowLatencyAimDesc);
            form->insertRow(5, m_cbMetroidFpsCameraLock);
            form->insertRow(6, m_lblMetroidFpsCameraLockDesc);
        }

        connect(
            m_comboMetroidLowLatencyAimMode,
            QOverload<int>::of(&QComboBox::currentIndexChanged),
            this,
            [this](int) {
                updateAimControlsForStylusMode(ui->cbMetroidEnableStylusMode->isChecked());
            });
    }
    const int nativeAimHookMode =
        kDeveloperOnlyFeaturesEnabled ? instcfg.GetInt(MelonPrime::CfgKey::NativeAimHookMode) : 0;
    ui->cbMetroidEnableNativeAimPostFoldWrite->setChecked(
        kDeveloperOnlyFeaturesEnabled && nativeAimHookMode == 2);
    ui->cbMetroidEnableNativeAimRegisterInjection->setChecked(
        kDeveloperOnlyFeaturesEnabled && nativeAimHookMode == 1);
    ui->cbMetroidEnableImmediateInputEdgeOverlay->setChecked(
        kDeveloperOnlyFeaturesEnabled && instcfg.GetBool(MelonPrime::CfgKey::ImmediateInputEdgeOverlay));
    ui->cbMetroidEnableDirectAltFormTransform->setChecked(instcfg.GetBool(MelonPrime::CfgKey::DirectAltFormTransform));
    connect(
        ui->cbMetroidEnableNativeAimRegisterInjection,
        MELONPRIME_CHECKBOX_STATE_CHANGED_SIGNAL,
        this,
        [this](auto state) {
            if (state == Qt::Checked && ui->cbMetroidEnableNativeAimPostFoldWrite->isChecked())
                ui->cbMetroidEnableNativeAimPostFoldWrite->setChecked(false);
            updateAimControlsForStylusMode(ui->cbMetroidEnableStylusMode->isChecked());
        });
    connect(
        ui->cbMetroidEnableNativeAimPostFoldWrite,
        MELONPRIME_CHECKBOX_STATE_CHANGED_SIGNAL,
        this,
        [this](auto state) {
            if (state == Qt::Checked && ui->cbMetroidEnableNativeAimRegisterInjection->isChecked())
                ui->cbMetroidEnableNativeAimRegisterInjection->setChecked(false);
            updateAimControlsForStylusMode(ui->cbMetroidEnableStylusMode->isChecked());
        });
    updateAimControlsForStylusMode(ui->cbMetroidEnableStylusMode->isChecked());

    // Segment 2 [22,23): Screen Sync Mode.
    loadBindingsRange(instcfg, 22, 23);
    // Clip/TopScreen stay outside the table: their save side is coupled to an
    // invalidate (old != new comparison), so they keep their original form.
    ui->cbMetroidClipCursorToBottomScreenWhenNotInGame->setChecked(instcfg.GetBool(MP_HUD_PROP_KEY_ClipCursorToBottomScreenWhenNotInGame));
    ui->cbMetroidInGameTopScreenOnly->setChecked(instcfg.GetBool(MP_HUD_PROP_KEY_InGameTopScreenOnly));

    // Segment 3a [23,26): bug fixes (before the developer-only tooltip block).
    loadBindingsRange(instcfg, 23, 26);
    // Segment 3a-tail [48,49): Wi-Fi reconnect fix, appended to the binding table
    // (see buildSettingBindings) but loaded here with the rest of the bug fixes.
    loadBindingsRange(instcfg, 48, 49);
    if constexpr (kDeveloperOnlyFeaturesEnabled) {
        ui->cbMetroidEnableNativeAimPostFoldWrite->setToolTip("Developer-only option enabled in this build.");
        ui->cbMetroidEnableNativeAimRegisterInjection->setToolTip("Developer-only option enabled in this build.");
        ui->cbMetroidEnableImmediateInputEdgeOverlay->setToolTip("Developer-only option enabled in this build.");
    }
    else {
        ui->cbMetroidEnableNativeAimPostFoldWrite->setToolTip(
            "Developer-only option. Build with MELONPRIME_ENABLE_DEVELOPER_FEATURES to enable it.");
    }
    // Segment 3b [26,31): more bug fixes + game features. ExpandStageMatrix is
    // loaded before ExpandStageMatrixExtra (table order) so its slot doesn't
    // clobber the loaded Extra value; the Extra enable line follows after.
    loadBindingsRange(instcfg, 26, 31);
    ui->cbMetroidExpandStageMatrixExtra->setEnabled(ui->cbMetroidExpandStageMatrix->isChecked());
    // Segment 3c [31,33): double-damage pair (before the parent/child wiring).
    loadBindingsRange(instcfg, 31, 33);

    // Parent-child: Damage Notify Purple requires Disable Double Damage Multiplier
    // so the purple flash never becomes a real 2x boost.
    //   parent ON  -> child enabled, user picks freely
    //   parent OFF -> child disabled and forced OFF
    //   child  ON  -> parent auto-enabled (user wants them basically together)
    //   child  OFF -> parent untouched (user might want 1x without the flash)
    auto syncDamageNotifyPurpleEnableState = [this](bool ddMultiplierOff) {
        const bool parentOn = !ddMultiplierOff;
        if (!parentOn)
            ui->cbMetroidDamageNotifyPurple->setChecked(false);
        ui->cbMetroidDamageNotifyPurple->setEnabled(parentOn);
        ui->lblMetroidDamageNotifyPurpleDesc->setEnabled(parentOn);
    };
    connect(
        ui->cbMetroidDisableDoubleDamageMultiplier,
        &QCheckBox::toggled,
        this,
        [syncDamageNotifyPurpleEnableState](bool checked) {
            syncDamageNotifyPurpleEnableState(!checked);
        });
    connect(
        ui->cbMetroidDamageNotifyPurple,
        &QCheckBox::toggled,
        this,
        [this](bool checked) {
            if (checked && !ui->cbMetroidDisableDoubleDamageMultiplier->isChecked())
                ui->cbMetroidDisableDoubleDamageMultiplier->setChecked(true);
        });
    syncDamageNotifyPurpleEnableState(
        !ui->cbMetroidDisableDoubleDamageMultiplier->isChecked());

    // Segment 3d [33,37): pickup effect toggles (before the pickup parent/child
    // wiring). The parent (PowerUps) is loaded first, matching original order.
    loadBindingsRange(instcfg, 33, 37);
    auto updatePickupPowerUpChildren = [this](bool disableAllPowerUps, bool syncChildren) {
        if (syncChildren) {
            ui->cbMetroidDisablePickupDoubleDamage->setChecked(disableAllPowerUps);
            ui->cbMetroidDisablePickupCloak->setChecked(disableAllPowerUps);
            ui->cbMetroidDisablePickupDeathalt->setChecked(disableAllPowerUps);
        }
        ui->cbMetroidDisablePickupDoubleDamage->setEnabled(!disableAllPowerUps);
        ui->cbMetroidDisablePickupCloak->setEnabled(!disableAllPowerUps);
        ui->cbMetroidDisablePickupDeathalt->setEnabled(!disableAllPowerUps);
    };
    connect(
        ui->cbMetroidDisablePickupPowerUps,
        &QCheckBox::toggled,
        this,
        [updatePickupPowerUpChildren](bool disableAllPowerUps) {
            updatePickupPowerUpChildren(disableAllPowerUps, true);
        });
    const bool disableAllPowerUps = ui->cbMetroidDisablePickupPowerUps->isChecked();
    updatePickupPowerUpChildren(disableAllPowerUps, disableAllPowerUps);

    // Segment 3e [37,39): in-game scaling.
    // Segment 3f [39,45): Low HP warning thresholds.
    // Both are contiguous with no interleaved special logic, so apply [37,45).
    loadBindingsRange(instcfg, 37, 45);
    updateLowHpWarningControls(ui->comboMetroidLowHpWarningMode->currentIndex());
}


void MelonPrimeInputConfig::setupInputMethodSection(Config::Table& instcfg)
{
    if (m_btnToggleInputMethod
        || m_sectionInputMethod
        || m_cbMetroidUseNewWeaponSwitchMethod
        || m_cbMetroidUseNewWeaponSwitchMethod2
        || m_cbMetroidUseNewBipedFireMethod
        || m_cbMetroidUseNewTransformMethod
        || m_cbMetroidUseNewTransformMethod2
        || m_cbMetroidUseNewZoomMethod2
        || m_cbMetroidUseNewZoomMethod3
        || m_cbMetroidUseStandardWeaponSwitchMethod
        || m_cbMetroidUseStandardTransformMethod
        || m_cbMetroidUseStandardZoomMethod)
    {
        return;
    }

    auto* parentLayout = qobject_cast<QVBoxLayout*>(ui->sectionInputSettings->parentWidget()->layout());
    if (!parentLayout)
        return;

    m_btnToggleInputMethod = new QPushButton(this);
    m_btnToggleInputMethod->setCheckable(true);
    m_btnToggleInputMethod->setChecked(false);
    m_btnToggleInputMethod->setFlat(true);
    m_btnToggleInputMethod->setText(QString::fromUtf8("▶ INPUT METHOD"));
    m_btnToggleInputMethod->setStyleSheet(
        "QPushButton { text-align: left; font-weight: bold; padding: 4px; } "
        "QPushButton::checked { font-weight: bold; }");

    m_sectionInputMethod = new QWidget(this);
    auto* sectionLayout = new QVBoxLayout(m_sectionInputMethod);
    auto* developerLayout = ui->vboxDeveloperOnly;
    int developerInsertIndex = developerLayout->indexOf(ui->cbMetroidEnableNativeAimRegisterInjection);
    if (developerInsertIndex < 0)
        developerInsertIndex = developerLayout->count();
    auto addDeveloperSpacing = [&developerLayout, &developerInsertIndex]() {
        developerLayout->insertSpacing(developerInsertIndex++, 6);
    };
    auto addDeveloperWidget = [&developerLayout, &developerInsertIndex](QWidget* widget) {
        developerLayout->insertWidget(developerInsertIndex++, widget);
    };
    auto moveExistingWidget = [](QWidget* widget) {
        if (!widget)
            return;
        if (QWidget* const parent = widget->parentWidget()) {
            if (QLayout* const layout = parent->layout())
                layout->removeWidget(widget);
        }
    };

    moveExistingWidget(ui->cbMetroidEnableNativeAimPostFoldWrite);
    moveExistingWidget(ui->lblMetroidNativeAimHookModeDesc);
    ui->cbMetroidEnableNativeAimPostFoldWrite->setParent(ui->sectionDeveloperOnly);
    ui->lblMetroidNativeAimHookModeDesc->setParent(ui->sectionDeveloperOnly);
    ui->cbMetroidEnableNativeAimPostFoldWrite->setEnabled(false);
    ui->lblMetroidNativeAimHookModeDesc->setEnabled(false);
    ui->lblMetroidNativeAimHookModeDesc->setText(
        "PostFold Write hooks after TouchInputProcessor and covers all AltForms including spec108=0 (Samus/Kanden/Noxus/Spire). Developer build only.");
    ui->lblMetroidNativeAimHookModeDesc->setStyleSheet("QLabel { margin-left: 20px; }");
    addDeveloperSpacing();
    addDeveloperWidget(ui->cbMetroidEnableNativeAimPostFoldWrite);
    addDeveloperWidget(ui->lblMetroidNativeAimHookModeDesc);

    const int weaponSwitchMethod =
        std::clamp(instcfg.GetInt(MelonPrime::CfgKey::WeaponSwitchMethod), 0, 2);

    m_cbMetroidUseStandardWeaponSwitchMethod = new QCheckBox(
        "Use Standard Method for Weapon Change",
        m_sectionInputMethod);
    m_cbMetroidUseStandardWeaponSwitchMethod->setToolTip(
        "Checked: use the built-in weapon switching the emulator has always used.");
    m_cbMetroidUseStandardWeaponSwitchMethod->setChecked(
        weaponSwitchMethod == MelonPrime::WeaponSwitchMethod::LegacyTouch);
    sectionLayout->addWidget(m_cbMetroidUseStandardWeaponSwitchMethod);

    auto* weaponStdDesc = new QLabel(
        "Standard Method simulates the touch/menu weapon switching the emulator has always used. "
        "Pick this to rule the native paths out of a problem.",
        m_sectionInputMethod);
    weaponStdDesc->setObjectName(QStringLiteral("lblMetroidWeaponSwitchStandardDesc"));
    weaponStdDesc->setWordWrap(true);
    weaponStdDesc->setStyleSheet("QLabel { margin-left: 20px; }");
    sectionLayout->addWidget(weaponStdDesc);
    sectionLayout->addSpacing(6);

    m_cbMetroidUseNewWeaponSwitchMethod = new QCheckBox(
        "Use New Method for Weapon Change",
        m_sectionInputMethod);
    m_cbMetroidUseNewWeaponSwitchMethod->setToolTip(
        "Checked: use the native ARM9 game function hook. "
        "Unchecked: use the older touch/menu simulation path.");
    sectionLayout->addWidget(m_cbMetroidUseNewWeaponSwitchMethod);

    auto* desc = new QLabel(
        "Checked uses the game's native TryEquipWeapon path through an ARM9 hook. "
        "Unchecked keeps the older simulated touch/menu weapon switching path for compatibility testing.",
        m_sectionInputMethod);
    desc->setObjectName(QStringLiteral("lblMetroidWeaponSwitchMethodDesc"));
    desc->setWordWrap(true);
    desc->setStyleSheet("QLabel { margin-left: 20px; }");
    sectionLayout->addWidget(desc);

    m_cbMetroidUseNewWeaponSwitchMethod->setChecked(
        weaponSwitchMethod == MelonPrime::WeaponSwitchMethod::NewNative);

    m_cbMetroidUseNewWeaponSwitchMethod2 = new QCheckBox(
        "Use New Method 2 for Weapon Change",
        m_sectionInputMethod);
    m_cbMetroidUseNewWeaponSwitchMethod2->setToolTip(
        "Checked: reach the game's own TryEquipWeapon from its player input "
        "update, with no synthetic touch and no radial menu. "
        "Unchecked: leave the choice to the New Method / Legacy Method above.");
    m_cbMetroidUseNewWeaponSwitchMethod2->setChecked(
        weaponSwitchMethod == MelonPrime::WeaponSwitchMethod::NewDirectInvocation);
    sectionLayout->addSpacing(6);
    sectionLayout->addWidget(m_cbMetroidUseNewWeaponSwitchMethod2);

    auto* weapon2Desc = new QLabel(
        "New Method 2 calls the game's own weapon-equip routine from its player input "
        "update. It simulates no touch, never opens the radial menu, and never re-equips "
        "the weapon already held. Takes priority over New Method.",
        m_sectionInputMethod);
    weapon2Desc->setObjectName(QStringLiteral("lblMetroidWeaponSwitchMethod2Desc"));
    weapon2Desc->setWordWrap(true);
    weapon2Desc->setStyleSheet("QLabel { margin-left: 20px; }");
    sectionLayout->addWidget(weapon2Desc);

    m_cbMetroidUseNewBipedFireMethod = new QCheckBox(
        "Use New Method for Biped Fire",
        ui->sectionDeveloperOnly);
    m_cbMetroidUseNewBipedFireMethod->setToolTip(
        "Checked: inject a native fire edge inside the game's Biped fire update. "
        "Unchecked: use the older fixed input/overlay path.");
    m_cbMetroidUseNewBipedFireMethod->setChecked(
        kDeveloperOnlyFeaturesEnabled
            && std::clamp(instcfg.GetInt(MelonPrime::CfgKey::BipedFireMethod), 0, 1)
                == MelonPrime::BipedFireMethod::NewNativeEdge);
    m_cbMetroidUseNewBipedFireMethod->setEnabled(kDeveloperOnlyFeaturesEnabled);
    addDeveloperSpacing();
    addDeveloperWidget(m_cbMetroidUseNewBipedFireMethod);

    auto* fireDesc = new QLabel(
        "Checked sets the fire input-helper result true at the game's Biped fire edge hook, "
        "letting the original cooldown, ammo, projectile, HUD, and SFX path run naturally. "
        "Legacy Method keeps the older DS input/ImmediateInputEdgeOverlay fire path.",
        ui->sectionDeveloperOnly);
    fireDesc->setObjectName(QStringLiteral("lblMetroidBipedFireMethodDesc"));
    fireDesc->setWordWrap(true);
    fireDesc->setEnabled(kDeveloperOnlyFeaturesEnabled);
    fireDesc->setStyleSheet("QLabel { margin-left: 20px; }");
    addDeveloperWidget(fireDesc);

    // The int key is authoritative; the legacy bool only seeds it for configs
    // written before New Method 2 existed.
    const int altFormTransformMethod =
        instcfg.HasKey(MelonPrime::CfgKey::AltFormTransformMethod)
            ? std::clamp(instcfg.GetInt(MelonPrime::CfgKey::AltFormTransformMethod), 0, 2)
            : (instcfg.GetBool(MelonPrime::CfgKey::DirectAltFormTransform)
                   ? MelonPrime::AltFormTransformMethod::NewNativeGate
                   : MelonPrime::AltFormTransformMethod::LegacyTouch);

    m_cbMetroidUseStandardTransformMethod = new QCheckBox(
        "Use Standard Method for Alt-Form Transform",
        m_sectionInputMethod);
    m_cbMetroidUseStandardTransformMethod->setToolTip(
        "Checked: use the built-in transform the emulator has always used.");
    m_cbMetroidUseStandardTransformMethod->setChecked(
        altFormTransformMethod == MelonPrime::AltFormTransformMethod::LegacyTouch);
    sectionLayout->addSpacing(6);
    sectionLayout->addWidget(m_cbMetroidUseStandardTransformMethod);

    auto* transformStdDesc = new QLabel(
        "Standard Method simulates the touch/menu transform the emulator has always used. "
        "Pick this to rule the native paths out of a problem.",
        m_sectionInputMethod);
    transformStdDesc->setObjectName(QStringLiteral("lblMetroidTransformStandardDesc"));
    transformStdDesc->setWordWrap(true);
    transformStdDesc->setStyleSheet("QLabel { margin-left: 20px; }");
    sectionLayout->addWidget(transformStdDesc);

    m_cbMetroidUseNewTransformMethod = new QCheckBox(
        "Use New Method for Alt-Form Transform",
        m_sectionInputMethod);
    m_cbMetroidUseNewTransformMethod->setToolTip(
        "Checked: use the native ARM9 TransformRequest hook. "
        "Unchecked: use the older touch/menu simulation path.");
    m_cbMetroidUseNewTransformMethod->setChecked(
        altFormTransformMethod == MelonPrime::AltFormTransformMethod::NewNativeGate);
    sectionLayout->addSpacing(6);
    sectionLayout->addWidget(m_cbMetroidUseNewTransformMethod);

    moveExistingWidget(ui->cbMetroidEnableDirectAltFormTransform);
    moveExistingWidget(ui->lblMetroidDirectAltFormTransformDesc);
    ui->cbMetroidEnableDirectAltFormTransform->hide();
    ui->lblMetroidDirectAltFormTransformDesc->setText(
        "New Method redirects a short native input gate into the game's TransformRequest path. "
        "Legacy Method keeps the older simulated touch/menu transform path.");
    ui->lblMetroidDirectAltFormTransformDesc->setStyleSheet("QLabel { margin-left: 20px; }");
    sectionLayout->addWidget(ui->lblMetroidDirectAltFormTransformDesc);

    m_cbMetroidUseNewTransformMethod2 = new QCheckBox(
        "Use New Method 2 for Alt-Form Transform",
        m_sectionInputMethod);
    m_cbMetroidUseNewTransformMethod2->setToolTip(
        "Checked: call the game's own transform request from its player input "
        "update, with no synthetic touch and no aim suppression. "
        "Unchecked: leave the choice to the New Method / Legacy Method above.");
    m_cbMetroidUseNewTransformMethod2->setChecked(
        altFormTransformMethod == MelonPrime::AltFormTransformMethod::NewDirectInvocation);
    sectionLayout->addSpacing(6);
    sectionLayout->addWidget(m_cbMetroidUseNewTransformMethod2);

    auto* transform2Desc = new QLabel(
        "New Method 2 calls the game's own transform request from its player input "
        "update, so every state guard, camera, animation and sound step runs unchanged. "
        "It simulates no touch and does not suppress aim. Takes priority over New Method.",
        m_sectionInputMethod);
    transform2Desc->setObjectName(QStringLiteral("lblMetroidTransformMethod2Desc"));
    transform2Desc->setWordWrap(true);
    transform2Desc->setStyleSheet("QLabel { margin-left: 20px; }");
    sectionLayout->addWidget(transform2Desc);

    const int configuredZoomMethod =
        std::clamp(instcfg.GetInt(MelonPrime::CfgKey::ZoomInputMethod), 0, 3);
    // Public builds expose only the Standard path. Normalize any stale native
    // value before initializing the always-available Standard checkbox.
    const int zoomMethod = kDeveloperOnlyFeaturesEnabled
        ? configuredZoomMethod
        : MelonPrime::ZoomInputMethod::LegacyFixedR;

    m_cbMetroidUseStandardZoomMethod = new QCheckBox(
        "Use Standard Method for Zoom",
        m_sectionInputMethod);
    m_cbMetroidUseStandardZoomMethod->setToolTip(
        "Checked: use the built-in zoom the emulator has always used.");
    m_cbMetroidUseStandardZoomMethod->setChecked(
        zoomMethod != MelonPrime::ZoomInputMethod::NewNativeToggle
        && zoomMethod != MelonPrime::ZoomInputMethod::NewDirectInvocation);
    m_cbMetroidUseStandardZoomMethod->setEnabled(true);
    sectionLayout->addSpacing(6);
    sectionLayout->addWidget(m_cbMetroidUseStandardZoomMethod);

    auto* zoomStdDesc = new QLabel(
        "Standard Method presses the zoom button the player's control preset binds. "
        "Pick this to rule the native paths out of a problem.",
        m_sectionInputMethod);
    zoomStdDesc->setObjectName(QStringLiteral("lblMetroidZoomStandardDesc"));
    zoomStdDesc->setWordWrap(true);
    zoomStdDesc->setStyleSheet("QLabel { margin-left: 20px; }");
    sectionLayout->addWidget(zoomStdDesc);

    m_cbMetroidUseNewZoomMethod2 = new QCheckBox(
        "Use New Method 2 for Zoom",
        ui->sectionDeveloperOnly);
    m_cbMetroidUseNewZoomMethod2->setToolTip(
        "Checked: toggle native weapon zoom by calling the game's SetPlayerScopeZoom setter. "
        "Unchecked: drive the zoom button the player's control preset binds.");
    m_cbMetroidUseNewZoomMethod2->setChecked(
        kDeveloperOnlyFeaturesEnabled
        && zoomMethod == MelonPrime::ZoomInputMethod::NewNativeToggle);
    m_cbMetroidUseNewZoomMethod2->setEnabled(kDeveloperOnlyFeaturesEnabled);

    addDeveloperSpacing();
    addDeveloperWidget(m_cbMetroidUseNewZoomMethod2);

    auto* zoom2Desc = new QLabel(
        "New Method 2 toggles native zoom state through SetPlayerScopeZoom on each press. "
        "Unchecked, zoom uses the button the player's control preset binds.",
        ui->sectionDeveloperOnly);
    zoom2Desc->setObjectName(QStringLiteral("lblMetroidZoomMethod2Desc"));
    zoom2Desc->setWordWrap(true);
    zoom2Desc->setEnabled(kDeveloperOnlyFeaturesEnabled);
    zoom2Desc->setStyleSheet("QLabel { margin-left: 20px; }");

    addDeveloperWidget(zoom2Desc);

    m_cbMetroidUseNewZoomMethod3 = new QCheckBox(
        "Use New Method 3 for Zoom",
        ui->sectionDeveloperOnly);
    m_cbMetroidUseNewZoomMethod3->setToolTip(
        "Checked: toggle native weapon zoom from the game's own player input "
        "update, with the touch shortcut's own state and weapon gates. "
        "Unchecked: leave the choice to New Method 2 / Legacy Method above.");
    m_cbMetroidUseNewZoomMethod3->setChecked(
        kDeveloperOnlyFeaturesEnabled
        && zoomMethod == MelonPrime::ZoomInputMethod::NewDirectInvocation);
    m_cbMetroidUseNewZoomMethod3->setEnabled(kDeveloperOnlyFeaturesEnabled);

    addDeveloperSpacing();
    addDeveloperWidget(m_cbMetroidUseNewZoomMethod3);

    auto* zoom3Desc = new QLabel(
        "New Method 3 calls the same native zoom setter from the game's player "
        "input update instead of the weapon action update, and first applies the "
        "gates the touch shortcut applies: no zoom while in or entering Alt-Form, "
        "and only with a zoom-capable weapon equipped. The game keeps ownership of "
        "the zoom sound and crosshair. Cannot be combined with New Method 2.",
        ui->sectionDeveloperOnly);
    zoom3Desc->setObjectName(QStringLiteral("lblMetroidZoomMethod3Desc"));
    zoom3Desc->setWordWrap(true);
    zoom3Desc->setEnabled(kDeveloperOnlyFeaturesEnabled);
    zoom3Desc->setStyleSheet("QLabel { margin-left: 20px; }");

    addDeveloperWidget(zoom3Desc);

    // Each domain stores one integer, so its selector is exactly-one-of-N:
    // Standard is a real choice rather than "nothing ticked". Checkboxes keep
    // the look of the rest of the dialog while behaving like a radio group --
    // ticking one clears the rest, and clearing the last one puts it back
    // instead of leaving the group empty.
    auto makeExclusiveGroup = [](std::initializer_list<QCheckBox*> members) {
        QVector<QCheckBox*> group;
        for (QCheckBox* const box : members) {
            if (box)
                group.append(box);
        }
        if (group.size() < 2)
            return;
        // Shared re-entrancy guard: setChecked() below re-enters these slots.
        const auto busy = std::make_shared<bool>(false);
        for (QCheckBox* const box : group) {
            QObject::connect(box, &QCheckBox::toggled, box,
                             [group, box, busy](bool on) {
                if (*busy)
                    return;
                *busy = true;
                if (on) {
                    for (QCheckBox* const other : group) {
                        if (other != box)
                            other->setChecked(false);
                    }
                }
                else {
                    bool anyChecked = false;
                    for (QCheckBox* const other : group) {
                        if (other->isChecked()) {
                            anyChecked = true;
                            break;
                        }
                    }
                    if (!anyChecked)
                        box->setChecked(true);
                }
                *busy = false;
            });
        }
    };
    makeExclusiveGroup({ m_cbMetroidUseStandardWeaponSwitchMethod,
                         m_cbMetroidUseNewWeaponSwitchMethod,
                         m_cbMetroidUseNewWeaponSwitchMethod2 });
    makeExclusiveGroup({ m_cbMetroidUseStandardTransformMethod,
                         m_cbMetroidUseNewTransformMethod,
                         m_cbMetroidUseNewTransformMethod2 });
    makeExclusiveGroup({ m_cbMetroidUseStandardZoomMethod,
                         m_cbMetroidUseNewZoomMethod2,
                         m_cbMetroidUseNewZoomMethod3 });

    int insertIndex = parentLayout->indexOf(ui->sectionInputSettings);
    if (insertIndex < 0)
        insertIndex = parentLayout->count();
    else
        ++insertIndex;

    parentLayout->insertWidget(insertIndex, m_btnToggleInputMethod);
    parentLayout->insertWidget(insertIndex + 1, m_sectionInputMethod);
    updateAimControlsForStylusMode(ui->cbMetroidEnableStylusMode->isChecked());
}

void MelonPrimeInputConfig::setupSettingsOrganization()
{
    auto* inputLayout = qobject_cast<QVBoxLayout*>(ui->sectionInputSettings->layout());
    if (!inputLayout)
        return;

    // Keep the Sensitivity section limited to actual aim tuning. Touch/stylus,
    // Morph Ball gesture and remapper compatibility controls all describe how
    // input is produced, so they belong together under Input Settings.
    auto detachWidget = [](QWidget* widget) {
        if (!widget)
            return;
        if (QWidget* parent = widget->parentWidget()) {
            if (QLayout* layout = parent->layout())
                layout->removeWidget(widget);
        }
    };
    auto appendInputWidget = [&](QWidget* widget) {
        if (!widget)
            return;
        detachWidget(widget);
        widget->setParent(ui->sectionInputSettings);
        inputLayout->addWidget(widget);
    };
    auto appendSeparator = [&]() {
        auto* separator = new QFrame(ui->sectionInputSettings);
        separator->setFrameShape(QFrame::HLine);
        separator->setFrameShadow(QFrame::Sunken);
        inputLayout->addWidget(separator);
    };

    // Re-add the pre-existing compatibility controls last, after the primary
    // touch/stylus and gesture settings.
    detachWidget(ui->cbMetroidApplyJoy2KeySupport);
    detachWidget(ui->lblMetroidJoy2KeySupportDesc);

    appendInputWidget(ui->cbMetroidEnableStylusMode);
    appendInputWidget(ui->cbMetroidEnableStylusDirectAimWhileTouching);
    appendInputWidget(ui->cbMetroidEnableStylusDirectAimAllowTabletInput);
    appendInputWidget(ui->cbMetroidEnableStylusHoldCursorAtCenterWhenNotClicking);
    appendInputWidget(ui->cbMetroidEnableStylusHideCursorInGame);
    appendInputWidget(ui->cbMetroidEnableTouchScreenAimOnly);
    appendInputWidget(ui->cbMetroidEnableTouchScreenAimOnlySuspendForTransform);
    appendInputWidget(ui->cbMetroidEnableTopScreenTouch);
    appendInputWidget(ui->cbMetroidEnableStylusConfineCursorToTopScreen);

    appendSeparator();
    appendInputWidget(m_cbMetroidDisableMorphBoostSwipe);
    appendInputWidget(m_lblMetroidDisableMorphBoostSwipeDesc);
    appendInputWidget(m_cbMetroidMorphBoostCustomRawThreshold);
    appendInputWidget(m_lblMetroidMorphBoostCustomRawThresholdDesc);

    detachWidget(m_lblMetroidMorphBoostMouseSensitivity);
    detachWidget(m_spinMetroidMorphBoostMouseSensitivity);
    auto* morphThresholdRow = new QWidget(ui->sectionInputSettings);
    morphThresholdRow->setObjectName(QStringLiteral("rowMetroidMorphBoostMouseSensitivity"));
    auto* morphThresholdLayout = new QHBoxLayout(morphThresholdRow);
    morphThresholdLayout->setContentsMargins(0, 0, 0, 0);
    morphThresholdLayout->addWidget(m_lblMetroidMorphBoostMouseSensitivity, 1);
    morphThresholdLayout->addWidget(m_spinMetroidMorphBoostMouseSensitivity);
    inputLayout->addWidget(morphThresholdRow);
    appendInputWidget(m_lblMetroidMorphBoostMouseSensitivityDesc);

    appendSeparator();
    appendInputWidget(ui->cbMetroidApplyJoy2KeySupport);
    appendInputWidget(ui->lblMetroidJoy2KeySupportDesc);

    // The .ui file accumulated sections in feature-arrival order. Present the
    // same widgets in task order: common input first, gameplay next, display
    // and presentation after that, and maintenance/developer controls last.
    const QList<QWidget*> orderedSections = {
        m_menuLanguageGroup,
        ui->btnToggleSensitivity,
        ui->sectionSensitivity,
        ui->btnToggleInputSettings,
        ui->sectionInputSettings,
        m_btnToggleInputMethod,
        m_sectionInputMethod,
        ui->btnToggleGameplay,
        ui->sectionGameplay,
        ui->btnToggleGameFeature,
        ui->sectionGameFeature,
        ui->btnToggleDisableFeatures,
        ui->sectionDisableFeatures,
        ui->btnToggleLowHpWarning,
        ui->sectionLowHpWarning,
        ui->btnToggleInGameApply,
        ui->sectionInGameApply,
        ui->btnToggleInGameAspectRatio,
        ui->sectionInGameAspectRatio,
        ui->btnToggleScreenSync,
        ui->sectionScreenSync,
        ui->btnToggleCursorClipSettings,
        ui->sectionCursorClipSettings,
        ui->btnToggleVideo,
        ui->sectionVideo,
        ui->btnToggleVolume,
        ui->sectionVolume,
        ui->btnToggleLicense,
        ui->sectionLicense,
        ui->btnToggleBugFix,
        ui->sectionBugFix,
        ui->btnToggleDeveloperOnly,
        ui->sectionDeveloperOnly,
    };

    for (QWidget* widget : orderedSections) {
        if (widget)
            ui->metroidVLayout->removeWidget(widget);
    }
    int insertionIndex = 0;
    for (QWidget* widget : orderedSections) {
        if (widget)
            ui->metroidVLayout->insertWidget(insertionIndex++, widget);
    }
}

void MelonPrimeInputConfig::refreshSettingsPresentation()
{
    if (!ui)
        return;

    // Long translated help text should wrap vertically instead of expanding
    // the settings page and forcing the horizontal scrollbar seen in the old
    // single-column layout.
    ui->scrollSettings->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui->scrollSettingsContents->setMinimumWidth(0);
    const int viewportWidth = ui->scrollSettings->viewport()->width();
    if (viewportWidth > 0)
        ui->scrollSettingsContents->setMaximumWidth(viewportWidth);

    // QCheckBox has no word-wrap property. Keep every original checkbox intact
    // and insert visual line breaks into its complete translated caption. This
    // preserves its normal click target, enabled state, signals and bindings.
    const int captionWidth = qMax(160, viewportWidth - 96);
    for (QCheckBox* checkBox : ui->tabMetroid->findChildren<QCheckBox*>()) {
        const QString currentText = checkBox->text();
        const QString previousRendered =
            checkBox->property("_melonprime_wrapped_rendered_text").toString();
        QString fullText =
            checkBox->property("_melonprime_wrapped_full_text").toString();

        // Localization restores a fresh, unwrapped caption. Treat any text
        // other than our last rendered value as the new full translation.
        if (previousRendered.isEmpty() || currentText != previousRendered) {
            fullText = currentText;
            checkBox->setProperty("_melonprime_wrapped_full_text", fullText);
        }
        if (fullText.isEmpty())
            continue;

        QTextLayout textLayout(fullText, checkBox->font());
        QTextOption textOption;
        textOption.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        textLayout.setTextOption(textOption);
        textLayout.beginLayout();
        QString wrappedText;
        while (true) {
            QTextLine line = textLayout.createLine();
            if (!line.isValid())
                break;
            line.setLineWidth(captionWidth);
            if (!wrappedText.isEmpty())
                wrappedText += QLatin1Char('\n');
            wrappedText += fullText.mid(line.textStart(), line.textLength());
        }
        textLayout.endLayout();

        checkBox->setText(wrappedText);
        checkBox->setAccessibleName(fullText);
        checkBox->setProperty("_melonprime_wrapped_rendered_text", wrappedText);
        checkBox->setMinimumWidth(0);
        QSizePolicy policy = checkBox->sizePolicy();
        policy.setHorizontalPolicy(QSizePolicy::Expanding);
        checkBox->setSizePolicy(policy);
    }
}



void MelonPrimeInputConfig::updateAimControlsForStylusMode(bool stylusEnabled)
{
    // Stylus-specific options retain their saved check state, but cannot be
    // edited until Stylus Mode itself is enabled.
    const bool directAimEnabled = stylusEnabled
        && ui->cbMetroidEnableStylusDirectAimWhileTouching->isChecked();
    const bool absoluteTouchAimEnabled = stylusEnabled && !directAimEnabled;
    // These options only affect the traditional absolute DS-touch aim route.
    // Keep their saved values intact while the direct relative route is active.
    ui->cbMetroidEnableTouchScreenAimOnly->setEnabled(absoluteTouchAimEnabled);
    // Sub-option: only meaningful while its parent patch and the traditional
    // absolute-touch route are both active.
    ui->cbMetroidEnableTouchScreenAimOnlySuspendForTransform->setEnabled(
        absoluteTouchAimEnabled
        && ui->cbMetroidEnableTouchScreenAimOnly->isChecked());
    ui->cbMetroidEnableStylusHideCursorInGame->setEnabled(stylusEnabled);
    ui->cbMetroidEnableTopScreenTouch->setEnabled(absoluteTouchAimEnabled);
    ui->cbMetroidEnableStylusConfineCursorToTopScreen->setEnabled(stylusEnabled);
    ui->cbMetroidEnableStylusHoldCursorAtCenterWhenNotClicking->setEnabled(
        absoluteTouchAimEnabled);
    ui->cbMetroidEnableStylusDirectAimWhileTouching->setEnabled(stylusEnabled);
    // Sub-option of direct aim. The saved value is preserved while the parent
    // is off; only editing is disabled.
    ui->cbMetroidEnableStylusDirectAimAllowTabletInput->setEnabled(
        directAimEnabled);

    const bool enableAimControls = !stylusEnabled || directAimEnabled;
    ui->metroidAimSensitvitySpinBox->setEnabled(enableAimControls);
    ui->metroidAimSensitvityLabel->setEnabled(enableAimControls);
    ui->metroidAimYAxisScaleControls->setEnabled(enableAimControls);
    ui->metroidAimYAxisScaleLabel->setEnabled(enableAimControls);
    ui->metroidAimYAxisScaleLabel2->setEnabled(enableAimControls);
    ui->metroidAimAdjustSpinBox->setEnabled(enableAimControls);
    ui->metroidAimAdjustLabel->setEnabled(enableAimControls);
    ui->cbMetroidEnableAimAccumulator->setEnabled(enableAimControls);
    if (m_cbMetroidZoomAimScaleEnable)
        m_cbMetroidZoomAimScaleEnable->setEnabled(enableAimControls);
    const bool enableZoomAimScale =
        enableAimControls
        && m_cbMetroidZoomAimScaleEnable
        && m_cbMetroidZoomAimScaleEnable->isChecked();
    if (m_lblMetroidZoomAimScalePct)
        m_lblMetroidZoomAimScalePct->setEnabled(enableZoomAimScale);
    if (m_spinMetroidZoomAimScalePct)
        m_spinMetroidZoomAimScalePct->setEnabled(enableZoomAimScale);
    if (m_lblMetroidZoomAimScaleDesc)
        m_lblMetroidZoomAimScaleDesc->setEnabled(enableZoomAimScale);
    if (m_lblMetroidMorphBoostMouseSensitivity)
        m_lblMetroidMorphBoostMouseSensitivity->setEnabled(enableAimControls);
    if (m_spinMetroidMorphBoostMouseSensitivity)
        m_spinMetroidMorphBoostMouseSensitivity->setEnabled(enableAimControls);
    if (m_lblMetroidMorphBoostMouseSensitivityDesc)
        m_lblMetroidMorphBoostMouseSensitivityDesc->setEnabled(enableAimControls);
    const bool enableLowLatencyAimMode =
        enableAimControls && ui->cbMetroidDisableMphAimSmoothing->isChecked();
    if (m_lblMetroidLowLatencyAimMode)
        m_lblMetroidLowLatencyAimMode->setEnabled(enableLowLatencyAimMode);
    if (m_comboMetroidLowLatencyAimMode)
        m_comboMetroidLowLatencyAimMode->setEnabled(enableLowLatencyAimMode);
    if (m_lblMetroidLowLatencyAimDesc)
        m_lblMetroidLowLatencyAimDesc->setEnabled(enableLowLatencyAimMode);
    const bool enableAimHooks =
        kDeveloperOnlyFeaturesEnabled
        && enableAimControls
        && ui->cbMetroidDisableMphAimSmoothing->isChecked();
    const bool enableRegisterInjection = enableAimHooks;
    ui->cbMetroidEnableNativeAimPostFoldWrite->setEnabled(enableAimHooks);
    ui->lblMetroidNativeAimHookModeDesc->setEnabled(enableAimHooks);
    ui->cbMetroidEnableNativeAimRegisterInjection->setEnabled(enableRegisterInjection);
    ui->lblMetroidNativeAimRegisterInjectionDesc->setEnabled(enableRegisterInjection);
    ui->cbMetroidEnableImmediateInputEdgeOverlay->setEnabled(kDeveloperOnlyFeaturesEnabled && enableAimControls);
    ui->lblMetroidImmediateInputEdgeOverlayDesc->setEnabled(kDeveloperOnlyFeaturesEnabled && enableAimControls);
    if (m_cbMetroidUseNewTransformMethod)
        m_cbMetroidUseNewTransformMethod->setEnabled(true);
    if (m_cbMetroidUseNewTransformMethod2)
        m_cbMetroidUseNewTransformMethod2->setEnabled(true);
    if (m_cbMetroidUseNewWeaponSwitchMethod2)
        m_cbMetroidUseNewWeaponSwitchMethod2->setEnabled(true);
    if (m_cbMetroidUseNewBipedFireMethod)
        m_cbMetroidUseNewBipedFireMethod->setEnabled(kDeveloperOnlyFeaturesEnabled);
    if (m_cbMetroidUseNewZoomMethod2)
        m_cbMetroidUseNewZoomMethod2->setEnabled(kDeveloperOnlyFeaturesEnabled);
    if (m_cbMetroidUseNewZoomMethod3)
        m_cbMetroidUseNewZoomMethod3->setEnabled(kDeveloperOnlyFeaturesEnabled);
    if (m_cbMetroidUseStandardZoomMethod)
        m_cbMetroidUseStandardZoomMethod->setEnabled(true);
    if (m_cbMetroidUseStandardWeaponSwitchMethod)
        m_cbMetroidUseStandardWeaponSwitchMethod->setEnabled(true);
    if (m_cbMetroidUseStandardTransformMethod)
        m_cbMetroidUseStandardTransformMethod->setEnabled(true);
    ui->lblMetroidDirectAltFormTransformDesc->setEnabled(true);
}

void MelonPrimeInputConfig::setupCollapsibleSections(Config::Table& instcfg)
{
    // Custom HUD
    ui->cbMetroidEnableCustomHud->setChecked(instcfg.GetBool(MP_HUD_PROP_KEY_CustomHUD));
    ui->cbMetroidHudCrosshairHighRes->setChecked(
        instcfg.GetBool(MP_HUD_PROP_KEY_HudCrosshairHighRes));
    ui->cbMetroidHudCrosshairDeadbandEnable->setChecked(
        instcfg.GetBool(MP_HUD_PROP_KEY_HudCrosshairDeadbandEnable));
    ui->dsbMetroidHudCrosshairDeadband->setValue(
        instcfg.GetDouble(MP_HUD_PROP_KEY_HudCrosshairDeadband));

    // --- Collapsible sections: remember expand/collapse state ---
    auto setupToggle = [&instcfg](QPushButton* btn, QWidget* section, const QString& label, const char* cfgKey) {
        bool expanded = instcfg.GetBool(cfgKey);
        section->setVisible(expanded);
        btn->setChecked(expanded);
        btn->setText((expanded ? QString::fromUtf8("▼ ") : QString::fromUtf8("▶ ")) + label);
        QObject::connect(btn, &QPushButton::toggled, [btn, section, label](bool checked) {
            section->setVisible(checked);
            btn->setText((checked ? QString::fromUtf8("▼ ") : QString::fromUtf8("▶ ")) + MelonPrime::UiText::Tr(label));
        });
    };
    // Other Metroid Settings 2 tab
    setupToggle(ui->btnToggleInputSettings, ui->sectionInputSettings, "INPUT SETTINGS",   MelonPrime::CfgKey::SectionInputSettings);
    if (m_btnToggleInputMethod && m_sectionInputMethod) {
        setupToggle(
            m_btnToggleInputMethod,
            m_sectionInputMethod,
            "INPUT METHOD",
            MelonPrime::CfgKey::SectionInputMethod);
    }
    setupToggle(ui->btnToggleScreenSync,    ui->sectionScreenSync,    "SCREEN SYNC",      MelonPrime::CfgKey::SectionScreenSync);
    setupToggle(ui->btnToggleCursorClipSettings, ui->sectionCursorClipSettings, "CURSOR CLIP SETTINGS",  MelonPrime::CfgKey::SectionCursorClipSettings);
    setupToggle(ui->btnToggleInGameApply, ui->sectionInGameApply, "IN-GAME APPLY",  MelonPrime::CfgKey::SectionInGameApply);
    setupToggle(ui->btnToggleInGameAspectRatio, ui->sectionInGameAspectRatio, "IN-GAME ASPECT RATIO",  MelonPrime::CfgKey::SectionInGameAspectRatio);
    setupToggle(ui->btnToggleLowHpWarning, ui->sectionLowHpWarning, "LOW HP WARNING",  MelonPrime::CfgKey::SectionLowHpWarning);
    // Other Metroid Settings tab
    setupToggle(ui->btnToggleSensitivity, ui->sectionSensitivity, "SENSITIVITY",      MelonPrime::CfgKey::SectionSensitivity);
    setupToggle(ui->btnToggleBugFix,        ui->sectionBugFix,        "BUG FIXES",                   MelonPrime::CfgKey::SectionBugFix);
    setupToggle(ui->btnToggleGameFeature,   ui->sectionGameFeature,   "GAME FEATURE IMPROVEMENTS",   MelonPrime::CfgKey::SectionGameFeature);
    setupToggle(ui->btnToggleDisableFeatures, ui->sectionDisableFeatures, "DISABLE FEATURES",         MelonPrime::CfgKey::SectionDisableFeatures);
    setupToggle(ui->btnToggleDisablePickingUpSpecificItems, ui->sectionDisablePickingUpSpecificItems,
                "Power-Up Pickup Effects", MelonPrime::CfgKey::SectionPowerUpPickupEffects);
    setupToggle(ui->btnToggleGameplay,      ui->sectionGameplay,      "GAMEPLAY TOGGLES",             MelonPrime::CfgKey::SectionGameplay);
    setupToggle(ui->btnToggleVideo,       ui->sectionVideo,       "VIDEO QUALITY",    MelonPrime::CfgKey::SectionVideo);
    setupToggle(ui->btnToggleVolume,      ui->sectionVolume,      "VOLUME",           MelonPrime::CfgKey::SectionVolume);
    setupToggle(ui->btnToggleLicense,     ui->sectionLicense,     "LICENSE APPLY",    MelonPrime::CfgKey::SectionLicense);
    // Restore note: remove this toggle if the DEVELOPER ONLY section is removed.
    if constexpr (kDeveloperOnlyFeaturesEnabled) {
        setupToggle(ui->btnToggleDeveloperOnly, ui->sectionDeveloperOnly, "DEVELOPER ONLY", MelonPrime::CfgKey::SectionDeveloperOnly);
    } else {
        // Non-developer build: hide the section entirely instead of greying it out.
        // Child widgets parented to sectionDeveloperOnly are hidden along with it.
        ui->btnToggleDeveloperOnly->setVisible(false);
        ui->sectionDeveloperOnly->setVisible(false);
    }
}


void MelonPrimeInputConfig::setupPreviewConnections()
{
    // --- Global (affects visual preview) ---
    connect(ui->cbMetroidEnableCustomHud, MELONPRIME_CHECKBOX_STATE_CHANGED_SIGNAL, this, [this](auto) { applyVisualPreview(); });
    connect(ui->cbMetroidHudCrosshairHighRes, MELONPRIME_CHECKBOX_STATE_CHANGED_SIGNAL, this, [this](auto) { applyVisualPreview(); });
    connect(ui->cbMetroidHudCrosshairDeadbandEnable, MELONPRIME_CHECKBOX_STATE_CHANGED_SIGNAL, this, [this](auto) { applyVisualPreview(); });
    connect(ui->dsbMetroidHudCrosshairDeadband, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double) { applyVisualPreview(); });
    connect(ui->cbMetroidInGameAspectRatio, MELONPRIME_CHECKBOX_STATE_CHANGED_SIGNAL, this, [this](auto) { applyVisualPreview(); });
    connect(ui->comboMetroidInGameAspectRatioMode, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { applyVisualPreview(); });
    connect(ui->comboMetroidOnScreenEditStyle, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { applyVisualPreview(); });
}


MelonPrimeInputConfig::~MelonPrimeInputConfig()
{
    // Stop handling events before the reparented settings widgets begin their
    // QObject/QWidget teardown. QPointer clears itself when the viewport is
    // destroyed; the active flag also covers events delivered reentrantly
    // during this destructor.
    m_eventFilterActive = false;
    if (m_settingsViewport)
        m_settingsViewport->removeEventFilter(this);
    m_settingsViewport.clear();

    if (emuInstance)
        MelonPrime::UiText::SetMenuLanguageSelection(
            MelonPrime::UiText::NormalizeMenuLanguageConfig(
                emuInstance->getLocalConfig().GetInt(MelonPrime::CfgKey::MenuLanguage)));
    delete ui;
    ui = nullptr;
}

QTabWidget* MelonPrimeInputConfig::getTabWidget()
{
    return ui->metroidTabWidget;
}

void MelonPrimeInputConfig::populatePage(QWidget* page, const HotkeyEntry* entries, int count, int* keymap, int* joymap)
{
    // This logic is copied from InputConfigDialog::populatePage but adapted for local use
    bool ishotkey = true;

    QHBoxLayout* main_layout = new QHBoxLayout();
    QGroupBox* group;
    QGridLayout* group_layout;

    group = new QGroupBox("Keyboard && mouse mappings:");
    main_layout->addWidget(group);
    group_layout = new QGridLayout();
    group_layout->setSpacing(1);
    for (int i = 0; i < count; ++i)
    {
        group_layout->addWidget(new QLabel(QString(entries[i].label) + ":"), i, 0);
        group_layout->addWidget(new KeyMapButton(&keymap[i], ishotkey), i, 1);
    }
    group_layout->setRowStretch(count, 1);
    group->setLayout(group_layout);
    group->setMinimumWidth(275);

    group = new QGroupBox("Joystick mappings:");
    main_layout->addWidget(group);
    group_layout = new QGridLayout();
    group_layout->setSpacing(1);
    for (int i = 0; i < count; ++i)
    {
        group_layout->addWidget(new QLabel(QString(entries[i].label) + ":"), i, 0);
        group_layout->addWidget(new JoyMapButton(&joymap[i], ishotkey), i, 1);
    }
    group_layout->setRowStretch(count, 1);
    group->setLayout(group_layout);
    group->setMinimumWidth(275);

    page->setLayout(main_layout);
}

void MelonPrimeInputConfig::on_metroidResetSensitivityValues_clicked()
{
    // MELONPRIME_RESET_SENSITIVITY_SECTION_FROM_CONFIG_V17
    // Reset only the widgets that currently belong to the Sensitivity section.
    // QSignalBlocker guarantees that this operation cannot invoke config-writing
    // slots. Values reach Config only through the dialog's existing Save path.
    Config::Table& instcfg = emuInstance->getLocalConfig();

    for (const SettingBinding& binding : m_settingBindings) {
        QWidget* const widget = binding.widget;
        if (!widget || !ui->sectionSensitivity->isAncestorOf(widget))
            continue;

        const QSignalBlocker blocker(widget);
        switch (binding.kind) {
        case SettingKind::CheckBool:
            static_cast<QCheckBox*>(widget)->setChecked(
                instcfg.GetDefaultBool(binding.key));
            break;
        case SettingKind::CheckBoolInverted:
            static_cast<QCheckBox*>(widget)->setChecked(
                !instcfg.GetDefaultBool(binding.key));
            break;
        case SettingKind::ComboIndexInt:
            static_cast<QComboBox*>(widget)->setCurrentIndex(
                instcfg.GetDefaultInt(binding.key));
            break;
        case SettingKind::SpinInt:
            static_cast<QSpinBox*>(widget)->setValue(
                instcfg.GetDefaultInt(binding.key));
            break;
        case SettingKind::DoubleSpinDouble:
            static_cast<QDoubleSpinBox*>(widget)->setValue(
                instcfg.GetDefaultDouble(binding.key));
            break;
        case SettingKind::AimYAxisScale:
            ui->metroidAimYAxisScaleModeCombo->setCurrentIndex(
                instcfg.GetDefaultInt(MelonPrime::CfgKey::AimYScaleMode));
            ui->metroidAimYAxisScaleEdit->setText(QString::number(
                instcfg.GetDefaultDouble(binding.key), 'g', std::numeric_limits<double>::max_digits10));
            updateAimYAxisScaleEditor();
            break;
        }
    }

    // Low-Latency Aim Mode is intentionally outside m_settingBindings because
    // its save path uses currentData() and applies a public/developer mode gate.
    if (m_comboMetroidLowLatencyAimMode
        && ui->sectionSensitivity->isAncestorOf(m_comboMetroidLowLatencyAimMode)) {
        const QSignalBlocker blocker(m_comboMetroidLowLatencyAimMode);
        SetComboCurrentData(
            m_comboMetroidLowLatencyAimMode,
            instcfg.GetDefaultInt(MelonPrime::CfgKey::LowLatencyAimMode));
    }

    // Signals were blocked above, so refresh only the dependent enabled states.
    updateAimControlsForStylusMode(ui->cbMetroidEnableStylusMode->isChecked());

    if (m_cbMetroidDisableMorphBoostSwipe
        && m_cbMetroidMorphBoostCustomRawThreshold) {
        const bool swipeEnabled = !m_cbMetroidDisableMorphBoostSwipe->isChecked();
        m_cbMetroidMorphBoostCustomRawThreshold->setEnabled(swipeEnabled);
        if (m_lblMetroidMorphBoostCustomRawThresholdDesc)
            m_lblMetroidMorphBoostCustomRawThresholdDesc->setEnabled(swipeEnabled);

        const bool customEnabled = swipeEnabled
            && m_cbMetroidMorphBoostCustomRawThreshold->isChecked()
            && !ui->cbMetroidEnableStylusMode->isChecked();
        if (m_lblMetroidMorphBoostMouseSensitivity)
            m_lblMetroidMorphBoostMouseSensitivity->setEnabled(customEnabled);
        if (m_spinMetroidMorphBoostMouseSensitivity)
            m_spinMetroidMorphBoostMouseSensitivity->setEnabled(customEnabled);
        if (m_lblMetroidMorphBoostMouseSensitivityDesc)
            m_lblMetroidMorphBoostMouseSensitivityDesc->setEnabled(customEnabled);
    }
}

void MelonPrimeInputConfig::on_metroidSetVideoQualityToLow_clicked()
{
    auto& cfg = emuInstance->getGlobalConfig();
    cfg.SetBool("Screen.UseGL", true);
    cfg.SetBool("Screen.VSync", false);
    cfg.SetInt("Screen.VSyncInterval", 1);
    cfg.SetInt("3D.Renderer", renderer3D_Software);
    cfg.SetBool("3D.Soft.Threaded", true);
    cfg.SetInt("3D.GL.ScaleFactor", 4);
    cfg.SetBool("3D.GL.BetterPolygons", true);
}

void MelonPrimeInputConfig::on_metroidSetVideoQualityToHigh_clicked()
{
    auto& cfg = emuInstance->getGlobalConfig();
    cfg.SetBool("Screen.UseGL", true);
    cfg.SetBool("Screen.VSync", false);
    cfg.SetInt("Screen.VSyncInterval", 1);
    cfg.SetInt("3D.Renderer", renderer3D_OpenGL);
    cfg.SetBool("3D.Soft.Threaded", true);
    cfg.SetInt("3D.GL.ScaleFactor", 4);
    cfg.SetBool("3D.GL.BetterPolygons", true);
}

void MelonPrimeInputConfig::on_metroidSetVideoQualityToHigh2_clicked()
{
#ifdef __APPLE__ // scatter-budget-exempt: video-quality preset UI gate, not input dispatch
    // Defense in depth: the button is disabled on macOS, but guard the slot
    // itself in case it is ever invoked directly (auto-connect, future
    // callers, etc). macOS OpenGL does not support the compute renderer.
    return;
#else
    auto& cfg = emuInstance->getGlobalConfig();
    cfg.SetBool("Screen.UseGL", true);
    cfg.SetBool("Screen.VSync", false);
    cfg.SetInt("Screen.VSyncInterval", 1);
    cfg.SetInt("3D.Renderer", renderer3D_OpenGLCompute);
    cfg.SetBool("3D.Soft.Threaded", true);
    cfg.SetInt("3D.GL.ScaleFactor", 4);
    cfg.SetBool("3D.GL.BetterPolygons", true);
#endif
}

#if defined(__APPLE__) && defined(MELONPRIME_ENABLE_METAL) // scatter-budget-exempt: native Metal preset UI, not input dispatch
void MelonPrimeInputConfig::on_metroidSetVideoQualityToMetal_clicked()
{
    if (!MelonPrime::Metal::SupportsRequiredBaseline())
        return;

    auto& cfg = emuInstance->getGlobalConfig();
    cfg.SetBool("Screen.UseGL", false);
    cfg.SetBool("Screen.VSync", false);
    cfg.SetInt("Screen.VSyncInterval", 1);
    cfg.SetInt("3D.Renderer", renderer3D_Metal);
    cfg.SetBool("3D.Soft.Threaded", true);
    cfg.SetInt("3D.GL.ScaleFactor", 4);
    cfg.SetBool("3D.GL.BetterPolygons", true);
    cfg.SetBool("3D.GL.HiresCoordinates", true);
}

void MelonPrimeInputConfig::on_metroidSetVideoQualityToMetalCompute_clicked()
{
    if (!MelonPrime::Metal::SupportsRequiredBaseline())
        return;

    auto& cfg = emuInstance->getGlobalConfig();
    cfg.SetBool("Screen.UseGL", false);
    cfg.SetBool("Screen.VSync", false);
    cfg.SetInt("Screen.VSyncInterval", 1);
    cfg.SetInt("3D.Renderer", renderer3D_MetalCompute);
    cfg.SetBool("3D.Soft.Threaded", true);
    cfg.SetInt("3D.GL.ScaleFactor", 4);
    cfg.SetBool("3D.GL.BetterPolygons", true);
    cfg.SetBool("3D.GL.HiresCoordinates", true);
}
#endif

void MelonPrimeInputConfig::on_cbMetroidEnableSnapTap_stateChanged(int state)
{
    auto& cfg = emuInstance->getGlobalConfig();
    cfg.SetBool(MelonPrime::CfgKey::SnapTap, state != 0);
}

void MelonPrimeInputConfig::on_cbMetroidUnlockAll_stateChanged(int state)
{
    auto& cfg = emuInstance->getGlobalConfig();
    cfg.SetBool(MelonPrime::CfgKey::DataUnlock, state != 0);
}

void MelonPrimeInputConfig::on_cbMetroidApplyHeadphone_stateChanged(int state)
{
    auto& cfg = emuInstance->getGlobalConfig();
    cfg.SetBool(MelonPrime::CfgKey::Headphone, state != 0);
}

void MelonPrimeInputConfig::on_cbMetroidUseFirmwareName_stateChanged(int state)
{
    auto& cfg = emuInstance->getGlobalConfig();
    cfg.SetBool(MelonPrime::CfgKey::UseFwName, state != 0);
}

void MelonPrimeInputConfig::on_cbMetroidEnableCustomHud_stateChanged(int state)
{
    auto& cfg = emuInstance->getLocalConfig();
    cfg.SetBool(MP_HUD_PROP_KEY_CustomHUD, state != 0);
}

void MelonPrimeInputConfig::on_cbMetroidHudCrosshairHighRes_stateChanged(int state)
{
    auto& cfg = emuInstance->getLocalConfig();
    cfg.SetBool(MP_HUD_PROP_KEY_HudCrosshairHighRes, state != 0);
}

void MelonPrimeInputConfig::on_cbMetroidHudCrosshairDeadbandEnable_stateChanged(int state)
{
    auto& cfg = emuInstance->getLocalConfig();
    cfg.SetBool(MP_HUD_PROP_KEY_HudCrosshairDeadbandEnable, state != 0);
}

void MelonPrimeInputConfig::on_dsbMetroidHudCrosshairDeadband_valueChanged(double value)
{
    auto& cfg = emuInstance->getLocalConfig();
    cfg.SetDouble(MP_HUD_PROP_KEY_HudCrosshairDeadband, value);
}

void MelonPrimeInputConfig::on_cbMetroidEnableStylusMode_stateChanged(int state)
{
    updateAimControlsForStylusMode(state != 0);
}

void MelonPrimeInputConfig::on_cbMetroidEnableStylusDirectAimWhileTouching_stateChanged(int)
{
    updateAimControlsForStylusMode(ui->cbMetroidEnableStylusMode->isChecked());
}

void MelonPrimeInputConfig::on_cbMetroidEnableStylusDirectAimAllowTabletInput_stateChanged(int)
{
    updateAimControlsForStylusMode(ui->cbMetroidEnableStylusMode->isChecked());
}

void MelonPrimeInputConfig::on_cbMetroidEnableTouchScreenAimOnly_stateChanged(int)
{
    // Refresh the sub-option, which is only meaningful while this one is on.
    updateAimControlsForStylusMode(ui->cbMetroidEnableStylusMode->isChecked());
}

void MelonPrimeInputConfig::on_cbMetroidDisableMphAimSmoothing_stateChanged(int)
{
    updateAimControlsForStylusMode(ui->cbMetroidEnableStylusMode->isChecked());
}

void MelonPrimeInputConfig::on_cbMetroidExpandStageMatrix_stateChanged(int state)
{
    const bool checked = (state == Qt::Checked);
    ui->cbMetroidExpandStageMatrixExtra->setEnabled(checked);
    if (!checked)
        ui->cbMetroidExpandStageMatrixExtra->setChecked(false);
}

void MelonPrimeInputConfig::updateLowHpWarningControls(int mode)
{
    // Mode: 0=Disabled, 1=Fixed, 2=Per Damage, 3=Auto Scale
    const bool fixed     = (mode == 1);
    const bool perDamage = (mode == 2);
    const bool autoScale = (mode == 3);
    ui->lblMetroidLowHpWarningFixed->setEnabled(fixed);
    ui->spinMetroidLowHpWarningFixed->setEnabled(fixed);
    ui->lblMetroidLowHpWarningLow->setEnabled(perDamage);
    ui->spinMetroidLowHpWarningLow->setEnabled(perDamage);
    ui->lblMetroidLowHpWarningMedium->setEnabled(perDamage);
    ui->spinMetroidLowHpWarningMedium->setEnabled(perDamage);
    ui->lblMetroidLowHpWarningHigh->setEnabled(perDamage);
    ui->spinMetroidLowHpWarningHigh->setEnabled(perDamage);
    ui->lblMetroidLowHpWarningAutoBase->setEnabled(autoScale);
    ui->spinMetroidLowHpWarningAutoBase->setEnabled(autoScale);
}

void MelonPrimeInputConfig::on_comboMetroidLowHpWarningMode_currentIndexChanged(int index)
{
    updateLowHpWarningControls(index);
}

void MelonPrimeInputConfig::on_btnEditHudLayout_clicked()
{
    applyVisualPreview();
#ifdef MELONPRIME_CUSTOM_HUD
    if (auto* thread = emuInstance->getEmuThread()) {
        if (auto* core = thread->GetMelonPrimeCore())
            MelonPrime::CustomHud_EnterEditMode(
                core->HudConfigState(), emuInstance, emuInstance->getLocalConfig());
    }
    // Opening this dialog paused emulation and froze the screen panel. The
    // editor is drawn by and clicked on the panel itself, so it needs the panel
    // presenting again and the aim cursor released for the rest of this
    // settings session (undone in MainWindow::onInputConfigFinished).
    if (auto* window = emuInstance->getMainWindow())
        window->setHudEditModeActive(true);
#endif
    if (InputConfigDialog::currentDlg)
        InputConfigDialog::currentDlg->hide();
}


// HUD widget descriptors

namespace {

#include "MelonPrimeInputConfigHudTables.inc"

#include "MelonPrimeInputConfigHudPreviews.inc"

} // anonymous namespace


void MelonPrimeInputConfig::invalidateHudAndRefreshPreviews()
{
#ifdef MELONPRIME_CUSTOM_HUD
    if (auto* thread = emuInstance->getEmuThread()) {
        if (auto* core = thread->GetMelonPrimeCore()) {
            MelonPrime::CustomHud_InvalidateConfigCache(core->HudConfigState());
            // The settings dialog writes the shared local config from the GUI
            // thread. Keep the emulation-side runtime reload contract in sync
            // with saveConfig(), so the real top-screen HUD observes the
            // change while the dialog's live presentation is active.
            core->NotifyConfigChanged();
        }
    }
#endif
    for (auto* pw : m_hudPreviews) pw->update();
}

void MelonPrimeInputConfig::setupCustomHudWidgets(Config::Table& instcfg)
{
    if (ui->comboMetroidOnScreenEditStyle) {
        ui->comboMetroidOnScreenEditStyle->setItemData(
            0, static_cast<int>(MelonPrime::OnScreenEditStyle::Classic));
        ui->comboMetroidOnScreenEditStyle->setItemData(
            1, static_cast<int>(MelonPrime::OnScreenEditStyle::Retro));
        SetComboCurrentData(
            ui->comboMetroidOnScreenEditStyle,
            static_cast<int>(MelonPrime::NormalizeOnScreenEditStyle(
                instcfg.GetInt(MelonPrime::CfgKey::OnScreenEditStyle))));
    }
#include "MelonPrimeInputConfigCustomHudBuild.inc"
}


#include "MelonPrimeInputConfigCustomHudCode.inc"

void MelonPrimeInputConfig::refreshAfterHudEditSave()
{
    // Edit HUD Layout wrote directly to config. Reload all widget values so
    // that clicking OK in the settings dialog doesn't overwrite the new positions.
    if (!visualSnapshotTargetsAlive())
        return;

    auto& cfg = emuInstance->getLocalConfig();
    m_applyPreviewEnabled = false;
    if (ui->comboMetroidOnScreenEditStyle) {
        const QSignalBlocker blocker(ui->comboMetroidOnScreenEditStyle);
        SetComboCurrentData(
            ui->comboMetroidOnScreenEditStyle,
            static_cast<int>(MelonPrime::NormalizeOnScreenEditStyle(
                cfg.GetInt(MelonPrime::CfgKey::OnScreenEditStyle))));
    }
    for (auto& [key, widget] : m_hudWidgets) {
        if (!widget)
            continue;
        widget->blockSignals(true);
        if (auto* cb = qobject_cast<QCheckBox*>(widget.data()))
            cb->setChecked(cfg.GetBool(key));
        else if (auto* slider = qobject_cast<QSlider*>(widget.data())) {
            slider->setValue(static_cast<int>(std::lround(
                std::clamp(cfg.GetDouble(key), 0.0, 1.0) * 100.0)));
            if (auto* valueLabel = slider->parentWidget()->findChild<QLabel*>(
                    slider->objectName() + QStringLiteral("_value")))
                valueLabel->setText(QStringLiteral("%1%").arg(slider->value()));
        }
        else if (auto* sb = qobject_cast<QSpinBox*>(widget.data()))
            sb->setValue(cfg.GetInt(key));
        else if (auto* dsb = qobject_cast<QDoubleSpinBox*>(widget.data()))
            dsb->setValue(cfg.GetDouble(key));
        else if (auto* le = qobject_cast<QLineEdit*>(widget.data()))
            le->setText(QString::fromStdString(cfg.GetString(key)));
        else if (auto* fc = qobject_cast<QFontComboBox*>(widget.data()))   // before QComboBox: stores family string
            fc->setCurrentFont(QFont(QString::fromStdString(cfg.GetString(key))));
        else if (auto* combo = qobject_cast<QComboBox*>(widget.data()))
            combo->setCurrentIndex(cfg.GetInt(key));
        widget->blockSignals(false);
    }
    m_applyPreviewEnabled = true;
    snapshotVisualConfig();
}
