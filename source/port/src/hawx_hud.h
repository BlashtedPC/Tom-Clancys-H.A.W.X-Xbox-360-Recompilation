#pragma once
// Clock and FPS counter in the top right corner.
#include <rex/result.h>

namespace rex {
class SettingsRegistry;
namespace ui {
class IUISystem;
}
}  // namespace rex

namespace hawx::hud {
rex::Result<void> RegisterSettings(rex::SettingsRegistry& settings);
rex::Result<void> Attach(rex::ui::IUISystem& ui);
}  // namespace hawx::hud
