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

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <inttypes.h>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <regex>
#include "toml/toml.hpp"

#include "Platform.h"
#include "Config.h"
#include "ScreenLayout.h"
#include "main.h"

#ifdef MELONPRIME_DS
#include "MelonPrimeDef.h"
#include "MelonPrimeAimScale.h"
#include <limits>
#include "MelonPrimeHudPropSchema.inc"
#endif

using namespace std::string_literals;


namespace Config
{
    using namespace melonDS;

#ifdef MELONPRIME_DS
#define MP_HUD_DEFAULT_ENTRY(identifier, key, cfgType, defaultExpr, uiMin, uiMax, uiStep, label, uiKind, surfaceMask, flags) \
        {"Instance*." key, defaultExpr},
#endif


    const char* kConfigFile = "melonDS.toml";

    const char* kLegacyConfigFile = "melonDS.ini";
    const char* kLegacyUniqueConfigFile = "melonDS.%d.ini";

    toml::value RootTable;

    DefaultList<int> DefaultInts =
    {
        {"Instance*.Keyboard", -1},
        {"Instance*.Keyboard.HK_FullscreenToggle", Qt::Key_F11},
        {"Instance*.Joystick", -1},
        {"Instance*.Window*.Width", 256},
        {"Instance*.Window*.Height", 384},
        {"Screen.VSyncInterval", 1},
    #ifdef MELONPRIME_DS
        {"3D.Renderer", renderer3D_OpenGL}, // melonPrimeDS defaults
        {"3D.GL.ScaleFactor", 4},           // melonPrimeDS defaults
        {MelonPrime::CfgKey::NvidiaReflexMode, 1}, // NVIDIA recommended default: Reflex On
        // Developer experiments are opt-in. Compatibility keeps the existing
        // host limiter and DXGI waitable-object pacing authoritative.
        {MelonPrime::CfgKey::IntelXeLLPacingPolicy, 0},
        // 0=telemetry only; behavioural WSI pacing is an explicit A/B opt-in.
        {MelonPrime::CfgKey::VulkanPresentPacingPolicy, 0},
    #else
        {"3D.Renderer", renderer3D_Software},
        {"3D.GL.ScaleFactor", 1},
    #endif
    #ifdef JIT_ENABLED
        {"JIT.MaxBlockSize", 32},
    #endif
        {"Instance*.Firmware.Language", 1},
        {"Instance*.Firmware.BirthdayMonth", 1},
        {"Instance*.Firmware.BirthdayDay", 1},
        {"MP.AudioMode", 1},
        {"MP.RecvTimeout", 25},
        {"Instance*.Audio.Volume", 256},
        {"Mic.InputType", 1},
        {"Mouse.HideSeconds", 5},
        {"Instance*.DSi.Battery.Level", 0xF},
    #ifdef GDBSTUB_ENABLED
        {"Instance*.Gdb.ARM7.Port", 3334},
        {"Instance*.Gdb.ARM9.Port", 3333},
    #endif
        {"LAN.HostNumPlayers", 16},

    #ifdef MELONPRIME_DS
        /* MelonPrimeDS { */ // Sensitivity & Custom Hotkeys
        {"Instance*.Metroid.Sensitivity.Aim", 63},
        {"Instance*.Metroid.Sensitivity.AimYAxisScaleMode", static_cast<int>(MelonPrime::AimScale::Mode::Equal)},
        {"Instance*.Metroid.Sensitivity.MorphBoostMouse", 100}, // legacy V7-V10 percentage key
        {"Instance*.Metroid.Input.MorphBoostSwipeDistance", 90}, // MELONPRIME_MORPH_BOOST_REQUIRED_MOVEMENT_V11
        {"Instance*.Metroid.Aim.ZoomScale.Percent", 75},
        {"Instance*.Metroid.Volume.SFX", 9},
        {"Instance*.Metroid.Volume.Music", 9},
        {"Instance*.Metroid.Screen.SyncMode", 0},
        {"Instance*.Metroid.UI.MenuLanguage", -1}, // -1=OS default, otherwise MenuLangId
        {"Instance*.Metroid.UI.OnScreenEditStyle", static_cast<int>(MelonPrime::OnScreenEditStyle::Classic)},
        {"Instance*.Metroid.Aim.NativeHookMode", 0},
        {"Instance*.Metroid.Aim.LowLatencyMode", 0},
        {"Instance*.Metroid.Aim.MoonLikeAimNormalStepQ12", 0x0165},
        {"Instance*.Metroid.Aim.MoonLikeAimFastStepQ12", 0x058F},
        {"Instance*.Metroid.Aim.MoonLikeAimFastThresholdQ12", 0x042E},
        {"Instance*.Metroid.Input.WeaponSwitchMethod", 0},
        {"Instance*.Metroid.Input.AltFormTransformMethod", 0},
        {"Instance*.Metroid.Input.BipedFireMethod", 0},
        {"Instance*.Metroid.Input.ZoomMethod", 0},
        {"Instance*.Metroid.HunterLicense.Hunter.Selected", 0},
        {"Instance*.Metroid.HunterLicense.Color.Selected", 0},
        {"Instance*.Keyboard.HK_MetroidMoveForward",       Qt::Key_W},
        {"Instance*.Keyboard.HK_MetroidMoveBack",          Qt::Key_S},
        {"Instance*.Keyboard.HK_MetroidMoveLeft",          Qt::Key_A},
        {"Instance*.Keyboard.HK_MetroidMoveRight",         Qt::Key_D},
        {"Instance*.Keyboard.HK_MetroidJump",              Qt::Key_Space},
        {"Instance*.Keyboard.HK_MetroidMorphBall",         Qt::Key_Control},
        {"Instance*.Keyboard.HK_MetroidZoom",              (int)Qt::RightButton | (int)0xF0000000},
        {"Instance*.Keyboard.HK_MetroidHoldMorphBallBoost",Qt::Key_Shift},
        {"Instance*.Keyboard.HK_MetroidScanVisor",         Qt::Key_C},
        {"Instance*.Keyboard.HK_MetroidUILeft",            Qt::Key_Z},
        {"Instance*.Keyboard.HK_MetroidUIRight",           Qt::Key_X},
        {"Instance*.Keyboard.HK_MetroidUIOk",              Qt::Key_F},
        {"Instance*.Keyboard.HK_MetroidUIYes",             Qt::Key_G},
        {"Instance*.Keyboard.HK_MetroidUINo",              Qt::Key_H},
        {"Instance*.Keyboard.HK_MetroidShootScan",         (int)Qt::LeftButton | (int)0xF0000000},
        {"Instance*.Keyboard.HK_MetroidStylusTouch",       (int)Qt::LeftButton | (int)0xF0000000},
        {"Instance*.Keyboard.HK_MetroidScanShoot",         Qt::Key_V},
        {"Instance*.Keyboard.HK_MetroidScanShootStylus",   Qt::Key_V},
        {"Instance*.Keyboard.HK_MetroidWeaponBeam",        (int)Qt::ExtraButton2 | (int)0xF0000000},
        {"Instance*.Keyboard.HK_MetroidWeaponMissile",     (int)Qt::ExtraButton1 | (int)0xF0000000},
        {"Instance*.Keyboard.HK_MetroidWeaponSpecial",     Qt::Key_R},
        {"Instance*.Keyboard.HK_MetroidWeaponNext",        Qt::Key_J},
        {"Instance*.Keyboard.HK_MetroidWeaponPrevious",    Qt::Key_K},
        // Preserve legacy wheel→weapon direction: physical wheel down = next,
        // wheel up = previous (was wheelSteps < 0 → next).
        {"Instance*.Keyboard.HK_MetroidWeaponNextSecondary",
            MelonPrime::InputKey::MouseWheelDown},
        {"Instance*.Keyboard.HK_MetroidWeaponPreviousSecondary",
            MelonPrime::InputKey::MouseWheelUp},
        {"Instance*.Keyboard.HK_MetroidWeapon1",           Qt::Key_1},
        {"Instance*.Keyboard.HK_MetroidWeapon2",           Qt::Key_2},
        {"Instance*.Keyboard.HK_MetroidWeapon3",           Qt::Key_3},
        {"Instance*.Keyboard.HK_MetroidWeapon4",           Qt::Key_4},
        {"Instance*.Keyboard.HK_MetroidWeapon5",           Qt::Key_5},
        {"Instance*.Keyboard.HK_MetroidWeapon6",           Qt::Key_6},
        {"Instance*.Keyboard.HK_MetroidWeaponCheck",       Qt::Key_Y},
        {"Instance*.Keyboard.HK_MetroidMenu",              Qt::Key_Tab},
        {"Instance*.Keyboard.HK_MetroidIngameSensiUp",     Qt::Key_PageUp},
        {"Instance*.Keyboard.HK_MetroidIngameSensiDown",   Qt::Key_PageDown},
        /* MelonPrimeDS } */

        /* MelonPrimeDS Visual int defaults are generated from MelonPrimeHudPropSchema.inc. */
        MP_HUD_PROP_SCHEMA_INT(MP_HUD_DEFAULT_ENTRY)
        /* Low HP warning threshold (Mode: 0=Disabled,1=Fixed,2=Per Damage,3=Auto Scale) */
        {"Instance*.Metroid.LowHpWarning.Mode",                0},
        {"Instance*.Metroid.LowHpWarning.Fixed",              25},
        {"Instance*.Metroid.LowHpWarning.Low",               20},
        {"Instance*.Metroid.LowHpWarning.Medium",            30},
        {"Instance*.Metroid.LowHpWarning.High",              40},
        {"Instance*.Metroid.LowHpWarning.AutoBase",          30},
    #endif
    };

