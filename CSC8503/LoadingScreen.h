#pragma once

#include <string>

namespace NCL::CSC8503 {

/// Animated loading screen overlay.
/// Call Show() before heavy work, Render(dt) every frame in the main loop,
/// and Hide() when loading is complete.
///
/// Usage:
///   LoadingScreen::Show("Entering Game...");
///   // ... next frame(s) the loading UI is displayed ...
///   // ... after heavy initialisation finishes ...
///   LoadingScreen::Hide();
///
/// The main loop must call Render(dt) unconditionally (it early-outs when
/// inactive).
class LoadingScreen {
public:
  /// Activate the loading screen with a primary message and optional tip.
  static void Show(const std::string& message = "Loading...",
                   const std::string& tip = "");

  /// Deactivate the loading screen.
  static void Hide();

  /// Returns true while the loading screen is visible.
  static bool IsActive();

  /// Draw the loading overlay (call every frame; no-ops when inactive).
  static void Render(float dt);

private:
  static bool        active;
  static std::string loadingMessage;
  static std::string loadingTip;
  static float       elapsed;   // drives animation
};

} // namespace NCL::CSC8503
