#ifndef MELON_PRIME_DEF_H
#define MELON_PRIME_DEF_H

#include <cstdint>

namespace MelonPrime {

    enum class OnScreenEditStyle : int {
        Classic = 0,
        Retro = 1,
    };

    [[nodiscard]] constexpr OnScreenEditStyle NormalizeOnScreenEditStyle(int value) noexcept
    {
        return value == static_cast<int>(OnScreenEditStyle::Retro)
            ? OnScreenEditStyle::Retro
            : OnScreenEditStyle::Classic;
    }

    // ROM identity is instance-owned and is published by the EmuThread load/
    // eject message handlers. RunFrameHook reads only the generation on its
    // hot path; the cold detector receives a by-value copy of this coherent
    // snapshot. Keeping the fields together prevents one emulator instance's
    // load/eject from invalidating or reclassifying another instance.
    //
    // Do not add atomics to individual fields here. The owner and consumer are
    // serialized by EmuThread::handleMessages()/RunFrameHook(), so the plain
    // aggregate keeps the hot read to one scalar and the cold read coherent.
    struct MelonPrimeRomIdentity {
        uint32_t checksum;
        uint32_t gameCode;
        uint8_t romVersion;
        uint8_t reserved[3];
        uint64_t generation;
    };

    inline void PublishRomIdentity(
        MelonPrimeRomIdentity& identity,
        uint32_t checksum,
        uint32_t gameCode,
        uint8_t romVersion) noexcept
    {
        // Publish the identity fields before the generation. A same-thread
        // consumer observes this as one owner snapshot at the cold boundary.
        identity.checksum = checksum;
        identity.gameCode = gameCode;
        identity.romVersion = romVersion;
        if (++identity.generation == 0)
            identity.generation = 1;
    }

    inline void ClearRomIdentity(MelonPrimeRomIdentity& identity) noexcept
    {
        identity.checksum = 0;
        identity.gameCode = 0;
        identity.romVersion = 0;
        identity.reserved[0] = 0;
        identity.reserved[1] = 0;
        identity.reserved[2] = 0;
        if (++identity.generation == 0)
            identity.generation = 1;
    }