    RangeList IntRanges =
    {
        {"Emu.ConsoleType", {0, 1}},
        {"3D.Renderer", {0, renderer3D_Max - 1}},
        {"Screen.VSyncInterval", {1, 20}},
        {"3D.GL.ScaleFactor", {1, 16}},
    #ifdef MELONPRIME_DS
        {MelonPrime::CfgKey::NvidiaReflexMode, {0, 2}},
        {MelonPrime::CfgKey::IntelXeLLPacingPolicy, {0, 4}},
        {MelonPrime::CfgKey::VulkanPresentPacingPolicy, {0, 4}},
    #endif
        {"Audio.Interpolation", {0, 4}},
        {"Instance*.Audio.Volume", {0, 256}},
        {"Mic.InputType", {0, micInputType_MAX - 1}},
        {"Instance*.Window*.ScreenRotation", {0, screenRot_MAX - 1}},
        {"Instance*.Window*.ScreenGap", {0, 500}},
        {"Instance*.Window*.ScreenLayout", {0, screenLayout_MAX - 1}},
        {"Instance*.Window*.ScreenSizing", {0, screenSizing_MAX - 1}},
        {"Instance*.Window*.ScreenAspectTop", {0, AspectRatiosNum - 1}},
        {"Instance*.Window*.ScreenAspectBot", {0, AspectRatiosNum - 1}},
        {"MP.AudioMode", {0, 2}},
        {"LAN.HostNumPlayers", {2, 16}},

    #ifdef MELONPRIME_DS
        /* MelonPrimeDS. this is not for input. this is for loading. */
        {"Instance*.Metroid.Sensitivity.Aim", {0,99999}},
        {"Instance*.Metroid.Sensitivity.MorphBoostMouse", {0,9000}}, // legacy V7-V10 percentage range
        {"Instance*.Metroid.Input.MorphBoostSwipeDistance", {1,46339}}, // MELONPRIME_MORPH_BOOST_REQUIRED_MOVEMENT_V11 // MELONPRIME_MORPH_BOOST_MODE_CONTROLS_V14
        {"Instance*.Metroid.Aim.ZoomScale.Percent", {10,300}},
        {"Instance*.Metroid.Volume.Music", {0,9}},
        {"Instance*.Metroid.Volume.SFX", {0,9}},
        {"Instance*.Metroid.Aim.LowLatencyMode", {0,3}},
        {"Instance*.Metroid.Aim.MoonLikeAimNormalStepQ12", {1,8192}},
        {"Instance*.Metroid.Aim.MoonLikeAimFastStepQ12", {1,8192}},
        {"Instance*.Metroid.Aim.MoonLikeAimFastThresholdQ12", {1,8192}},
        {"Instance*.Metroid.Input.WeaponSwitchMethod", {0,2}},
        {"Instance*.Metroid.Input.AltFormTransformMethod", {0,2}},
        {"Instance*.Metroid.Input.BipedFireMethod", {0,1}},
        {"Instance*.Metroid.Input.ZoomMethod", {0,3}},
        //{"Instance*.Metroid.Sensitivity.Mph", {-5,155}},
        //{"Instance*.Metroid.Sensitivity.AimYAxisScale", {0.000001,100.000000}},
    #endif
    };

