#pragma once
// H.A.W.X's Game Settings: UNO's tabbed Guide settings page with this game's rows.
#include "hawx_hud.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <SDL3/SDL_video.h>

#include <rex/settings_registry.h>
#include <rexglue_guide/guide.h>

#include "../guide/lang/guide_fonts.h"

namespace hawx::guide {

class GameSettings {
  using Menu = rexglue_guide::Menu;
  struct Row {
    const char* group;
    const char* label;
    const char* key;
  };
  struct Named {
    const char* key;
    std::vector<std::pair<std::string, std::string>> values;  // stored value, label
  };
  static constexpr Row kRows[]{
      {"Display", "Language", "hawx.language"},
      {"Display", "Window Mode", "ui.fullscreen"},
      {"Display", "Monitor", "ui.monitor"},
      {"Display", "Skip Intro Videos", "hawx.skip_intro"},
      {"Display", "Render Resolution", "hawx.render_resolution"},
      {"Display", "Graphics API", "gpu.driver"},
      {"Display", "VSync", "gpu.vsync"},
      {"Display", "HDR output", "gpu.d3d12.hdr"},
      {"Display", "HDR peak brightness (nits)", "gpu.d3d12.hdr_peak_nits"},
      {"Display", "HDR paper white (nits)", "gpu.d3d12.hdr_brightness"},
      {"Display", "HDR black level (0.001 nit steps)", "gpu.d3d12.hdr_black_millinits"},
      {"Display", "HDR saturation (%)", "gpu.d3d12.hdr_saturation"},
      {"Display", "Frame Rate", "hawx.frame_rate"},
      {"Display", "Anisotropic Filtering", "gpu.anisotropic_override"},
      {"Display", "Anti-aliasing", "gpu.xenos.swap_post_effect"},
      {"Display", "Keep Aspect Ratio", "gpu.xenos.present_letterbox"},
      {"Display", "Clock", "hawx.hud.show_clock"},
      {"Display", "FPS Counter", "hawx.hud.show_fps"},
      {"Audio", "Mono Audio", "apu.sdl.mono"},
      {"Audio", "Mute Audio", "apu.mute"},
      {"Audio", "Mute When Unfocused", "apu.mute_unfocused"},
      {"Controls", "Controller Vibration", "hid.vibration"},
      {"Controls", "Vibration Strength", "hawx_controls.vibration_strength"},
      {"Controls", "Horizontal Sensitivity", "hawx_controls.stick_sensitivity_x"},
      {"Controls", "Vertical Sensitivity", "hawx_controls.stick_sensitivity_y"},
      {"Controls", "Left Trigger Deadzone", "hawx_controls.left_trigger_deadzone"},
      {"Controls", "Right Trigger Deadzone", "hawx_controls.right_trigger_deadzone"},
      {"Controls", "Gyro Aiming", "hawx_controls.gyro_aim"},
      {"Controls", "Gyro Sensitivity", "hawx_controls.gyro_sensitivity"},
      {"Controls", "Flight Stick and HOTAS", "hawx_controls.flight_stick"},
      {"Controls", "Reverse Throttle", "hawx_controls.throttle_invert"},
      {"Controls", "Yaw Axis", "hawx_controls.twist_axis"},
      {"Controls", "Throttle Axis", "hawx_controls.throttle_axis"},
      {"Controls", "Guide Button", "hid.guide_button"},
      {"Controls", "Left Stick Deadzone", "hid.left_stick_deadzone"},
      {"Controls", "Right Stick Deadzone", "hid.right_stick_deadzone"},
      {"Controls", "Keyboard and Mouse", "hid.mnk_mode"},
      {"Controls", "Mouse Aim", "hid.mnk_mouse"},
      {"Controls", "Raw Mouse Input", "hawx_controls.mouse_raw"},
      {"Controls", "Horizontal Mouse Sensitivity", "hawx_controls.mouse_sensitivity_x"},
      {"Controls", "Vertical Mouse Sensitivity", "hawx_controls.mouse_sensitivity_y"},
      {"Controls", "Invert Mouse Y", "hawx_controls.mouse_invert_y"},
      {"Controls", "Mouse Acceleration", "hawx_controls.mouse_acceleration"},
      {"Controls", "Mouse Smoothing", "hawx_controls.mouse_smoothing"},
      {"Keyboard & Mouse", "RexLiveless Guide", "rexliveless.guide_key"},
      {"Keyboard & Mouse", "A", "hid.keybind_a"},
      {"Keyboard & Mouse", "B", "hid.keybind_b"},
      {"Keyboard & Mouse", "X", "hid.keybind_x"},
      {"Keyboard & Mouse", "Y", "hid.keybind_y"},
      {"Keyboard & Mouse", "Left Bumper", "hid.keybind_left_shoulder"},
      {"Keyboard & Mouse", "Right Bumper", "hid.keybind_right_shoulder"},
      {"Keyboard & Mouse", "Left Trigger", "hid.keybind_left_trigger"},
      {"Keyboard & Mouse", "Right Trigger", "hid.keybind_right_trigger"},
      {"Keyboard & Mouse", "Left Stick Up", "hid.keybind_lstick_up"},
      {"Keyboard & Mouse", "Left Stick Down", "hid.keybind_lstick_down"},
      {"Keyboard & Mouse", "Left Stick Left", "hid.keybind_lstick_left"},
      {"Keyboard & Mouse", "Left Stick Right", "hid.keybind_lstick_right"},
      {"Keyboard & Mouse", "Left Stick Press", "hid.keybind_lstick_press"},
      {"Keyboard & Mouse", "Right Stick Up", "hid.keybind_rstick_up"},
      {"Keyboard & Mouse", "Right Stick Down", "hid.keybind_rstick_down"},
      {"Keyboard & Mouse", "Right Stick Left", "hid.keybind_rstick_left"},
      {"Keyboard & Mouse", "Right Stick Right", "hid.keybind_rstick_right"},
      {"Keyboard & Mouse", "Right Stick Press", "hid.keybind_rstick_press"},
      {"Keyboard & Mouse", "D-pad Up", "hid.keybind_dpad_up"},
      {"Keyboard & Mouse", "D-pad Down", "hid.keybind_dpad_down"},
      {"Keyboard & Mouse", "D-pad Left", "hid.keybind_dpad_left"},
      {"Keyboard & Mouse", "D-pad Right", "hid.keybind_dpad_right"},
      {"Keyboard & Mouse", "Start", "hid.keybind_start"},
      {"Keyboard & Mouse", "Back", "hid.keybind_back"},
      {"Privacy", "Hide Notifications", "rexliveless.streamer_mode"},
  };