    // =========================================================================
    // Config key string constants — avoid repeated string construction per frame
    // =========================================================================
    namespace CfgKey {
        // Keep the original persisted path for config compatibility. The mode
        // is shared by the native DX12 and Vulkan Reflex implementations.
        inline constexpr const char* NvidiaReflexMode = "3D.DX12.NvidiaReflexMode";
        inline constexpr const char* AmdAntiLag2Enabled = "3D.AMD.AntiLag2Enabled";
        inline constexpr const char* IntelXeLLEnabled = "3D.Intel.XeLLEnabled";
        inline constexpr const char* IntelXeLLPacingPolicy = "3D.Intel.XeLLPacingPolicy";
        inline constexpr const char* VulkanPresentPacingPolicy = "3D.Vulkan.PresentPacingPolicy";
        inline constexpr const char* Joy2Key        = "Metroid.Apply.joy2KeySupport";
        inline constexpr const char* SnapTap         = "Metroid.Operation.SnapTap";
        inline constexpr const char* StylusMode      = "Metroid.Enable.stylusMode";
        inline constexpr const char* StylusDirectAimWhileTouching = "Metroid.Enable.stylusDirectAimWhileTouching";
        // Opt-in gate for the pen/tablet direct-aim ingress. Off keeps the
        // mouse-only Raw fast path with no pointer, tablet, or injected-source work.
        inline constexpr const char* StylusDirectAimAllowTabletInput = "Metroid.Enable.stylusDirectAimAllowTabletInput";
        inline constexpr const char* TopScreenTouch  = "Metroid.Enable.topScreenTouch";
        inline constexpr const char* TouchScreenAimOnly = "Metroid.Enable.touchScreenAimOnly";
        inline constexpr const char* TouchScreenAimOnlySuspendForTransform = "Metroid.Enable.touchScreenAimOnlySuspendForTransform";
        inline constexpr const char* StylusHideCursorInGame = "Metroid.Enable.stylusHideCursorInGame";
        inline constexpr const char* StylusConfineCursorToTopScreen = "Metroid.Enable.stylusConfineCursorToTopScreen";
        inline constexpr const char* StylusHoldCursorAtCenterWhenNotClicking = "Metroid.Enable.stylusHoldCursorAtCenterWhenNotClicking";
        inline constexpr const char* AimSens         = "Metroid.Sensitivity.Aim";
        // MELONPRIME_MOUSE_BOOST_SENSITIVITY_V1
        // MELONPRIME_MOUSE_BOOST_SENSITIVITY_V2
        // MELONPRIME_MORPH_BALL_BOOST_ASSIST_SENSITIVITY_V4
        // MELONPRIME_MORPH_BALL_BOOST_ASSIST_SENSITIVITY_V5_SYMMETRIC
        inline constexpr const char* MorphBoostMouseSens = "Metroid.Sensitivity.MorphBoostMouse"; // legacy V7-V10
        inline constexpr const char* MorphBoostSwipeDistance = "Metroid.Input.MorphBoostSwipeDistance"; // MELONPRIME_MORPH_BOOST_REQUIRED_MOVEMENT_V11
        inline constexpr const char* MorphBoostSwipeEnabled = "Metroid.Input.MorphBoostSwipeEnabled"; // MELONPRIME_MORPH_BOOST_MODE_CONTROLS_V14
        inline constexpr const char* MorphBoostCustomRawThreshold = "Metroid.Input.MorphBoostCustomRawThreshold"; // MELONPRIME_MORPH_BOOST_MODE_CONTROLS_V14
        inline constexpr const char* AimYScale       = "Metroid.Sensitivity.AimYAxisScale";
        inline constexpr const char* AimYScaleMode   = "Metroid.Sensitivity.AimYAxisScaleMode";
        inline constexpr const char* AimAdjust       = "Metroid.Aim.Adjust";
        inline constexpr const char* ZoomAimScaleEnable = "Metroid.Aim.ZoomScale.Enable";
        inline constexpr const char* ZoomAimScalePct = "Metroid.Aim.ZoomScale.Percent";
        inline constexpr const char* DisableMphAimSmoothing = "Metroid.Aim.Disable.MphAimSmoothing";
        inline constexpr const char* AimAccumulator = "Metroid.Aim.Enable.Accumulator";
        inline constexpr const char* NativeAimHookMode  = "Metroid.Aim.NativeHookMode"; // 0=off 1=RegisterInject 2=FoldDerived
        inline constexpr const char* InstantAimFollow = "Metroid.Aim.Enable.InstantAimFollow";
        // FPS Camera Lock is independent of aim-follow mode and
        // DisableMphAimSmoothing: it changes camera behavior, not timing.
        inline constexpr const char* FpsCameraLock = "Metroid.Aim.Enable.FpsCameraLock";
        inline constexpr const char* LowLatencyAimMode = "Metroid.Aim.LowLatencyMode";
        inline constexpr const char* MoonLikeAimNormalStepQ12 = "Metroid.Aim.MoonLikeAimNormalStepQ12";
        inline constexpr const char* MoonLikeAimFastStepQ12 = "Metroid.Aim.MoonLikeAimFastStepQ12";
        inline constexpr const char* MoonLikeAimFastThresholdQ12 = "Metroid.Aim.MoonLikeAimFastThresholdQ12";
        inline constexpr const char* ImmediateInputEdgeOverlay = "Metroid.Input.Enable.ImmediateInputEdgeOverlay";
        inline constexpr const char* DirectAltFormTransform    = "Metroid.Input.Enable.DirectAltFormTransform";
        inline constexpr const char* WeaponSwitchMethod        = "Metroid.Input.WeaponSwitchMethod"; // 0=Legacy touch 1=New native 2=New native 2 (DirectInvocation)
        inline constexpr const char* AltFormTransformMethod    = "Metroid.Input.AltFormTransformMethod"; // 0=Legacy touch 1=New native gate 2=New native 2 (DirectInvocation); absent -> migrated from DirectAltFormTransform
        inline constexpr const char* BipedFireMethod           = "Metroid.Input.BipedFireMethod"; // 0=Legacy input 1=New native edge
        inline constexpr const char* ZoomInputMethod           = "Metroid.Input.ZoomMethod"; // 0=Legacy 1=retired (behaves as 0) 2=New native toggle 3=New native 3 (DirectInvocation)
        inline constexpr const char* ScreenSyncMode = "Metroid.Screen.SyncMode";
        inline constexpr const char* MphSens         = "Metroid.Sensitivity.Mph";
        inline constexpr const char* Headphone       = "Metroid.Apply.Headphone";
        inline constexpr const char* SfxVolApply     = "Metroid.Apply.SfxVolume";
        inline constexpr const char* SfxVol          = "Metroid.Volume.SFX";
        inline constexpr const char* MusicVolApply   = "Metroid.Apply.MusicVolume";
        inline constexpr const char* MusicVol        = "Metroid.Volume.Music";
        inline constexpr const char* LicColorApply   = "Metroid.HunterLicense.Color.Apply";
        inline constexpr const char* LicColorSel     = "Metroid.HunterLicense.Color.Selected";
        inline constexpr const char* HunterApply     = "Metroid.HunterLicense.Hunter.Apply";
        inline constexpr const char* HunterSel       = "Metroid.HunterLicense.Hunter.Selected";
        inline constexpr const char* UseFwName       = "Metroid.Use.Firmware.Name";
        inline constexpr const char* DataUnlock      = "Metroid.Data.Unlock";
        inline constexpr const char* FixShadowFreeze = "Metroid.BugFix.FixShadowFreeze";
        inline constexpr const char* MenuLanguage                           = "Metroid.UI.MenuLanguage";
        inline constexpr const char* OnScreenEditStyle                      = "Metroid.UI.OnScreenEditStyle";
        inline constexpr const char* SectionBugFix                          = "Metroid.UI.SectionBugFix";
        inline constexpr const char* SectionCursorClipSettings              = "Metroid.UI.SectionCursorClipSettings";
        inline constexpr const char* SectionDeveloperOnly                   = "Metroid.UI.SectionDeveloperOnly";
        inline constexpr const char* SectionDisableDefaultHud               = "Metroid.UI.SectionDisableDefaultHud";
        inline constexpr const char* SectionDisableFeatures                 = "Metroid.UI.SectionDisableFeatures";
        inline constexpr const char* SectionGameFeature                     = "Metroid.UI.SectionGameFeature";
        inline constexpr const char* SectionGameplay                        = "Metroid.UI.SectionGameplay";
        inline constexpr const char* SectionHudAmmoGauge                    = "Metroid.UI.SectionHudAmmoGauge";
        inline constexpr const char* SectionHudAmmoGaugeOutline             = "Metroid.UI.SectionHudAmmoGaugeOutline";
        inline constexpr const char* SectionHudAmmoGaugeRamp                = "Metroid.UI.SectionHudAmmoGaugeRamp";
        inline constexpr const char* SectionHudAmmoGrp                      = "Metroid.UI.SectionHudAmmoGrp";
        inline constexpr const char* SectionHudAmmoTextRamp                 = "Metroid.UI.SectionHudAmmoTextRamp";
        inline constexpr const char* SectionHudBombGrp                      = "Metroid.UI.SectionHudBombGrp";
        inline constexpr const char* SectionHudBombIcon                     = "Metroid.UI.SectionHudBombIcon";
        inline constexpr const char* SectionHudBombIconOutline              = "Metroid.UI.SectionHudBombIconOutline";
        inline constexpr const char* SectionHudBombLeft                     = "Metroid.UI.SectionHudBombLeft";
        inline constexpr const char* SectionHudBombLeftOutline              = "Metroid.UI.SectionHudBombLeftOutline";
        inline constexpr const char* SectionHudCrosshair                    = "Metroid.UI.SectionHudCrosshair";
        inline constexpr const char* SectionHudCrosshairInner               = "Metroid.UI.SectionHudCrosshairInner";
        inline constexpr const char* SectionHudCrosshairOuter               = "Metroid.UI.SectionHudCrosshairOuter";
        inline constexpr const char* SectionHudCrosshairZoom                = "Metroid.UI.SectionHudCrosshairZoom";
        inline constexpr const char* SectionHudFont                         = "Metroid.UI.SectionHudFont";
        inline constexpr const char* SectionHudGlobalOutline                = "Metroid.UI.SectionHudGlobalOutline";
        inline constexpr const char* SectionHudHp                           = "Metroid.UI.SectionHudHp";
        inline constexpr const char* SectionHudHpAmmo                       = "Metroid.UI.SectionHudHpAmmo";
        inline constexpr const char* SectionHudHpGauge                      = "Metroid.UI.SectionHudHpGauge";
        inline constexpr const char* SectionHudHpGaugeOutline               = "Metroid.UI.SectionHudHpGaugeOutline";
        inline constexpr const char* SectionHudHpGaugeRamp                  = "Metroid.UI.SectionHudHpGaugeRamp";
        inline constexpr const char* SectionHudHpGrp                        = "Metroid.UI.SectionHudHpGrp";
        inline constexpr const char* SectionHudHpOutline                    = "Metroid.UI.SectionHudHpOutline";
        inline constexpr const char* SectionHudHpTextRamp                   = "Metroid.UI.SectionHudHpTextRamp";
        inline constexpr const char* SectionHudMatchStatus                  = "Metroid.UI.SectionHudMatchStatus";
        inline constexpr const char* SectionHudMatchStatusGrp               = "Metroid.UI.SectionHudMatchStatusGrp";
        inline constexpr const char* SectionHudMatchStatusOutline           = "Metroid.UI.SectionHudMatchStatusOutline";
        inline constexpr const char* SectionHudRadar                        = "Metroid.UI.SectionHudRadar";
        inline constexpr const char* SectionHudRadarFrameOutline            = "Metroid.UI.SectionHudRadarFrameOutline";
        inline constexpr const char* SectionHudRadarOutline                 = "Metroid.UI.SectionHudRadarOutline";
        inline constexpr const char* SectionHudRadarSettings                = "Metroid.UI.SectionHudRadarSettings";
        inline constexpr const char* SectionHudScoreboard                   = "Metroid.UI.SectionHudScoreboard";
        inline constexpr const char* SectionHudEnemyTarget                  = "Metroid.UI.SectionHudEnemyTarget";
        inline constexpr const char* SectionHudRank                         = "Metroid.UI.SectionHudRank";
        inline constexpr const char* SectionHudRankOutline                  = "Metroid.UI.SectionHudRankOutline";
        inline constexpr const char* SectionHudRankTime                     = "Metroid.UI.SectionHudRankTime";
        inline constexpr const char* SectionHudTextScale                    = "Metroid.UI.SectionHudTextScale";
        inline constexpr const char* SectionHudTimeLeft                     = "Metroid.UI.SectionHudTimeLeft";
        inline constexpr const char* SectionHudTimeLeftOutline              = "Metroid.UI.SectionHudTimeLeftOutline";
        inline constexpr const char* SectionHudTimeLimit                    = "Metroid.UI.SectionHudTimeLimit";
        inline constexpr const char* SectionHudTimeLimitOutline             = "Metroid.UI.SectionHudTimeLimitOutline";
        inline constexpr const char* SectionHudWeaponAmmo                   = "Metroid.UI.SectionHudWeaponAmmo";
        inline constexpr const char* SectionHudWeaponIconOutline            = "Metroid.UI.SectionHudWeaponIconOutline";
        inline constexpr const char* SectionHudWeaponInventory              = "Metroid.UI.SectionHudWeaponInventory";
        inline constexpr const char* SectionHudWeaponInventoryHighlight     = "Metroid.UI.SectionHudWeaponInventoryHighlight";
        inline constexpr const char* SectionHudWeaponInventoryIconOutline   = "Metroid.UI.SectionHudWeaponInventoryIconOutline";
        inline constexpr const char* SectionHudWeaponInventoryOutline       = "Metroid.UI.SectionHudWeaponInventoryOutline";
        inline constexpr const char* SectionHudWeaponOutline                = "Metroid.UI.SectionHudWeaponOutline";
        inline constexpr const char* SectionHudWpnIcon                      = "Metroid.UI.SectionHudWpnIcon";
        inline constexpr const char* SectionHudWpnIconGrp                   = "Metroid.UI.SectionHudWpnIconGrp";
        inline constexpr const char* SectionHudWpnIconTints                 = "Metroid.UI.SectionHudWpnIconTints";
        inline constexpr const char* SectionHudWpnInvGrp                    = "Metroid.UI.SectionHudWpnInvGrp";
        inline constexpr const char* SectionInGameApply                     = "Metroid.UI.SectionInGameApply";
        inline constexpr const char* SectionInGameAspectRatio               = "Metroid.UI.SectionInGameAspectRatio";
        inline constexpr const char* SectionInputMethod                     = "Metroid.UI.SectionInputMethod";
        inline constexpr const char* SectionInputSettings                   = "Metroid.UI.SectionInputSettings";
        inline constexpr const char* SectionLicense                         = "Metroid.UI.SectionLicense";
        inline constexpr const char* SectionLowHpWarning                    = "Metroid.UI.SectionLowHpWarning";
        inline constexpr const char* SectionOsdColor                        = "Metroid.UI.SectionOsdColor";
        inline constexpr const char* SectionOsdH211                         = "Metroid.UI.SectionOsdH211";
        inline constexpr const char* SectionPowerUpPickupEffects            = "Metroid.UI.SectionPowerUpPickupEffects";
        inline constexpr const char* SectionScreenSync                      = "Metroid.UI.SectionScreenSync";
        inline constexpr const char* SectionSensitivity                     = "Metroid.UI.SectionSensitivity";
        inline constexpr const char* SectionVideo                           = "Metroid.UI.SectionVideo";
        inline constexpr const char* SectionVolume                          = "Metroid.UI.SectionVolume";