    DefaultList<bool> DefaultBools =
    {
    #ifdef MELONPRIME_DS
        {"Screen.Filter", false}, // melonPrimeDS defaults
        {"Screen.UseGL", true},   // melonPrimeDS defaults
    #else
        {"Screen.Filter", true},
    #endif
        {"3D.Soft.Threaded", true},
    #ifdef MELONPRIME_DS
        // Keep menu and other non-match screens on the software renderer when
        // requested. Vulkan enables this behavior at runtime without changing
        // the saved preference.
        {"3D.ForceSoftwareOutsideMatch", false},
        {MelonPrime::CfgKey::AmdAntiLag2Enabled, true},
        {MelonPrime::CfgKey::IntelXeLLEnabled, false},
    #endif
    #ifdef MELONPRIME_DS
        {"3D.GL.BetterPolygons", true}, // melonPrimeDS Added
    #endif
        {"3D.GL.HiresCoordinates", true},
        {"LimitFPS", true},
        {"Instance*.Window*.ShowOSD", true},
        {"Emu.DirectBoot", true},
        {"Instance*.DS.Battery.LevelOkay", true},
        {"Instance*.DSi.Battery.Charging", true},
    #ifdef MELONPRIME_DS
        {"JIT.Enable", true}, // melonPrimeDS Added
    #endif
    #ifdef JIT_ENABLED
        {"JIT.BranchOptimisations", true},
        {"JIT.LiteralOptimisations", true},
    #ifndef __APPLE__
        {"JIT.FastMemory", true},
    #endif
    #endif
        {"DSi.DSP.HLE", true},
        {"Instance*.RTC.SyncToHost", true},

    #ifdef MELONPRIME_DS
        /* MelonPrimeDS { */
        {"Instance*.Metroid.Operation.SnapTap", false},
        {"Instance*.Metroid.Data.Unlock", false},
        {"Instance*.Metroid.Apply.Headphone", false},
        {"Instance*.Metroid.Use.Firmware.Name", false},
        {"Instance*.Metroid.HunterLicense.Hunter.Apply", false},
        {"Instance*.Metroid.HunterLicense.Color.Apply", false},
        {"Instance*.Metroid.Apply.SfxVolume", false},
        {"Instance*.Metroid.Apply.MusicVolume", false},
        {"Instance*.Metroid.Apply.joy2KeySupport", true},
        {"Instance*.Metroid.Enable.stylusMode", false},
        {"Instance*.Metroid.Enable.stylusDirectAimWhileTouching", false},
        {"Instance*.Metroid.Enable.stylusDirectAimAllowTabletInput", false},
        {"Instance*.Metroid.Enable.topScreenTouch", false},
        {"Instance*.Metroid.Enable.touchScreenAimOnly", false},
        {"Instance*.Metroid.Enable.touchScreenAimOnlySuspendForTransform", true},
        {"Instance*.Metroid.Enable.stylusHideCursorInGame", false},
        {"Instance*.Metroid.Enable.stylusConfineCursorToTopScreen", false},
        {"Instance*.Metroid.Enable.stylusHoldCursorAtCenterWhenNotClicking", false},
        {"Instance*.Metroid.Aim.Disable.MphAimSmoothing", false},
        {"Instance*.Metroid.Aim.Enable.Accumulator", false},
        {"Instance*.Metroid.Aim.ZoomScale.Enable", false},
        {"Instance*.Metroid.Aim.Enable.InstantAimFollow", false},
        {"Instance*.Metroid.Input.Enable.ImmediateInputEdgeOverlay", false},
        {"Instance*.Metroid.Aim.Enable.FpsCameraLock", false},
        {"Instance*.Metroid.Input.Enable.DirectAltFormTransform",    false},
        {"Instance*.Metroid.Input.MorphBoostSwipeEnabled", true}, // MELONPRIME_MORPH_BOOST_MODE_CONTROLS_V14
        {"Instance*.Metroid.Input.MorphBoostCustomRawThreshold", false}, // MELONPRIME_MORPH_BOOST_MODE_CONTROLS_V14
        /* MelonPrimeDS Visual bool defaults are generated from MelonPrimeHudPropSchema.inc. */
        MP_HUD_PROP_SCHEMA_BOOL(MP_HUD_DEFAULT_ENTRY)
        {"Instance*.Metroid.BugFix.WifiBitset",        true},
        {"Instance*.Metroid.BugFix.WifiReconnect",     true},
        {"Instance*.Metroid.BugFix.FixShadowFreeze",   false},
        {"Instance*.Metroid.BugFix.FixNoxusBladePersistence", false},
        {"Instance*.Metroid.BugFix.UseFirmwareLanguage", false},
        {"Instance*.Metroid.GameFeature.ShowHeadshotOnline", false},
        {"Instance*.Metroid.GameFeature.ShowEnemyHpMeterOnline", false},
        {"Instance*.Metroid.GameFeature.ExpandStageMatrix", false},
        {"Instance*.Metroid.GameFeature.ExpandStageMatrixExtra", false},
        {"Instance*.Metroid.GameFeature.DisableDoubleDamageMultiplier", false},
        {"Instance*.Metroid.GameFeature.DamageNotifyPurple",            false},
        {"Instance*.Metroid.GameFeature.PowerUpPickupNoEffectPowerUps", false},
        {"Instance*.Metroid.GameFeature.PowerUpPickupNoEffectDoubleDamage", false},
        {"Instance*.Metroid.GameFeature.PowerUpPickupNoEffectCloak", false},
        {"Instance*.Metroid.GameFeature.PowerUpPickupNoEffectDeathalt", false},
        {"Instance*.Metroid.UI.SectionCrosshair",      false},
        {"Instance*.Metroid.UI.SectionInner",          false},
        {"Instance*.Metroid.UI.SectionOuter",          false},
        {"Instance*.Metroid.UI.SectionHpPos",          false},
        {"Instance*.Metroid.UI.SectionWpnPos",         false},
        {"Instance*.Metroid.UI.SectionWpnIcon",        false},
        {"Instance*.Metroid.UI.SectionHpGauge",        false},
        {"Instance*.Metroid.UI.SectionAmmoGauge",      false},
        {"Instance*.Metroid.UI.SectionMatchStatusScore", false},
        {"Instance*.Metroid.UI.SectionRankTime",       false},
        {"Instance*.Metroid.UI.SectionBombLeft",       false},
        {"Instance*.Metroid.UI.SectionBombLeftIcon",   false},
        {"Instance*.Metroid.UI.SectionInputSettings",  false},
        {"Instance*.Metroid.UI.SectionInputMethod",    false},
        {"Instance*.Metroid.UI.SectionScreenSync",     false},
        {"Instance*.Metroid.UI.SectionCursorClipSettings",  false},
        {"Instance*.Metroid.UI.SectionInGameApply",  false},
        {"Instance*.Metroid.UI.SectionInGameAspectRatio",  false},
        {"Instance*.Metroid.UI.SectionLowHpWarning",   false},
        {"Instance*.Metroid.UI.SectionSensitivity",    true},
        {"Instance*.Metroid.UI.SectionBugFix",         true},
        {"Instance*.Metroid.UI.SectionGameFeature",    true},
        {"Instance*.Metroid.UI.SectionDisableFeatures", true},
        {"Instance*.Metroid.UI.SectionPowerUpPickupEffects", true},
        {"Instance*.Metroid.UI.SectionGameplay",       true},
        {"Instance*.Metroid.UI.SectionVideo",          true},
        {"Instance*.Metroid.UI.SectionVolume",         true},
        {"Instance*.Metroid.UI.SectionLicense",        true},
        // Restore note: remove this entry if the DEVELOPER ONLY section is removed.
        {"Instance*.Metroid.UI.SectionDeveloperOnly",  false},
        {"Instance*.Metroid.UI.SectionHudWeaponInventoryHighlight",    false},
        {"Instance*.Metroid.UI.SectionHudWeaponInventoryOutline",      false},
        {"Instance*.Metroid.UI.SectionHudWeaponInventoryIconOutline", false},
        {"Instance*.Metroid.UI.SectionDisableDefaultHud",              false},
        /* MelonPrimeDS OSD Color section toggles { */
        {"Instance*.Metroid.UI.SectionOsdColor",         false},
        {"Instance*.Metroid.UI.SectionOsdH211",          false},
        {"Instance*.Metroid.UI.SectionOsdLostLives",     false},
        {"Instance*.Metroid.UI.SectionOsdKillDeath",     false},
        {"Instance*.Metroid.UI.SectionOsdReturnBase",    false},
        {"Instance*.Metroid.UI.SectionOsdNoAmmo",        false},
        {"Instance*.Metroid.UI.SectionOsdCowardDetect",  false},
        {"Instance*.Metroid.UI.SectionOsdAcquiringNode", false},
        {"Instance*.Metroid.UI.SectionOsdTurret",        false},
        {"Instance*.Metroid.UI.SectionOsdOctoReset",     false},
        {"Instance*.Metroid.UI.SectionOsdOctoDrop",      false},
        {"Instance*.Metroid.UI.SectionOsdOctoCond",      false},
        {"Instance*.Metroid.UI.SectionOsdOctoMissing",   false},
        /* MelonPrimeDS OSD Color section toggles } */
        /* MelonPrimeDS } */
    #endif
    };

