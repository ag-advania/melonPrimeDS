#pragma once

#include <cstdint>
#include <limits>

namespace MelonPrime::AimScale {

// MELONPRIME_AIM_SCALE_PRECISION_V1
// Native X/Y coefficients have magnitudes 2211 and 1138 in every supported ROM.
inline constexpr double kEqual = 2211.0 / 1138.0;
inline constexpr double kOriginal = 1.0;
inline constexpr double kMinCustom = 0.000001;
inline constexpr double kMaxCustom = 2.0;
inline constexpr int kMaxSensitivity = 99999;
inline constexpr int kMinZoomPercent = 10;
inline constexpr int kMaxZoomPercent = 300;

enum class Mode : int { Equal = 0, Original = 1, Custom = 2 };

[[nodiscard]] constexpr bool ValidCustom(double value) noexcept
{
    // Comparisons also reject NaN and infinities.
    return value >= kMinCustom && value <= kMaxCustom;
}

[[nodiscard]] constexpr Mode ResolveMode(int mode, double stored) noexcept
{
    switch (mode) {
    case static_cast<int>(Mode::Equal): return Mode::Equal;
    case static_cast<int>(Mode::Original): return Mode::Original;
    case static_cast<int>(Mode::Custom): return Mode::Custom;
    default: break;
    }
    // No explicit mode in older configurations. Upgrade only the old default;
    // preserve the old 1.5147 and every other valid user-selected value.
    if (!ValidCustom(stored) || stored == kEqual || stored == 1.942900)
        return Mode::Equal;
    if (stored == kOriginal)
        return Mode::Original;
    return Mode::Custom;
}

[[nodiscard]] constexpr double ResolveScale(Mode mode, double custom) noexcept
{
    switch (mode) {
    case Mode::Original: return kOriginal;
    case Mode::Custom: return ValidCustom(custom) ? custom : kEqual;
    default: return kEqual;
    }
}

// Host-side fixed point only. The guest's signed 16-bit aim output and the
// fourfold direct/legacy output ratio remain unchanged.
inline constexpr int kFractionBits = 32;
inline constexpr int kDirectBits = kFractionBits - 2;
inline constexpr int64_t kOne = int64_t{1} << kFractionBits;
inline constexpr int64_t kMaxResidual = int64_t{32767} << kDirectBits;
inline constexpr double kMaxEffectiveScale =
    (static_cast<double>(kMaxSensitivity) / 100.0) * kMaxCustom *
    (static_cast<double>(kMaxZoomPercent) / 100.0);

// Cold path only. Quantize once at the boundary to the integer hot path.
[[nodiscard]] constexpr int64_t Quantize(double value) noexcept
{
    if (!(value > 0.0)) return 0;
    if (value > kMaxEffectiveScale) value = kMaxEffectiveScale;
    return static_cast<int64_t>(value * static_cast<double>(kOne) + 0.5);
}

inline constexpr int64_t kMaxFixedScale = Quantize(kMaxEffectiveScale);
inline constexpr int64_t kFastDeltaLimit = int64_t{1} << 18;
static_assert(kMaxFixedScale <=
    (std::numeric_limits<int64_t>::max() - kMaxResidual) / kFastDeltaLimit);

// No division on ordinary mouse movement. A pathological large int32 delta
// is checked against the remaining saturation room before multiplying.
// Preconditions: |residual| <= kMaxResidual; 0 <= scale <= kMaxFixedScale.
[[nodiscard]] inline int64_t Accumulate(int64_t residual, int32_t delta,
                                       int64_t scale) noexcept
{
    const int64_t d = delta;
    if (d > kFastDeltaLimit || d < -kFastDeltaLimit) {
        const int64_t magnitude = d < 0 ? -d : d;
        const int64_t room = d < 0 ? kMaxResidual + residual : kMaxResidual - residual;
        if (scale > room / magnitude)
            return d < 0 ? -kMaxResidual : kMaxResidual;
    }
    const int64_t value = residual + d * scale;
    return value > kMaxResidual ? kMaxResidual :
           value < -kMaxResidual ? -kMaxResidual : value;
}

} // namespace MelonPrime::AimScale
