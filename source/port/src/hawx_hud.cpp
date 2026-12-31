#include "hawx_hud.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <memory>
#include <string>

#include <windows.h>

#include <imgui.h>
#include <rex/gpu/graphics_system.h>
#include <rex/kernel/title_runtime.h>
#include <rex/settings_registry.h>
#include <rex/ui/ui_system.h>

namespace hawx::hud {
namespace {
constexpr char kName[] = "hawx_hud";

class HudSettings final : public rex::SettingOwner {
 public:
  HudSettings() : SettingOwner("hawx.hud") {}
  REX_SETTING(bool, show_clock, true, "Show the local time in the top right corner");
  REX_SETTING(bool, show_fps, true, "Show the frame rate in the top right corner");
};
HudSettings hud_settings;

bool squares_wanted = false;

// Tells the renderer where its HDR test squares go, in ten-thousandths of the window.
void ApplyHdrSquares() {
  // -1: the first frame writes zeros over whatever a saved settings file held.
  static int shown_x = -1, shown_y = -1, shown_size = -1;
  int x = 0, y = 0, size = 0;
  const auto* view = ImGui::GetMainViewport();
  if (squares_wanted && view && view->Size.x > 0 && view->Size.y > 0) {
    float w = view->Size.x, h = view->Size.y;
    if (w * 9 > h * 16) w = h * 16 / 9;
    else h = w * 9 / 16;
    const float side = h * 0.11f;
    x = int(((view->Size.x - w) / 2 + w * 0.81f) / view->Size.x * 10000.0f);
    y = int((view->Size.y - side * 3.4f) / 2 / view->Size.y * 10000.0f);
    size = int(side / view->Size.y * 10000.0f);
  }
  squares_wanted = false;
  if (x == shown_x && y == shown_y && size == shown_size) return;
  shown_x = x, shown_y = y, shown_size = size;
  for (const auto& [key, value] : {std::pair{"gpu.d3d12.hdr_test_x", x}, std::pair{"gpu.d3d12.hdr_test_y", y},
                                   std::pair{"gpu.d3d12.hdr_test_size", size}})
    if (REX_SETTINGS().Find(key)) (void)REX_SETTINGS().SetText(key, std::to_string(value));
}

// Follows the operating system's 12/24-hour setting, as in UNO.
std::string FormatClock(std::time_t now) {
  std::tm local{};
  if (localtime_s(&local, &now) != 0) return {};
  DWORD use_24_hour = 1;
  GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_ITIME | LOCALE_RETURN_NUMBER,
                  reinterpret_cast<wchar_t*>(&use_24_hour), sizeof(use_24_hour) / sizeof(wchar_t));
  char text[16]{};
  if (use_24_hour)
    std::snprintf(text, sizeof text, "%02d:%02d", local.tm_hour, local.tm_min);
  else
    std::snprintf(text, sizeof text, "%d:%02d%s", (local.tm_hour + 11) % 12 + 1, local.tm_min,
                  local.tm_hour < 12 ? "am" : "pm");
  return text;
}

class HudDialog final : public rex::ui::DialogBase {
 public:
  explicit HudDialog(rex::ui::IUISystem& ui) : ui_(ui) {}

  bool Draw(ImGuiIO&) override {
    ApplyHdrSquares();
    const auto* title = REX_RUNTIME();
    if (!title || !title->IsRunning() || ui_.IsExclusiveInputActive()) return true;
    std::string label;
    if (hud_settings.show_clock.Get()) {
      const auto now = std::time(nullptr);
      if (now / 60 != minute_) {
        minute_ = now / 60;
        clock_ = FormatClock(now);
      }
      label = clock_;
    }
    if (hud_settings.show_fps.Get()) {
      if (ImGui::GetTime() >= sample_after_) {
        sample_after_ = ImGui::GetTime() + 0.25;
        const auto* graphics = REX_GRAPHICS();
        const auto stats = graphics ? graphics->GetFrameStats() : rex::gpu::FrameStats{};
        fps_ = stats.frame_count >= 2 && std::isfinite(stats.fps) && stats.fps > 0
                   ? std::to_string(std::lround(std::min(stats.fps, 9999.0))) + " FPS"
                   : "-- FPS";
      }
      if (!label.empty()) label += "  |  ";
      label += fps_;
    }
    const auto* view = ImGui::GetMainViewport();
    if (label.empty() || !view || view->WorkSize.x <= 0 || view->WorkSize.y <= 0) return true;
    auto* font = ImGui::GetFont();
    // 0.85 of the earlier size, as in every recomp.
    // The game's 16:9 picture: black bars lie outside it on other screen shapes.
    ImVec2 picture = view->WorkSize, corner = view->WorkPos;
    if (picture.x * 9 > picture.y * 16) picture.x = picture.y * 16 / 9, corner.x += (view->WorkSize.x - picture.x) / 2;
    else picture.y = picture.x * 9 / 16, corner.y += (view->WorkSize.y - picture.y) / 2;
    const float scale = std::clamp(picture.y / 540.0f, 0.6f, 8.0f) * 0.85f;
    const float size = 13 * scale;
    const float width = font->CalcTextSizeA(size, FLT_MAX, 0, label.c_str()).x + 18 * scale;
    const ImVec2 start{corner.x + picture.x - 16 * scale - width, corner.y + 10 * scale};
    const ImVec2 end{start.x + width, start.y + size + 8 * scale};
    auto* draw = ImGui::GetBackgroundDrawList();
    draw->AddRectFilled(start, end, IM_COL32(4, 18, 20, 215), 5 * scale);
    draw->AddRect(start, end, IM_COL32(70, 170, 170, 150), 5 * scale);
    draw->AddText(font, size, {start.x + 9 * scale, start.y + 4 * scale}, IM_COL32(215, 245, 242, 255), label.c_str());
    return true;
  }

 private:
  rex::ui::IUISystem& ui_;
  std::time_t minute_ = -1;
  std::string clock_, fps_ = "-- FPS";
  double sample_after_ = 0;
};

std::unique_ptr<rex::ui::IDialog> Create(rex::ui::IUISystem& ui) { return std::make_unique<HudDialog>(ui); }
}  // namespace

void ShowHdrSquares() { squares_wanted = true; }

rex::Result<void> RegisterSettings(rex::SettingsRegistry& settings) { return settings.Register(hud_settings); }

rex::Result<void> Attach(rex::ui::IUISystem& ui) {
  const rex::ui::OverlayConfig overlays[] = {{kName, {}, Create}};
  REX_TRY_VOID(ui.AddOverlays(overlays));
  ui.ShowOverlay(kName, true);
  return rex::Ok();
}
}  // namespace hawx::hud