    DefaultList<std::string> DefaultStrings =
    {
        {"DLDI.ImagePath",                  "dldi.bin"},
        {"DSi.SD.ImagePath",                "dsisd.bin"},
        {"Instance*.Firmware.Username",     "melonDS"},
    #ifdef MELONPRIME_DS
        /* MelonPrimeDS Visual string defaults are generated from MelonPrimeHudPropSchema.inc. */
        MP_HUD_PROP_SCHEMA_STRING(MP_HUD_DEFAULT_ENTRY)
    #endif
    };
  
    DefaultList<double> DefaultDoubles =
    {
        {"TargetFPS", 60.0},
        {"FastForwardFPS", 1000.0},
        {"SlowmoFPS", 30.0},
    #ifdef MELONPRIME_DS
        {"Instance*.Metroid.Sensitivity.Mph", -3.000},
        {"Instance*.Metroid.Sensitivity.AimYAxisScale", MelonPrime::AimScale::kEqual},
        {"Instance*.Metroid.Aim.Adjust", 0.010000},
        /* MelonPrimeDS Visual double defaults are generated from MelonPrimeHudPropSchema.inc. */
        MP_HUD_PROP_SCHEMA_DOUBLE(MP_HUD_DEFAULT_ENTRY)
    #endif
    };

#ifdef MELONPRIME_DS
#undef MP_HUD_DEFAULT_ENTRY
#endif