 public:
  explicit GameSettings(std::filesystem::path file) : file_(std::move(file)) {}

  void Draw(Menu& menu) {
    static const std::vector<std::string> groups{"Display", "Audio", "Controls", "Keyboard & Mouse",
                                                 "Privacy"};
    menu.Tabs("Settings Categories", &group_, groups);
    if (group_ >= 0 && size_t(group_) < groups.size()) {
      for (const Row& row : kRows)
        if (groups[group_] == row.group) DrawRow(menu, row);
    }
    const std::string group = group_ >= 0 && size_t(group_) < groups.size() ? groups[group_] : std::string();
    if (group == "Display") {
      menu.Text("The Guide uses this language. The game's own text uses it where the game has it.", Menu::Tone::kDim);
    } else if (group == "Audio") {
      menu.Button("Voice Chat", {.detail = "Disabled", .disabled = true});
      menu.Text("RexLiveless does not currently support voice chat capabilities at this time.", Menu::Tone::kDim);
    }
    menu.Text("Changes marked restart required take effect the next time you start the game.", Menu::Tone::kDim);
    if (!status_.empty()) menu.Text(status_, failed_ ? Menu::Tone::kError : Menu::Tone::kDim);
    if (menu.Button("Save Settings", {.disabled = draft_.empty()})) Save();
    if (menu.Button("Discard Changes and Reload")) {
      draft_.clear();
      status_.clear();
      failed_ = false;
    }
    if (menu.Button("Restore Defaults")) {
      for (const Row& row : kRows)
        if (const auto found = REX_SETTINGS().Find(row.key); found && Editable(*found.value()))
          draft_[row.key] = found.value()->GetDefaultText();
      if (const auto found = REX_SETTINGS().Find("ui.fullscreen_exclusive"); found && Editable(*found.value()))
        draft_["ui.fullscreen_exclusive"] = found.value()->GetDefaultText();
      status_ = "Defaults selected. Save Settings to keep them.";
      failed_ = false;
    }
  }

 private:
  static bool Editable(const rex::SettingBase& setting) {
    return !setting.IsFrozen() && setting.GetLayer() != rex::SettingLayer::kEnvironment &&
           setting.GetLayer() != rex::SettingLayer::kCommandLine;
  }