        // Phase 5b — keys driven by the non-HUD settings binding table.
        // Storage names are byte-identical to the original literals (TOML compat).
        inline constexpr const char* WifiBitset                       = "Metroid.BugFix.WifiBitset";
        inline constexpr const char* WifiReconnect                    = "Metroid.BugFix.WifiReconnect";
        inline constexpr const char* FixNoxusBladePersistence         = "Metroid.BugFix.FixNoxusBladePersistence";
        inline constexpr const char* UseFirmwareLanguage             = "Metroid.BugFix.UseFirmwareLanguage";
        inline constexpr const char* ShowHeadshotOnline             = "Metroid.GameFeature.ShowHeadshotOnline";
        inline constexpr const char* ShowEnemyHpMeterOnline         = "Metroid.GameFeature.ShowEnemyHpMeterOnline";
        inline constexpr const char* ExpandStageMatrix               = "Metroid.GameFeature.ExpandStageMatrix";
        inline constexpr const char* ExpandStageMatrixExtra         = "Metroid.GameFeature.ExpandStageMatrixExtra";
        inline constexpr const char* DisableDoubleDamageMultiplier   = "Metroid.GameFeature.DisableDoubleDamageMultiplier";
        inline constexpr const char* DamageNotifyPurple             = "Metroid.GameFeature.DamageNotifyPurple";
        inline constexpr const char* PowerUpPickupNoEffectPowerUps   = "Metroid.GameFeature.PowerUpPickupNoEffectPowerUps";
        inline constexpr const char* PowerUpPickupNoEffectDoubleDamage = "Metroid.GameFeature.PowerUpPickupNoEffectDoubleDamage";
        inline constexpr const char* PowerUpPickupNoEffectCloak       = "Metroid.GameFeature.PowerUpPickupNoEffectCloak";
        inline constexpr const char* PowerUpPickupNoEffectDeathalt   = "Metroid.GameFeature.PowerUpPickupNoEffectDeathalt";
        inline constexpr const char* InGameAspectRatio               = "Metroid.Visual.InGameAspectRatio";
        inline constexpr const char* InGameAspectRatioMode           = "Metroid.Visual.InGameAspectRatioMode";
        inline constexpr const char* LowHpWarningMode                 = "Metroid.LowHpWarning.Mode";
        inline constexpr const char* LowHpWarningFixed               = "Metroid.LowHpWarning.Fixed";
        inline constexpr const char* LowHpWarningLow                 = "Metroid.LowHpWarning.Low";
        inline constexpr const char* LowHpWarningMedium             = "Metroid.LowHpWarning.Medium";
        inline constexpr const char* LowHpWarningHigh               = "Metroid.LowHpWarning.High";
        inline constexpr const char* LowHpWarningAutoBase           = "Metroid.LowHpWarning.AutoBase";
    }