    /*
    struct LegacyEntry
        char Name[32];
        int Type;           // 0=int 1=bool 2=string 3=64bit int
        char TOMLPath[64];
        bool InstanceUnique; // whether the setting can exist individually for each instance in multiplayer

    */
    LegacyEntry LegacyFile[] =
    {
        {"Key_A",      0, "Keyboard.A", true},
        {"Key_B",      0, "Keyboard.B", true},
        {"Key_Select", 0, "Keyboard.Select", true},
        {"Key_Start",  0, "Keyboard.Start", true},
        {"Key_Right",  0, "Keyboard.Right", true},
        {"Key_Left",   0, "Keyboard.Left", true},
        {"Key_Up",     0, "Keyboard.Up", true},
        {"Key_Down",   0, "Keyboard.Down", true},
        {"Key_R",      0, "Keyboard.R", true},
        {"Key_L",      0, "Keyboard.L", true},
        {"Key_X",      0, "Keyboard.X", true},
        {"Key_Y",      0, "Keyboard.Y", true},

        {"Joy_A",      0, "Joystick.A", true},
        {"Joy_B",      0, "Joystick.B", true},
        {"Joy_Select", 0, "Joystick.Select", true},
        {"Joy_Start",  0, "Joystick.Start", true},
        {"Joy_Right",  0, "Joystick.Right", true},
        {"Joy_Left",   0, "Joystick.Left", true},
        {"Joy_Up",     0, "Joystick.Up", true},
        {"Joy_Down",   0, "Joystick.Down", true},
        {"Joy_R",      0, "Joystick.R", true},
        {"Joy_L",      0, "Joystick.L", true},
        {"Joy_X",      0, "Joystick.X", true},
        {"Joy_Y",      0, "Joystick.Y", true},

        {"HKKey_Lid",                 0, "Keyboard.HK_Lid", true},
        {"HKKey_Mic",                 0, "Keyboard.HK_Mic", true},
        {"HKKey_Pause",               0, "Keyboard.HK_Pause", true},
        {"HKKey_Reset",               0, "Keyboard.HK_Reset", true},
        {"HKKey_FastForward",         0, "Keyboard.HK_FastForward", true},
        {"HKKey_FastForwardToggle",   0, "Keyboard.HK_FrameLimitToggle", true},
        {"HKKey_FullscreenToggle",    0, "Keyboard.HK_FullscreenToggle", true},
        {"HKKey_SwapScreens",         0, "Keyboard.HK_SwapScreens", true},
        {"HKKey_SwapScreenEmphasis",  0, "Keyboard.HK_SwapScreenEmphasis", true},
        {"HKJoy_SolarSensorDecrease", 0, "Joystick.HK_SolarSensorDecrease", true},
        {"HKJoy_SolarSensorIncrease", 0, "Joystick.HK_SolarSensorIncrease", true},


    #ifdef MELONPRIME_DS
        // melonPrimeDS
        {"HKKey_MetroidMoveForward",       0, "Keyboard.HK_MetroidMoveForward",        true},
        {"HKKey_MetroidMoveBack",          0, "Keyboard.HK_MetroidMoveBack",           true},
        {"HKKey_MetroidMoveLeft",          0, "Keyboard.HK_MetroidMoveLeft",           true},
        {"HKKey_MetroidMoveRight",         0, "Keyboard.HK_MetroidMoveRight",          true},

        {"HKKey_MetroidJump",              0, "Keyboard.HK_MetroidJump",               true},

        {"HKKey_MetroidMorphBall",         0, "Keyboard.HK_MetroidMorphBall",          true},
        {"HKKey_MetroidZoom",              0, "Keyboard.HK_MetroidZoom",               true},
        {"HKKey_MetroidHoldMorphBallBoost",0, "Keyboard.HK_MetroidHoldMorphBallBoost", true},

        {"HKKey_MetroidScanVisor",         0, "Keyboard.HK_MetroidScanVisor",          true},

        {"HKKey_MetroidUILeft",            0, "Keyboard.HK_MetroidUILeft",             true},
        {"HKKey_MetroidUIRight",           0, "Keyboard.HK_MetroidUIRight",            true},
        {"HKKey_MetroidUIOk",              0, "Keyboard.HK_MetroidUIOk",               true},
        {"HKKey_MetroidUIYes",             0, "Keyboard.HK_MetroidUIYes",              true},
        {"HKKey_MetroidUINo",              0, "Keyboard.HK_MetroidUINo",               true},

        {"HKKey_MetroidShootScan",         0, "Keyboard.HK_MetroidShootScan",          true},
        {"HKKey_MetroidStylusTouch",       0, "Keyboard.HK_MetroidStylusTouch",        true},
        {"HKKey_MetroidScanShoot",         0, "Keyboard.HK_MetroidScanShoot",          true},
        {"HKKey_MetroidScanShootStylus",   0, "Keyboard.HK_MetroidScanShootStylus",    true},

        {"HKKey_MetroidWeaponBeam",        0, "Keyboard.HK_MetroidWeaponBeam",         true},
        {"HKKey_MetroidWeaponMissile",     0, "Keyboard.HK_MetroidWeaponMissile",      true},
        {"HKKey_MetroidWeaponSpecial",     0, "Keyboard.HK_MetroidWeaponSpecial",      true},
        {"HKKey_MetroidWeaponNext",        0, "Keyboard.HK_MetroidWeaponNext",         true},
        {"HKKey_MetroidWeaponPrevious",    0, "Keyboard.HK_MetroidWeaponPrevious",     true},
        {"HKKey_MetroidWpnNextSec",  0, "Keyboard.HK_MetroidWeaponNextSecondary",     true},
        {"HKKey_MetroidWpnPrevSec",  0, "Keyboard.HK_MetroidWeaponPreviousSecondary", true},
        {"HKKey_MetroidWeapon1",           0, "Keyboard.HK_MetroidWeapon1",            true},
        {"HKKey_MetroidWeapon2",           0, "Keyboard.HK_MetroidWeapon2",            true},
        {"HKKey_MetroidWeapon3",           0, "Keyboard.HK_MetroidWeapon3",            true},
        {"HKKey_MetroidWeapon4",           0, "Keyboard.HK_MetroidWeapon4",            true},
        {"HKKey_MetroidWeapon5",           0, "Keyboard.HK_MetroidWeapon5",            true},
        {"HKKey_MetroidWeapon6",           0, "Keyboard.HK_MetroidWeapon6",            true},
        {"HKKey_MetroidWeaponCheck",       0, "Keyboard.HK_MetroidWeaponCheck",        true},

        {"HKKey_MetroidMenu",              0, "Keyboard.HK_MetroidMenu",               true},
        {"HKKey_MetroidIngameSensiUp",     0, "Keyboard.HK_MetroidIngameSensiUp",      true},
        {"HKKey_MetroidIngameSensiDown",   0, "Keyboard.HK_MetroidIngameSensiDown",    true},
    #endif

        // not metroid

        {"HKKey_FrameStep",           0, "Keyboard.HK_FrameStep", true},
        {"HKKey_PowerButton",         0, "Keyboard.HK_PowerButton", true},
        {"HKKey_VolumeUp",            0, "Keyboard.HK_VolumeUp", true},
        {"HKKey_VolumeDown",          0, "Keyboard.HK_VolumeDown", true},
        {"HKKey_GuitarGripGreen",     0, "Keyboard.HK_GuitarGripGreen", true},
        {"HKKey_GuitarGripRed",       0, "Keyboard.HK_GuitarGripRed", true},
        {"HKKey_GuitarGripYellow",    0, "Keyboard.HK_GuitarGripYellow", true},
        {"HKKey_GuitarGripBlue",      0, "Keyboard.HK_GuitarGripBlue", true},

        {"HKJoy_Lid",                 0, "Joystick.HK_Lid", true},
        {"HKJoy_Mic",                 0, "Joystick.HK_Mic", true},
        {"HKJoy_Pause",               0, "Joystick.HK_Pause", true},
        {"HKJoy_Reset",               0, "Joystick.HK_Reset", true},
        {"HKJoy_FastForward",         0, "Joystick.HK_FastForward", true},
        {"HKJoy_FastForwardToggle",   0, "Joystick.HK_FrameLimitToggle", true},
        {"HKJoy_FullscreenToggle",    0, "Joystick.HK_FullscreenToggle", true},
        {"HKJoy_SwapScreens",         0, "Joystick.HK_SwapScreens", true},
        {"HKJoy_SwapScreenEmphasis",  0, "Joystick.HK_SwapScreenEmphasis", true},
        {"HKJoy_SolarSensorDecrease", 0, "Joystick.HK_SolarSensorDecrease", true},
        {"HKJoy_SolarSensorIncrease", 0, "Joystick.HK_SolarSensorIncrease", true},

    #ifdef MELONPRIME_DS
        // melonPrimeDS
        { "HKJoy_MetroidMoveForward",       0, "Joystick.HK_MetroidMoveForward",        true},
        { "HKJoy_MetroidMoveBack",          0, "Joystick.HK_MetroidMoveBack",           true},
        { "HKJoy_MetroidMoveLeft",          0, "Joystick.HK_MetroidMoveLeft",           true},
        { "HKJoy_MetroidMoveRight",         0, "Joystick.HK_MetroidMoveRight",          true},

        { "HKJoy_MetroidJump",              0, "Joystick.HK_MetroidJump",               true},

        { "HKJoy_MetroidMorphBall",         0, "Joystick.HK_MetroidMorphBall",          true},
        { "HKJoy_MetroidZoom",              0, "Joystick.HK_MetroidZoom",               true},
        { "HKJoy_MetroidHoldMorphBallBoost",0, "Joystick.HK_MetroidHoldMorphBallBoost", true},

        { "HKJoy_MetroidScanVisor",         0, "Joystick.HK_MetroidScanVisor",          true},

        { "HKJoy_MetroidUILeft",            0, "Joystick.HK_MetroidUILeft",             true},
        { "HKJoy_MetroidUIRight",           0, "Joystick.HK_MetroidUIRight",            true},
        { "HKJoy_MetroidUIOk",              0, "Joystick.HK_MetroidUIOk",               true},
        { "HKJoy_MetroidUIYes",             0, "Joystick.HK_MetroidUIYes",              true},
        { "HKJoy_MetroidUINo",              0, "Joystick.HK_MetroidUINo",               true},

        { "HKJoy_MetroidShootScan",         0, "Joystick.HK_MetroidShootScan",          true},
        { "HKJoy_MetroidStylusTouch",       0, "Joystick.HK_MetroidStylusTouch",        true},
        { "HKJoy_MetroidScanShoot",         0, "Joystick.HK_MetroidScanShoot",          true},
        { "HKJoy_MetroidScanShootStylus",   0, "Joystick.HK_MetroidScanShootStylus",    true},

        { "HKJoy_MetroidWeaponBeam",        0, "Joystick.HK_MetroidWeaponBeam",         true},
        { "HKJoy_MetroidWeaponMissile",     0, "Joystick.HK_MetroidWeaponMissile",      true},
        { "HKJoy_MetroidWeaponSpecial",     0, "Joystick.HK_MetroidWeaponSpecial",      true},
        { "HKJoy_MetroidWeaponNext",        0, "Joystick.HK_MetroidWeaponNext",         true},
        { "HKJoy_MetroidWeaponPrevious",    0, "Joystick.HK_MetroidWeaponPrevious",     true},
        { "HKJoy_MetroidWpnNextSec", 0, "Joystick.HK_MetroidWeaponNextSecondary",     true},
        { "HKJoy_MetroidWpnPrevSec", 0, "Joystick.HK_MetroidWeaponPreviousSecondary", true},
        { "HKJoy_MetroidWeapon1",           0, "Joystick.HK_MetroidWeapon1",            true},
        { "HKJoy_MetroidWeapon2",           0, "Joystick.HK_MetroidWeapon2",            true},
        { "HKJoy_MetroidWeapon3",           0, "Joystick.HK_MetroidWeapon3",            true},
        { "HKJoy_MetroidWeapon4",           0, "Joystick.HK_MetroidWeapon4",            true},
        { "HKJoy_MetroidWeapon5",           0, "Joystick.HK_MetroidWeapon5",            true},
        { "HKJoy_MetroidWeapon6",           0, "Joystick.HK_MetroidWeapon6",            true },
        { "HKJoy_MetroidWeaponCheck",       0, "Joystick.HK_MetroidWeaponCheck",        true },

        { "HKJoy_MetroidMenu",              0, "Joystick.HK_MetroidMenu",               true},
        { "HKJoy_MetroidIngameSensiUp",     0, "Joystick.HK_MetroidIngameSensiUp",      true},
        { "HKJoy_MetroidIngameSensiDown",   0, "Joystick.HK_MetroidIngameSensiDown",    true},
    #endif

        // not metroid

        {"HKJoy_FrameStep",           0, "Joystick.HK_FrameStep", true},
        {"HKJoy_PowerButton",         0, "Joystick.HK_PowerButton", true},
        {"HKJoy_VolumeUp",            0, "Joystick.HK_VolumeUp", true},
        {"HKJoy_VolumeDown",          0, "Joystick.HK_VolumeDown", true},
        {"HKJoy_GuitarGripGreen",     0, "Joystick.HK_GuitarGripGreen", true},
        {"HKJoy_GuitarGripRed",       0, "Joystick.HK_GuitarGripRed", true},
        {"HKJoy_GuitarGripYellow",    0, "Joystick.HK_GuitarGripYellow", true},
        {"HKJoy_GuitarGripBlue",      0, "Joystick.HK_GuitarGripBlue", true},

        {"JoystickID", 0, "JoystickID", true},

        {"ScreenRotation", 0, "Window0.ScreenRotation", true},
        {"ScreenGap",      0, "Window0.ScreenGap", true},
        {"ScreenLayout",   0, "Window0.ScreenLayout", true},
        {"ScreenSwap",     1, "Window0.ScreenSwap", true},
        {"ScreenSizing",   0, "Window0.ScreenSizing", true},
        {"IntegerScaling", 1, "Window0.IntegerScaling", true},
        {"ScreenAspectTop",1, "Window0.ScreenAspectTop", true},
        {"ScreenAspectBot",0, "Window0.ScreenAspectBot", true},

    #ifdef MELONPRIME_DS
        {"ScreenFilter",        1, "Screen.Filter", false},
        {"ScreenUseGL",         1, "Screen.UseGL", false},
    #else
        {"ScreenFilter",        1, "Screen.Filter", false},
    #endif
        {"ScreenVSync",         1, "Screen.VSync", false},
        {"ScreenVSyncInterval", 0, "Screen.VSyncInterval", false},

        {"3DRenderer", 0, "3D.Renderer", false},
        {"Threaded3D", 1, "3D.Soft.Threaded", false},

        {"GL_ScaleFactor", 0, "3D.GL.ScaleFactor", false},
    #ifdef MELONPRIME_DS
        {"GL_BetterPolygons", 1, "3D.GL.BetterPolygons", false}, // Added for MelonPrimeDS
    #endif
        {"GL_HiresCoordinates", 1, "3D.GL.HiresCoordinates", false},

        {"LimitFPS", 1, "LimitFPS", false},
        {"MaxFPS", 0, "MaxFPS", false},
        {"AudioSync", 1, "AudioSync", false},
        {"ShowOSD", 1, "Window0.ShowOSD", true},

        {"ConsoleType", 0, "Emu.ConsoleType", false},
        {"DirectBoot", 1, "Emu.DirectBoot", false},

    #ifdef JIT_ENABLED
        {"JIT_Enable", 1, "JIT.Enable", false},
        {"JIT_MaxBlockSize", 0, "JIT.MaxBlockSize", false},
        {"JIT_BranchOptimisations", 1, "JIT.BranchOptimisations", false},
        {"JIT_LiteralOptimisations", 1, "JIT.LiteralOptimisations", false},
        {"JIT_FastMemory", 1, "JIT.FastMemory", false},
    #endif

        {"ExternalBIOSEnable", 1, "Emu.ExternalBIOSEnable", false},

        {"BIOS9Path", 2, "DS.BIOS9Path", false},
        {"BIOS7Path", 2, "DS.BIOS7Path", false},
        {"FirmwarePath", 2, "DS.FirmwarePath", false},
        {"DSiExternalBIOSEnable", 1, "DSi.ExternalBIOSEnable", false},
        {"DSiBIOS9Path", 2, "DSi.BIOS9Path", false},
        {"DSiBIOS7Path", 2, "DSi.BIOS7Path", false},
        {"DSiFirmwarePath", 2, "DSi.FirmwarePath", false},
        {"DSiNANDPath", 2, "DSi.NANDPath", false},

        {"DLDIEnable", 1, "DLDI.Enable", false},
        {"DLDISDPath", 2, "DLDI.ImagePath", false},
        {"DLDISize", 0, "DLDI.ImageSize", false},
        {"DLDIReadOnly", 1, "DLDI.ReadOnly", false},
        {"DLDIFolderSync", 1, "DLDI.FolderSync", false},
        {"DLDIFolderPath", 2, "DLDI.FolderPath", false},

        {"DSiSDEnable", 1, "DSi.SD.Enable", false},
        {"DSiSDPath", 2, "DSi.SD.ImagePath", false},
        {"DSiSDSize", 0, "DSi.SD.ImageSize", false},
        {"DSiSDReadOnly", 1, "DSi.SD.ReadOnly", false},
        {"DSiSDFolderSync", 1, "DSi.SD.FolderSync", false},
        {"DSiSDFolderPath", 2, "DSi.SD.FolderPath", false},

        {"FirmwareOverrideSettings", 1, "Firmware.OverrideSettings", true},
        {"FirmwareUsername", 2, "Firmware.Username", true},
        {"FirmwareLanguage", 0, "Firmware.Language", true},
        {"FirmwareBirthdayMonth", 0, "Firmware.BirthdayMonth", true},
        {"FirmwareBirthdayDay", 0, "Firmware.BirthdayDay", true},
        {"FirmwareFavouriteColour", 0, "Firmware.FavouriteColour", true},
        {"FirmwareMessage", 2, "Firmware.Message", true},
        {"FirmwareMAC", 2, "Firmware.MAC", true},

        {"MPAudioMode", 0, "MP.AudioMode", false},
        {"MPRecvTimeout", 0, "MP.RecvTimeout", false},

        {"LANDevice", 2, "LAN.Device", false},
        {"DirectLAN", 1, "LAN.DirectMode", false},

        {"SavStaRelocSRAM", 1, "Savestate.RelocSRAM", false},

        {"AudioInterp", 0, "Audio.Interpolation", false},
        {"AudioBitDepth", 0, "Audio.BitDepth", false},
        {"AudioVolume", 0, "Audio.Volume", true},
        {"DSiVolumeSync", 1, "Audio.DSiVolumeSync", true},
        {"MicInputType", 0, "Mic.InputType", false},
        {"MicDevice", 2, "Mic.Device", false},
        {"MicWavPath", 2, "Mic.WavPath", false},

        {"LastROMFolder", 2, "LastROMFolder", false},
        {"LastBIOSFolder", 2, "LastBIOSFolder", false},

        {"RecentROM_0", 4, "RecentROM[0]", false},
        {"RecentROM_1", 4, "RecentROM[1]", false},
        {"RecentROM_2", 4, "RecentROM[2]", false},
        {"RecentROM_3", 4, "RecentROM[3]", false},
        {"RecentROM_4", 4, "RecentROM[4]", false},
        {"RecentROM_5", 4, "RecentROM[5]", false},
        {"RecentROM_6", 4, "RecentROM[6]", false},
        {"RecentROM_7", 4, "RecentROM[7]", false},
        {"RecentROM_8", 4, "RecentROM[8]", false},
        {"RecentROM_9", 4, "RecentROM[9]", false},

        {"SaveFilePath", 2, "SaveFilePath", true},
        {"SavestatePath", 2, "SavestatePath", true},
        {"CheatFilePath", 2, "CheatFilePath", true},

        {"EnableCheats", 1, "EnableCheats", true},

        {"MouseHide",        1, "Mouse.Hide", false},
        {"MouseHideSeconds", 0, "Mouse.HideSeconds", false},
        {"PauseLostFocus",   1, "PauseLostFocus", false},
        {"MuteFastForward",   1, "MuteFastForward", false},
        {"UITheme",          2, "UITheme", false},

        {"RTCOffset",       3, "RTC.Offset", true},

        {"DSBatteryLevelOkay",   1, "DS.Battery.LevelOkay", true},
        {"DSiBatteryLevel",    0, "DSi.Battery.Level", true},
        {"DSiBatteryCharging", 1, "DSi.Battery.Charging", true},

    #ifdef GDBSTUB_ENABLED
        {"GdbEnabled", 1, "Gdb.Enabled", false},
        {"GdbPortARM7", 0, "Gdb.ARM7.Port", true},
        {"GdbPortARM9", 0, "Gdb.ARM9.Port", true},
        {"GdbARM7BreakOnStartup", 1, "Gdb.ARM7.BreakOnStartup", true},
        {"GdbARM9BreakOnStartup", 1, "Gdb.ARM9.BreakOnStartup", true},
    #endif
    #ifdef MELONPRIME_DS
        { "MetroidAimSensitivity", 0, "Metroid.Sensitivity.Aim",  true }, // MelonPrimeDS; fixed-size legacy migration row
    #endif
        {"Camera0_InputType", 0, "DSi.Camera0.InputType", false},
        {"Camera0_ImagePath", 2, "DSi.Camera0.ImagePath", false},
        {"Camera0_CamDeviceName", 2, "DSi.Camera0.DeviceName", false},
        {"Camera0_XFlip", 1, "DSi.Camera0.XFlip", false},
        {"Camera1_InputType", 0, "DSi.Camera1.InputType", false},
        {"Camera1_ImagePath", 2, "DSi.Camera1.ImagePath", false},
        {"Camera1_CamDeviceName", 2, "DSi.Camera1.DeviceName", false},
        {"Camera1_XFlip", 1, "DSi.Camera1.XFlip", false},

        {"", -1, "", false}
    };


