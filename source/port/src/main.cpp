#include <algorithm>
#include <chrono>
#include <thread>
#include <cmath>
#include <filesystem>
#include <string>
#include <string_view>

#include <windows.h>

#include <SDL3/SDL_hints.h>

#include <rex/app/app.h>
#include <rex/app/title_app.h>
#include <rex/gpu/graphics_system.h>
#include <rex/logging/log_category.h>
#include <rex/setting.h>
#include <rex/settings_registry.h>
#include <rex/path_settings.h>
#include <rex/ui/ui_system.h>
#include <rexglue_guide/guide.h>

#include "generated/default/hawx_init.h"
#include "hawx_controls.h"
#include "hawx_hud.h"
#include "hawx_dlc.h"
#include "hawx_skip_intro.h"
#include "../guide/lang/guide_lang.h"

namespace hawx::guide {
rex::Result<void> RegisterSettings(rex::SettingsRegistry& registry);
rex::Result<void> Attach(rex::app::TitleApp& app, const std::filesystem::path& data_root,
                         const std::filesystem::path& settings_file);
void Detach();
}

namespace {

// The first of <exe>/<name>, then the same in each parent up to the developer root.
std::filesystem::path Nearby(const std::filesystem::path& start, const char* name) {
  std::filesystem::path directory = start;
  for (int depth = 0; depth < 3; ++depth, directory = directory.parent_path()) {
    std::error_code ec;
    if (std::filesystem::is_directory(directory / name, ec)) return directory / name;
  }
  return {};
}

// The draw scale steps from the game's own 1280x720.
rex::i32 RenderScale(std::string_view choice) {
  if (choice == "720p") return 1;
  if (choice == "1080p" || choice == "1440p") return 2;
  if (choice == "4k") return 3;
  if (choice == "5k") return 4;
  if (choice == "8k") return 6;
  DEVMODEW mode{};
  mode.dmSize = sizeof(mode);
  if (!EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode)) return 1;
  // The picture keeps 16:9, so the tighter side of the desktop decides.
  const double steps = std::min(mode.dmPelsWidth / 1280.0, mode.dmPelsHeight / 720.0);
  return std::clamp(static_cast<rex::i32>(std::ceil(steps - 0.1)), 1, 6);
}

class DisplaySettings final : public rex::SettingOwner {
 public:
  DisplaySettings() : SettingOwner("hawx") {}
  REX_SETTING(std::string, render_resolution, "auto",
              "Render resolution: auto (desktop), 720p, 1080p, 1440p, 4k, 5k or 8k", rex::kRequiresRestart);
  REX_SETTING(std::string, frame_rate, "60", "Frame rate lock: 30, 60, 120, 144, 165 or 240 FPS");
  REX_SETTING(std::string, language, "system", "Language: system, or a code such as en, ja, de, zh or ar",
              rex::kRequiresRestart);
  REX_SETTING(bool, skip_intro, false, "Skip Intro Videos", rex::kRequiresRestart);
};
DisplaySettings display_settings;

// The Guide's language: the player's choice, or Windows'. One the table lacks shows English.
std::string GuideLanguage(const std::string& choice) {
  if (choice != "system") return choice;
  wchar_t name[LOCALE_NAME_MAX_LENGTH]{};
  if (GetUserDefaultLocaleName(name, LOCALE_NAME_MAX_LENGTH)) {
    std::string locale;  // such as "zh-TW" or "zh-Hant-HK"
    for (const wchar_t* at = name; *at; ++at) locale += char(*at);
    const auto first = locale.find('-'), last = locale.rfind('-');
    const auto country = first == std::string::npos ? std::string() : locale.substr(last + 1);
    return guide_lang::SystemCode(locale.substr(0, first), country);
  }
  return "en";
}
}  // namespace

class HawxApp : public rex::app::TitleApp {
 public:
  HawxApp() : TitleApp("hawx", GetRecompiledModule()) {}