  // Settings whose stored values need plain names.
  static const Named* NamesFor(std::string_view key) {
    static const std::vector<Named> named{
        {"hawx.render_resolution",
         {{"auto", "Match Desktop"}, {"720p", "1280 x 720"}, {"1080p", "1920 x 1080"}, {"1440p", "2560 x 1440"},
          {"4k", "3840 x 2160"}, {"5k", "5120 x 2880"}, {"8k", "7680 x 4320"}}},
        {"hawx.frame_rate", {{"30", "30 FPS"}, {"60", "60 FPS"}, {"120", "120 FPS"}, {"144", "144 FPS"}, {"165", "165 FPS"}, {"240", "240 FPS"}}},
        {"gpu.driver", {{"d3d12", "Direct3D 12"}, {"vulkan", "Vulkan"}}},
        {"gpu.xenos.swap_post_effect", {{"none", "Off"}, {"fxaa", "On"}}},
        {"gpu.anisotropic_override",
         {{"0", "Off"}, {"2", "2x"}, {"3", "4x"}, {"4", "8x"}, {"5", "16x"}}},
    };
    for (const Named& entry : named)
      if (key == entry.key) return &entry;
    return nullptr;
  }

  // HDR applies and saves as it is changed, so the picture and the test squares follow.
  void DrawHdrRow(Menu& menu, const Row& row, const rex::SettingBase& setting, const std::string& name) {
    const std::string_view key = row.key;
    const std::string value = setting.GetText();
    const auto set = [&](const std::string& text) {
      if (REX_SETTINGS().SetText(key, text) && file_.is_absolute()) (void)REX_SETTINGS().Save(file_);
    };
    if (!Editable(setting)) {
      menu.Button(name, {.detail = value, .disabled = true, .hint = "Set at startup"});
      return;
    }
    if (key == "gpu.d3d12.hdr") {
      bool on = value == "true";
      if (menu.Toggle(name, &on)) set(on ? "true" : "false");
      menu.Text("If you don't know your display's HDR rating (nits), check the manufacturer's website.");
      return;
    }
    const auto& limits = setting.GetConstraints();
    if (!limits.min || !limits.max) return;
    const float step = key == "gpu.d3d12.hdr_peak_nits" ? 50.f : 5.f;
    float number = float(std::strtol(value.c_str(), nullptr, 10));
    if (menu.Slider(name, &number, float(*limits.min), float(*limits.max), step, "%.0f"))
      set(std::to_string(std::lround(number / step) * std::lround(step)));
    if (key == "gpu.d3d12.hdr_peak_nits") {
      menu.Text("Raise peak brightness until the logo in the top square disappears, then go back one step.");
      const auto on = REX_SETTINGS().Find("gpu.d3d12.hdr");
      if (on && on.value()->GetText() == "true") hawx::hud::ShowHdrSquares();
    } else if (key == "gpu.d3d12.hdr_brightness") {
      menu.Text("Paper white sets how bright menus and whites look. The middle square shows it.");
    } else if (key == "gpu.d3d12.hdr_black_millinits") {
      menu.Text("Raise black only until the logo in the bottom square is just visible. Keep 0 if you can already see it.");
    } else {
      menu.Text("Saturation changes colour strength. 100 is the game's own colour.");
      menu.Text("The squares show beside the Guide while HDR output is on. Windows HDR and DirectX 12 are needed.");
    }
  }