    static std::string GetDefaultKey(std::string path)
    {
        std::string tables[] = { "Instance", "Window", "Camera" };

        std::string ret = "";
        int plen = path.length();
        for (int i = 0; i < plen;)
        {
            bool found = false;

            for (auto& tbl : tables)
            {
                int tlen = tbl.length();
                if ((plen - i) <= tlen) continue;
                if (path.substr(i, tlen) != tbl) continue;
                if (path[i + tlen] < '0' || path[i + tlen] > '9') continue;

                ret += tbl + "*";
                i = path.find('.', i + tlen);
                if (i == std::string::npos) return ret;

                found = true;
                break;
            }

            if (!found)
            {
                ret += path[i];
                i++;
            }
        }

        return ret;
    }


    Array::Array(toml::value& data) : Data(data)
    {
    }

    size_t Array::Size()
    {
        return Data.size();
    }

    void Array::Clear()
    {
        toml::array newarray;
        Data = newarray;
    }

    Array Array::GetArray(const int id)
    {
        while (Data.size() < id + 1)
            Data.push_back(toml::array());

        toml::value& arr = Data[id];
        if (!arr.is_array())
            arr = toml::array();

        return Array(arr);
    }

    int Array::GetInt(const int id)
    {
        while (Data.size() < id + 1)
            Data.push_back(0);

        toml::value& tval = Data[id];
        if (!tval.is_integer())
            tval = 0;

        return (int)tval.as_integer();
    }