    // Virtual mouse-wheel codes stored in Keyboard.HK_* integer mappings.
    // Share the mouse mark used by button bindings (button | 0xF0000000);
    // payloads sit outside Qt::AllButtons (0x07ffffff) so they never collide.
    namespace InputKey {
        inline constexpr int MouseMark       = static_cast<int>(0xF0000000u);
        inline constexpr int MouseWheelUp    = static_cast<int>(0xF1000000u);
        inline constexpr int MouseWheelDown  = static_cast<int>(0xF2000000u);
    }

    namespace WeaponSwitchMethod {
        inline constexpr int LegacyTouch = 0;
        inline constexpr int NewNative = 1;
        // mphCodex DirectInvocation: the game's own TryEquipWeapon reached
        // through the ProcessTouchInput call site, with no synthetic touch and
        // no NoAimInput write. Same-weapon requests only raise HUD 0x3C.
        inline constexpr int NewDirectInvocation = 2;
    }

    namespace AltFormTransformMethod {
        inline constexpr int LegacyTouch = 0;
        // Redirects the game's short native transform input gate.
        inline constexpr int NewNativeGate = 1;
        // mphCodex DirectInvocation: Player_RequestFormSwitch(player, 0) from
        // the ProcessTouchInput call site, plus HUD 0x16 on a Morph success.
        inline constexpr int NewDirectInvocation = 2;
    }

