#pragma once

#include <cmath>

namespace FanyImeUi
{
constexpr int kFloatingToolbarMandatoryWidthDip = 59;
constexpr int kFloatingToolbarOptionalButtonWidthDip = 30;
constexpr double kFloatingToolbarHeightDip = 35.0;
constexpr double kFloatingToolbarDesignFontSize = 24.0;

inline double FloatingToolbarSizeFactor(double user_scale, int font_size)
{
    return user_scale * (static_cast<double>(font_size) / kFloatingToolbarDesignFontSize);
}

inline int FloatingToolbarDesignWidthDip(int optional_buttons, double user_scale, int font_size)
{
    const int width = kFloatingToolbarMandatoryWidthDip + optional_buttons * kFloatingToolbarOptionalButtonWidthDip;
    return static_cast<int>(std::lround(width * FloatingToolbarSizeFactor(user_scale, font_size)));
}

inline int FloatingToolbarDesignHeightDip(double user_scale, int font_size)
{
    return static_cast<int>(std::lround(kFloatingToolbarHeightDip * FloatingToolbarSizeFactor(user_scale, font_size)));
}
} // namespace FanyImeUi