  void DrawRow(Menu& menu, const Row& row) {
    const auto found = REX_SETTINGS().Find(row.key);
    if (!found) return;
    const auto& setting = *found.value();
    const auto& limits = setting.GetConstraints();
    std::string name = row.label;
    if (limits.mode == rex::SettingMode::kRequiresRestart) name += " (restart required)";
    std::string value = setting.GetText();
    if (const auto it = draft_.find(row.key); it != draft_.end()) value = it->second;
    const auto set = [&](std::string text) {
      if (text == setting.GetText()) draft_.erase(row.key);
      else draft_[row.key] = std::move(text);
    };
    if (std::string_view(row.key).starts_with("gpu.d3d12.hdr")) {
      DrawHdrRow(menu, row, setting, name);
      return;
    }
    if (std::string_view(row.key) == "hawx.language") {
      // The system's, then every language in the table. A change applies after a restart.
      std::vector<std::string> labels{"System language"};
      for (const auto code : guide_lang::kCodes) labels.emplace_back(guide_lang::LanguageName(code));
      int index = 0;
      for (size_t n = 0; n < guide_lang::kCodes.size(); ++n)
        if (value == guide_lang::kCodes[n]) index = int(n) + 1;
      if (menu.Choice(name, &index, labels) && index >= 0 && index <= int(guide_lang::kCodes.size()))
        set(index ? std::string(guide_lang::kCodes[size_t(index - 1)]) : std::string("system"));
      return;
    }
    if (std::string_view(row.key) == "ui.fullscreen") {
      // Borderless covers the screen without changing its video mode.
      const auto exclusive = REX_SETTINGS().Find("ui.fullscreen_exclusive");
      if (!exclusive) return;
      std::string owns = exclusive.value()->GetText();
      if (const auto it = draft_.find("ui.fullscreen_exclusive"); it != draft_.end()) owns = it->second;
      static const std::vector<std::string> modes{"Borderless", "Exclusive", "Windowed"};
      int index = value != "true" ? 2 : owns == "true" ? 1 : 0;
      if (menu.Choice(name, &index, modes) && index >= 0 && index < 3) {
        set(index == 2 ? "false" : "true");
        const std::string wanted = index == 1 ? "true" : "false";
        if (wanted == exclusive.value()->GetText()) draft_.erase("ui.fullscreen_exclusive");
        else draft_["ui.fullscreen_exclusive"] = wanted;
      }
      return;
    }
    if (std::string_view(row.key) == "ui.monitor") {
      int count = 0;
      SDL_free(SDL_GetDisplays(&count));
      std::vector<std::string> labels{"Default"};
      for (int n = 1; n <= count; ++n) labels.push_back(std::to_string(n));
      int index = int(std::strtol(value.c_str(), nullptr, 10));
      if (index < 0 || index >= int(labels.size())) index = 0;
      if (menu.Choice(name, &index, labels) && index >= 0 && size_t(index) < labels.size())
        set(std::to_string(index));
      return;
    }
    const Named* named = NamesFor(row.key);
    if (!Editable(setting)) {
      std::string shown = value;
      if (named)
        for (const auto& [stored, label] : named->values)
          if (stored == value) shown = label;
      menu.Button(name, {.detail = shown, .disabled = true, .hint = "Set at startup"});
      return;
    }
    if (setting.GetType() == rex::SettingType::kBool) {
      bool on = value == "true" || value == "1";
      if (menu.Toggle(name, &on)) set(on ? "true" : "false");
      return;
    }
    if (named || !limits.allowed.empty()) {
      std::vector<std::string> stored, labels;
      if (named) {
        for (const auto& [raw, label] : named->values) stored.push_back(raw), labels.push_back(label);
      } else {
        stored = labels = limits.allowed;
      }
      auto it = std::find(stored.begin(), stored.end(), value);
      if (it == stored.end()) {  // a value typed into the settings file
        stored.push_back(value);
        labels.push_back(value.empty() ? "Default" : value);
        it = stored.end() - 1;
      }
      int index = int(it - stored.begin());
      if (menu.Choice(name, &index, labels) && index >= 0 && size_t(index) < stored.size()) set(stored[index]);
      return;
    }
    if (limits.min && limits.max && *limits.max > *limits.min) {
      if (setting.GetType() == rex::SettingType::kF64) {
        const bool percent = std::string_view(row.key).ends_with("deadzone");
        const float scale = percent ? 100.f : 1.f;
        const float high = percent ? 99.f : std::min(10.f, float(*limits.max));
        float number = float(std::strtod(value.c_str(), nullptr)) * scale;
        if (menu.Slider(name, &number, float(*limits.min) * scale, high, percent ? 1.f : 0.05f,
                        percent ? "%.0f%%" : "%.2f"))
          set(std::to_string(number / scale));
      } else {
        int number = int(std::strtol(value.c_str(), nullptr, 10));
        if (menu.Number(name, &number, int(*limits.min), int(*limits.max))) set(std::to_string(number));
      }
      return;
    }
    if (setting.GetType() == rex::SettingType::kString && menu.TextField(name, &value, 96)) set(std::move(value));
  }

  void Save() {
    if (!file_.is_absolute()) return Fail("The settings file is unavailable.");
    bool restart = false;
    std::vector<std::pair<std::string, std::string>> changed;
    const auto undo = [&] {
      for (auto it = changed.rbegin(); it != changed.rend(); ++it) (void)REX_SETTINGS().SetText(it->first, it->second);
    };
    for (const auto& [key, value] : draft_) {
      const auto found = REX_SETTINGS().Find(key);
      const std::string old = found ? found.value()->GetText() : std::string();
      if (!found || !Editable(*found.value()) || !REX_SETTINGS().SetText(key, value)) {
        undo();
        return Fail("Could not apply " + key + ". Check that setting and try again.");
      }
      changed.emplace_back(key, old);
      restart |= found.value()->GetConstraints().mode == rex::SettingMode::kRequiresRestart;
    }
    if (!REX_SETTINGS().Save(file_)) {
      undo();
      return Fail("Could not save the settings. Try again.");
    }
    draft_.clear();
    failed_ = false;
    status_ = restart ? "Saved. Restart the game to apply the marked settings." : "Settings saved.";
  }

  void Fail(std::string why) {
    status_ = std::move(why);
    failed_ = true;
  }

  std::filesystem::path file_;
  int group_ = 0;
  std::map<std::string, std::string> draft_;
  std::string status_;
  bool failed_ = false;
};

}  // namespace hawx::guide