    int64_t Array::GetInt64(const int id)
    {
        while (Data.size() < id + 1)
            Data.push_back(0);

        toml::value& tval = Data[id];
        if (!tval.is_integer())
            tval = 0;

        return tval.as_integer();
    }

    bool Array::GetBool(const int id)
    {
        while (Data.size() < id + 1)
            Data.push_back(false);

        toml::value& tval = Data[id];
        if (!tval.is_boolean())
            tval = false;

        return tval.as_boolean();
    }

    std::string Array::GetString(const int id)
    {
        while (Data.size() < id + 1)
            Data.push_back("");

        toml::value& tval = Data[id];
        if (!tval.is_string())
            tval = "";

        return tval.as_string();
    }

    double Array::GetDouble(const int id)
    {
        while (Data.size() < id + 1)
            Data.push_back(0.0);

        toml::value& tval = Data[id];
        if (!tval.is_floating())
            tval = 0.0;

        return tval.as_floating();
    }

    void Array::SetInt(const int id, int val)
    {
        while (Data.size() < id + 1)
            Data.push_back(0);

        toml::value& tval = Data[id];
        tval = val;
    }

    void Array::SetInt64(const int id, int64_t val)
    {
        while (Data.size() < id + 1)
            Data.push_back(0);

        toml::value& tval = Data[id];
        tval = val;
    }

    void Array::SetBool(const int id, bool val)
    {
        while (Data.size() < id + 1)
            Data.push_back(false);

        toml::value& tval = Data[id];
        tval = val;
    }

    void Array::SetString(const int id, const std::string& val)
    {
        while (Data.size() < id + 1)
            Data.push_back("");

        toml::value& tval = Data[id];
        tval = val;
    }

    void Array::SetDouble(const int id, double val)
    {
        while (Data.size() < id + 1)
            Data.push_back(0.0);

        toml::value& tval = Data[id];
        tval = val;
    }


    /*Table::Table()// : Data(toml::value())
    {
        Data = toml::value();
        PathPrefix = "";
    }*/

    Table::Table(toml::value& data, const std::string& path) : Data(data)
    {
        if (path.empty())
            PathPrefix = "";
        else
            PathPrefix = path + ".";
    }

    Table& Table::operator=(const Table& b)
    {
        Data = b.Data;
        PathPrefix = b.PathPrefix;

        return *this;
    }

    Array Table::GetArray(const std::string& path)
    {
        toml::value& arr = ResolvePath(path);
        if (!arr.is_array())
            arr = toml::array();

        return Array(arr);
    }

    Table Table::GetTable(const std::string& path, const std::string& defpath)
    {
        toml::value& tbl = ResolvePath(path);
        if (!tbl.is_table())
        {
            toml::value defval = toml::table();
            if (!defpath.empty())
                defval = ResolvePath(defpath);

            tbl = defval;
        }

        return Table(tbl, PathPrefix + path);
    }

    int Table::GetInt(const std::string& path)
    {
        toml::value& tval = ResolvePath(path);
        if (!tval.is_integer())
            tval = FindDefault(path, 0, DefaultInts);

        int ret = (int)tval.as_integer();

        std::string rngkey = GetDefaultKey(PathPrefix + path);
        if (IntRanges.count(rngkey) != 0)
        {
            auto& range = IntRanges[rngkey];
            ret = std::clamp(ret, std::get<0>(range), std::get<1>(range));
        }

        return ret;
    }

    int64_t Table::GetInt64(const std::string& path)
    {
        toml::value& tval = ResolvePath(path);
        if (!tval.is_integer())
            tval = 0;

        return tval.as_integer();
    }

    bool Table::GetBool(const std::string& path)
    {
        toml::value& tval = ResolvePath(path);
#ifdef MELONPRIME_DS
        // Early Anti-Lag 2 builds accidentally registered this bool in the
        // integer defaults table. Preserve explicit 0/1 values those builds
        // may have written instead of replacing both with the new bool default.
        if (GetDefaultKey(PathPrefix + path) == MelonPrime::CfgKey::AmdAntiLag2Enabled
            && tval.is_integer())
        {
            const int64_t legacy = tval.as_integer();
            if (legacy == 0 || legacy == 1)
                tval = legacy != 0;
        }
#endif
        if (!tval.is_boolean())
            tval = FindDefault(path, false, DefaultBools);

        return tval.as_boolean();
    }

    std::string Table::GetString(const std::string& path)
    {
        toml::value& tval = ResolvePath(path);
        if (!tval.is_string())
            tval = FindDefault(path, ""s, DefaultStrings);

        return tval.as_string();
    }