    namespace BipedFireMethod {
        inline constexpr int LegacyInput = 0;
        inline constexpr int NewNativeEdge = 1;
    }

    namespace ZoomInputMethod {
        inline constexpr int LegacyFixedR = 0;
        // Retired: meant "read the zoom button from the control preset", which
        // is now what every path does. Kept so the value is not reused; old
        // configs holding it behave as LegacyFixedR and are normalized on the
        // next save.
        inline constexpr int NewPresetBinding = 1;
        inline constexpr int NewNativeToggle = 2;
        // mphCodex DirectInvocation: SetPlayerScopeZoom reached from the
        // ProcessTouchInput call site, with the touch shortcut's own AltForm /
        // Morphing / Unmorphing and weapon-capability gates.
        inline constexpr int NewDirectInvocation = 3;
    }

    namespace LowLatencyAimMode {
        inline constexpr int Off = 0;
        inline constexpr int ImmediateSync = 1;
        inline constexpr int MoonLikeAim = 2;
        // Legacy alias for the independent FPS camera-lock setting.
        inline constexpr int InstantAimFollow = 3;
    }


    namespace WeaponId {
        inline constexpr uint8_t PowerBeam   = 0;
        inline constexpr uint8_t VoltDriver  = 1;
        inline constexpr uint8_t Missile     = 2;
        inline constexpr uint8_t Battlehammer= 3;
        inline constexpr uint8_t Imperialist = 4;
        inline constexpr uint8_t Judicator   = 5;
        inline constexpr uint8_t Magmaul     = 6;
        inline constexpr uint8_t ShockCoil   = 7;
        inline constexpr uint8_t OmegaCannon = 8;
        inline constexpr uint8_t None        = 0xFF; // sentinel: no weapon
    }