 protected:
  rex::Result<void> OnConfigure(rex::SettingsRegistry& settings) override {
    // The SDK console opens on the same key as the Guide; move it out of the way.
    (void)settings.SetText(rex::SettingLayer::kLock, "ui.bind.console", "F10");
    // Skipping draws while shaders compile leaves one-time off-screen textures wrong
    // on a first run, so compile them in place. The config file can turn this back on.
    (void)settings.SetText(rex::SettingLayer::kTitle, "gpu.xenos.async_shader_compilation", "false");
    // Wii Remotes are off in SDL unless a game asks. Before gamepads start.
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_WII, "1");
    // No VRR setting: the display's variable refresh is used whenever it has it.
    (void)settings.SetText(rex::SettingLayer::kLock, "gpu.d3d12.allow_tearing", "true");
    wchar_t exe[1024];
    const unsigned long length = GetModuleFileNameW(nullptr, exe, 1024);
    const auto here = std::filesystem::path(std::wstring(exe, length)).parent_path();
    // Command line and config file values override these.
    for (const auto& [setting, folder] : {std::pair{"title.game_root", "game"}, std::pair{"title.update_root", "update"}}) {
      if (const auto path = Nearby(here, folder); !path.empty()) {
        const auto text = path.u8string();
        (void)settings.SetText(rex::SettingLayer::kTitle, setting, std::string(text.begin(), text.end()));
      }
    }
    auto result = TitleApp::OnConfigure(settings);
    if (!result) return result;
    result = settings.Register(display_settings);
    if (!result) return result;
    result = hawx::hud::RegisterSettings(settings);
    if (!result) return result;
    // The config file and command line load after this, so follow the choice until the
    // renderer starts. Not Lock(): the first lock is final and would hold the default.
    const auto apply = [this](const std::string& choice) {
      const rex::i32 scale = RenderScale(choice);
      auto& graphics = GetGraphics().GetSettings();
      for (auto* axis : {&graphics.resolution_scale_x, &graphics.resolution_scale_y})
        if (auto set = axis->SetText(rex::SettingLayer::kRuntime, std::to_string(scale)); !set)
          REXSYS_WARN("{}", set.error().GetDescription());
    };
    apply(display_settings.render_resolution.Get());
    follow_resolution_ = display_settings.render_resolution.OnChange(apply);
    // Not Lock(): the player can switch between 30 and 60 while the game runs.
    const auto pace = [this](const std::string& choice) {
      const bool fast = choice == "120" || choice == "144" || choice == "165" || choice == "240";
      auto& graphics = GetGraphics().GetSettings();
      if (auto set = graphics.frame_limit.SetText(rex::SettingLayer::kRuntime,
                                                  fast || choice == "30" ? choice : std::string("60")); !set)
        REXSYS_WARN("{}", set.error().GetDescription());
      // The guest's vertical blank holds the game to 60 unless it is raised with the limit.
      if (auto set = graphics.vblank_rate.SetText(rex::SettingLayer::kRuntime, fast ? choice : std::string("0")); !set)
        REXSYS_WARN("{}", set.error().GetDescription());
    };
    pace(display_settings.frame_rate.Get());
    follow_frame_rate_ = display_settings.frame_rate.OnChange(pace);
    // The game has one 16:9 layout and squeezes it for any other screen it is told about, so it is
    // always told 720p: other screen shapes get black bars instead of a stretched picture.
    (void)settings.SetText(rex::SettingLayer::kLock, "ui.video_mode_width", "1280");
    (void)settings.SetText(rex::SettingLayer::kLock, "ui.video_mode_height", "720");
    result = hawx::controls::RegisterSettings(settings);
    if (!result) return result;
    // The mouse is turned into stick movement by hawx_controls.cpp, with its own settings.
    (void)settings.SetText(rex::SettingLayer::kLock, "hid.mnk_sensitivity", "0.01");
    rexglue_guide::SetPadFilter(hawx::controls::AdjustPad);
    return hawx::guide::RegisterSettings(settings);
  }

  rex::Result<void> OnInit() override {
    auto result = TitleApp::OnInit();
    if (!result) return result;
    follow_resolution_ = {};
    REXSYS_INFO("H.A.W.X render resolution: {} ({}x{})", display_settings.render_resolution.Get(),
                1280 * GetGraphics().GetSettings().resolution_scale_x.Get(),
                720 * GetGraphics().GetSettings().resolution_scale_y.Get());
    // Before the title starts: it reads the console language once. The disc has
    // English, French, Spanish, Italian and German; anything else plays in English.
    guide_lang::SetLanguage(GuideLanguage(display_settings.language.Get()));
    const int xbox = static_cast<int>(guide_lang::XboxLanguage());
    const int language = xbox >= 3 && xbox <= 6 ? xbox : 1;
    if (const auto set = REX_SETTINGS().SetText("kernel.user_language", std::to_string(language)); !set)
      REXSYS_WARN("Language not applied: {}", set.error().GetDescription());
    REXSYS_INFO("H.A.W.X language: {} (XLanguage {})", display_settings.language.Get(), language);
    rexglue_guide::ConfigureFonts(&GetUI().GetFonts());
    rexglue_guide::AddCredit("Created By", "Blashted <3");
    rexglue_guide::AddCredit("Special thanks", "ReXGlue, RexLiveless, and the RecompLauncher team.");
    return hawx::hud::Attach(GetUI());
  }

  rex::Result<void> OnTitleLaunch(rex::kernel::TitleRuntime& title) override {
    auto result = TitleApp::OnTitleLaunch(title);
    if (!result) return result;
    if (!title.IsLoaded() || title.GetTitleID() != 0x55530816)
      return rex::Err(rex::ErrorCategory::kValidation, "This build needs the verified H.A.W.X title");
    if (display_settings.skip_intro.Get())
      hawx::skip_intro::Install(title.GetFileSystem(), REX_PATHS().user_root.Get().parent_path());
    // The player's own add-on packages, before the game looks for them.
    hawx::dlc::Install(title.GetContentManager(), REX_PATHS().user_root.Get().parent_path() / "DLC");
    result = hawx::guide::Attach(*this, REX_PATHS().user_root.Get().parent_path(),
                                  REX_PATHS().config_file.Get());
    guide_attached_ = static_cast<bool>(result);
    return result;
  }

  void OnTitleUnload(rex::kernel::TitleRuntime& title) override {
    if (guide_attached_) {
      hawx::guide::Detach();
      guide_attached_ = false;
    }
    TitleApp::OnTitleUnload(title);
  }

  void OnStop() override {
    // A game thread can fail to end when the window is closed while the game is loading or
    // waiting on its keyboard, leaving a frozen program. Saves are written by then, so end
    // the process if closing stalls (as Full Auto does).
    std::thread([] {
      std::this_thread::sleep_for(std::chrono::seconds(8));
      REXSYS_WARN("Closing stalled; ending the process");
      TerminateProcess(GetCurrentProcess(), 0);
    }).detach();
    TitleApp::OnStop();
  }

  void OnTitleExit(rex::kernel::TitleExitReason reason) override {
    if (reason == rex::kernel::TitleExitReason::kNormalExit ||
        reason == rex::kernel::TitleExitReason::kHardExit) {
      rex::app::RequestShutdown(0);
      return;
    }
    TitleApp::OnTitleExit(reason);
  }

 private:
  bool guide_attached_ = false;
  rex::ScopeGuard follow_resolution_;
  rex::ScopeGuard follow_frame_rate_;
};

REX_TITLE_APP(HawxApp)
