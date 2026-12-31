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
// Called by the settings page on each frame it shows the HDR rows: the renderer then draws its test
// squares beside the Guide, in real nits. They go away as soon as the calls stop.
void ShowHdrSquares();
rex::Result<void> RegisterSettings(rex::SettingsRegistry& settings);
rex::Result<void> Attach(rex::ui::IUISystem& ui);
}  // namespace hawx::hud