    namespace WeaponMask {
        inline constexpr uint16_t PowerBeam    = static_cast<uint16_t>(1u << WeaponId::PowerBeam);
        inline constexpr uint16_t VoltDriver   = static_cast<uint16_t>(1u << WeaponId::VoltDriver);
        inline constexpr uint16_t Missile      = static_cast<uint16_t>(1u << WeaponId::Missile);
        inline constexpr uint16_t Battlehammer = static_cast<uint16_t>(1u << WeaponId::Battlehammer);
        inline constexpr uint16_t Imperialist  = static_cast<uint16_t>(1u << WeaponId::Imperialist);
        inline constexpr uint16_t Judicator    = static_cast<uint16_t>(1u << WeaponId::Judicator);
        inline constexpr uint16_t Magmaul      = static_cast<uint16_t>(1u << WeaponId::Magmaul);
        inline constexpr uint16_t ShockCoil    = static_cast<uint16_t>(1u << WeaponId::ShockCoil);
        inline constexpr uint16_t OmegaCannon  = static_cast<uint16_t>(1u << WeaponId::OmegaCannon);
    }

    // ROM checksum literals previously lived here in `namespace RomVersions`.
    // They are now inlined directly into CHECKSUM_TABLE in
    // MelonPrimeGameRomDetect.cpp (single source of truth).

    // NDS header gameCode (offset 0x0C) packed by NDSHeader::GameCodeAsU32(),
    // i.e. GameCode[0] | [1]<<8 | [2]<<16 | [3]<<24. MPH region codes are "AMHx".
    // ROM detection is hybrid (see MelonPrimeGameRomDetect.cpp): the checksum
    // above is the PRIMARY authoritative selector; gameCode + header revision
    // (@0x1E) is only the FALLBACK used when the checksum is unrecognized
    // (trimmed / modified / brand-new dump).
    namespace MphGameCode {
        constexpr uint32_t US = 0x45484D41; // "AMHE"
        constexpr uint32_t EU = 0x50484D41; // "AMHP"
        constexpr uint32_t JP = 0x4A484D41; // "AMHJ"
        constexpr uint32_t KR = 0x4B484D41; // "AMHK"
    }

} // namespace MelonPrime

#endif // MELON_PRIME_DEF_H
