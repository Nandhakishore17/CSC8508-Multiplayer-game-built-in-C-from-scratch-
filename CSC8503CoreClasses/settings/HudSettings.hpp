#pragma once

namespace settings {
  namespace Hud {
    // Pause overlay
    constexpr float OverlayAlpha         = 0.75f;

    // Pause panel
    constexpr float PanelWidthRatio      = 0.30f;   // fraction of screen width
    constexpr float PanelHeightRatio     = 0.35f;   // fraction of screen height
    constexpr float PanelRounding        = 14.0f;
    constexpr float PanelBgR             = 0.08f;
    constexpr float PanelBgG             = 0.08f;
    constexpr float PanelBgB             = 0.12f;
    constexpr float PanelBgA             = 0.95f;

    // Title
    constexpr float TitleScale           = 2.0f;
    constexpr float TitleOffsetY         = 0.20f;   // fraction of panel height
    constexpr float TitleR               = 0.95f;
    constexpr float TitleG               = 0.85f;
    constexpr float TitleB               = 0.30f;

    // Buttons
    constexpr float ButtonWidth          = 220.0f;
    constexpr float ButtonHeight         = 48.0f;
    constexpr float ButtonSpacing        = 14.0f;
    constexpr float ButtonRounding       = 8.0f;
    constexpr float ButtonFontScale      = 1.15f;
    constexpr float ButtonsStartYRatio   = 0.48f;   // fraction of panel height

    // Continue button color
    constexpr float ContinueBtnR         = 0.18f;
    constexpr float ContinueBtnG         = 0.55f;
    constexpr float ContinueBtnB         = 0.34f;

    // Back button color
    constexpr float BackBtnR             = 0.65f;
    constexpr float BackBtnG             = 0.18f;
    constexpr float BackBtnB             = 0.18f;
  } // namespace Hud
} // namespace settings