    double Table::GetDouble(const std::string& path)
    {
        toml::value& tval = ResolvePath(path);
        if (!tval.is_floating()) {
#ifdef MELONPRIME_DS
            if (path == MelonPrime::CfgKey::AimYScale)
                SetDouble(path, FindDefault(path, 0.0, DefaultDoubles));
            else
#endif
                tval = FindDefault(path, 0.0, DefaultDoubles);
        }

        return tval.as_floating();
    }

#ifdef MELONPRIME_DS
    // MELONPRIME_CONFIG_DEFAULT_ACCESS_V17
    int Table::GetDefaultInt(const std::string& path)
    {
        int ret = FindDefault(path, 0, DefaultInts);
        const std::string rngkey = GetDefaultKey(PathPrefix + path);
        if (const auto it = IntRanges.find(rngkey); it != IntRanges.end())
            ret = std::clamp(ret, std::get<0>(it->second), std::get<1>(it->second));
        return ret;
    }

    bool Table::GetDefaultBool(const std::string& path)
    {
        return FindDefault(path, false, DefaultBools);
    }

    std::string Table::GetDefaultString(const std::string& path)
    {
        return FindDefault(path, ""s, DefaultStrings);
    }

    double Table::GetDefaultDouble(const std::string& path)
    {
        return FindDefault(path, 0.0, DefaultDoubles);
    }
#endif

    void Table::SetInt(const std::string& path, int val)
    {
        std::string rngkey = GetDefaultKey(PathPrefix + path);
        if (IntRanges.count(rngkey) != 0)
        {
            auto& range = IntRanges[rngkey];
            val = std::clamp(val, std::get<0>(range), std::get<1>(range));
        }

        toml::value& tval = ResolvePath(path);
        tval = val;
    }

    void Table::SetInt64(const std::string& path, int64_t val)
    {
        toml::value& tval = ResolvePath(path);
        tval = val;
    }

    void Table::SetBool(const std::string& path, bool val)
    {
        toml::value& tval = ResolvePath(path);
        tval = val;
    }

    void Table::SetString(const std::string& path, const std::string& val)
    {
        toml::value& tval = ResolvePath(path);
        tval = val;
    }

    void Table::SetDouble(const std::string& path, double val)
    {
        toml::value& tval = ResolvePath(path);
        toml::floating_format_info info = { .prec = 10 };
#ifdef MELONPRIME_DS
        if (path == MelonPrime::CfgKey::AimYScale)
            info.prec = std::numeric_limits<double>::max_digits10;
#endif
        tval = toml::value(val, info);
    }

    toml::value& Table::ResolvePath(const std::string& path)
    {
        toml::value* ret = &Data;
        std::string tmp = path;

        size_t sep;
        while ((sep = tmp.find('.')) != std::string::npos)
        {
            ret = &(*ret)[tmp.substr(0, sep)];
            tmp = tmp.substr(sep + 1);
        }

        return (*ret)[tmp];
    }

    bool Table::HasKey(const std::string& path)
    {
        const toml::value* node = &Data;
        std::string tmp = path;

        size_t sep;
        while ((sep = tmp.find('.')) != std::string::npos)
        {
            if (!node->is_table()) return false;
            const auto& key = tmp.substr(0, sep);
            if (!node->as_table(std::nothrow).count(key)) return false;
            node = &node->as_table(std::nothrow).at(key);
            tmp = tmp.substr(sep + 1);
        }

        if (!node->is_table()) return false;
        return node->as_table(std::nothrow).count(tmp) > 0;
    }

    template<typename T> T Table::FindDefault(const std::string& path, T def, DefaultList<T> list)
    {
        std::string defkey = GetDefaultKey(PathPrefix + path);

        T ret = def;
        while (list.count(defkey) == 0)
        {
            if (defkey.empty()) break;
            size_t sep = defkey.rfind('.');
            if (sep == std::string::npos) break;
            defkey = defkey.substr(0, sep);
        }
        if (list.count(defkey) != 0)
            ret = list[defkey];

        return ret;
    }


    bool LoadLegacyFile(int inst)
    {
        Platform::FileHandle* f;
        if (inst > 0)
        {
            char name[100] = { 0 };
            snprintf(name, 99, kLegacyUniqueConfigFile, inst + 1);
            f = Platform::OpenLocalFile(name, Platform::FileMode::ReadText);
        }
        else
        {
            f = Platform::OpenLocalFile(kLegacyConfigFile, Platform::FileMode::ReadText);
        }

        if (!f) return true;

        toml::value* root;// = GetLocalTable(inst);
        if (inst == -1)
            root = &RootTable;
        else
            root = &RootTable["Instance" + std::to_string(inst)];

        char linebuf[1024];
        char entryname[32];
        char entryval[1024];
        while (!Platform::IsEndOfFile(f))
        {
            if (!Platform::FileReadLine(linebuf, 1024, f))
                break;

            int ret = sscanf(linebuf, "%31[A-Za-z_0-9]=%[^\t\r\n]", entryname, entryval);
            entryname[31] = '\0';
            if (ret < 2) continue;

            for (LegacyEntry* entry = &LegacyFile[0]; entry->Type != -1; entry++)
            {
                if (!strncmp(entry->Name, entryname, 32))
                {
                    if (!(entry->InstanceUnique ^ (inst == -1)))
                        break;

                    std::string path = entry->TOMLPath;
                    toml::value* table = root;
                    size_t sep;
                    while ((sep = path.find('.')) != std::string::npos)
                    {
                        table = &(*table)[path.substr(0, sep)];
                        path = path.substr(sep + 1);
                    }

                    int arrayid = -1;
                    if (path[path.size() - 1] == ']')
                    {
                        size_t tmp = path.rfind('[');
                        arrayid = std::stoi(path.substr(tmp + 1, path.size() - tmp - 2));
                        path = path.substr(0, tmp);
                    }

                    toml::value& val = (*table)[path];

                    switch (entry->Type)
                    {
                    case 0:
                        val = strtol(entryval, nullptr, 10);
                        break;

                    case 1:
                        val = !!strtol(entryval, nullptr, 10);
                        break;

                    case 2:
                        val = entryval;
                        break;

                    case 3:
                        val = strtoll(entryval, nullptr, 10);
                        break;

                    case 4:
                        if (!val.is_array()) val = toml::array();
                        while (val.size() < arrayid + 1)
                            val.push_back("");
                        val[arrayid] = entryval;
                        break;
                    }

                    break;
                }
            }
        }

        CloseFile(f);
        return true;
    }

    bool LoadLegacy()
    {
        for (int i = -1; i < 16; i++)
            LoadLegacyFile(i);

        return true;
    }

    bool Load()
    {
        auto cfgpath = Platform::GetLocalFilePath(kConfigFile);

        if (!Platform::CheckFileWritable(cfgpath))
            return false;

        RootTable = toml::value();

        if (!Platform::FileExists(cfgpath))
            return LoadLegacy();

        try
        {
            RootTable = toml::parse(std::filesystem::u8path(cfgpath));
        }
        catch (toml::syntax_error& err)
        {
            //RootTable = toml::table();
        }

        return true;
    }

    void Save()
    {
        auto cfgpath = Platform::GetLocalFilePath(kConfigFile);
        if (!Platform::CheckFileWritable(cfgpath))
            return;

        std::ofstream file;
        file.open(std::filesystem::u8path(cfgpath), std::ofstream::out | std::ofstream::trunc);
        file << RootTable;
        file.close();
    }


    Table GetLocalTable(int instance)
    {
        if (instance == -1)
            return Table(RootTable, "");

        std::string key = "Instance" + std::to_string(instance);
        toml::value& tbl = RootTable[key];
        if (tbl.is_empty())
            RootTable[key] = RootTable["Instance0"];

        return Table(tbl, key);
    }

}
