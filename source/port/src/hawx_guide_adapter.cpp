#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <rex/app/app.h>
#include <rex/app/title_app.h>
#include <rexglue_guide/guide.h>

#include "hawx_guide_settings.h"
#include "hawx_dlc.h"
#include "../guide/lang/guide_lang.h"
#include "../guide/src/hawx_recent_players.h"

namespace hawx::guide {

constexpr std::string_view kCreator = "Created By: Blashted <3";
constexpr std::string_view kThanks =
    "Special thanks to the ReXGlue & RexLiveless projects & the RecompLauncher team.";

rexglue_guide::Config MakeConfig(const std::filesystem::path& data_root,
                                const std::filesystem::path& settings_file) {
  rexglue_guide::Config config;
  config.title_name = "Tom Clancy's H.A.W.X";
  config.build = "0.1.0";
  // Keep Guide account storage separate from the title's save folders.
  config.data_dir = data_root / "guide";
  config.config_file = settings_file;
  config.sign_in_description = "Sign in to play online and add friends.";
  config.on_quit = [] { rex::app::RequestShutdown(0); };
  // Game Settings lists these; a name the SDK has not registered is ignored.
  config.show_setting = [](std::string_view name) {
    for (const std::string_view shown :
         {"ui.fullscreen", "ui.resolution", "hawx.render_resolution", "hawx.frame_rate", "gpu.vsync", 
           "gpu.anisotropic_override",
          "gpu.xenos.present_letterbox", "gpu.xenos.swap_post_effect", "hid.vibration", "hid.left_stick_deadzone",
          "hid.right_stick_deadzone", "hid.mnk_mode",
          "gpu.d3d12.hdr", "gpu.d3d12.hdr_peak_nits", "gpu.d3d12.hdr_brightness", "gpu.d3d12.hdr_black_millinits",
          "gpu.d3d12.hdr_saturation",
          "hawx_controls.vibration_strength", "hawx_controls.stick_sensitivity_x", "hawx_controls.stick_sensitivity_y",
          "hawx_controls.left_trigger_deadzone", "hawx_controls.right_trigger_deadzone", "hawx_controls.gyro_aim",
          "hawx_controls.gyro_sensitivity", "hawx_controls.mouse_raw", "hawx_controls.mouse_sensitivity_x",
          "hawx_controls.mouse_sensitivity_y", "hawx_controls.mouse_invert_y", "hawx_controls.mouse_acceleration",
          "hawx_controls.mouse_smoothing", "hawx_controls.flight_stick", "hawx_controls.throttle_invert",
          "hawx_controls.twist_axis", "hawx_controls.throttle_axis"}) {
      if (name == shown) return true;
    }
    return false;
  };
  hawx::recent_players::Store().SetRoot(config.data_dir);
  config.recent_players = [](uint64_t viewer) {
    std::vector<rexglue_guide::RecentPlayer> players;
    for (const auto& peer : hawx::recent_players::Store().List(viewer)) {
      players.push_back({peer.xuid, peer.tag, peer.seen});
    }
    return players;
  };
  return config;
}

// UNO's other rows, in its order. What H.A.W.X lacks says so when chosen.
void AddMenus(const std::filesystem::path& settings_file) {
  using rexglue_guide::MenuPlace;
  const auto lacking = [](const char* id, const char* title, MenuPlace place, const char* what) {
    rexglue_guide::AddMenu({.id = id, .title = title, .place = place, .build = [](rexglue_guide::Menu&) {},
                            .unsupported = std::string("This game does not support ") + what + "."});
  };
  lacking("hawx.progression", "Progression", MenuPlace::kGamesRow, "progression yet");
  // The packs loaded from the player's DLC folder.
  rexglue_guide::AddMenu({.id = "hawx.download_content", .title = "Download Content", .place = MenuPlace::kGamesRow,
                          .build = [](rexglue_guide::Menu& menu) {
    const auto packs = hawx::dlc::Names();
    if (packs.empty()) menu.Text("No DLC or mods found.");
    for (const auto& name : packs) menu.Text(name);
    std::string folder = guide_lang::Trs("DLC/Mods Folder: {}");
    if (const auto at = folder.find("{}"); at != std::string::npos)
      folder.replace(at, 2, rex::string::PathToUTF8(hawx::dlc::mods_folder));
    menu.Text(folder, rexglue_guide::Menu::Tone::kDim);
  }});
  lacking("hawx.my_avatars", "My Avatars", MenuPlace::kGamesRow, "avatars");
  auto settings = std::make_shared<GameSettings>(settings_file);
  rexglue_guide::AddMenu({.id = "hawx.game_settings", .title = "Game Settings", .place = MenuPlace::kSettingsRow,
                          .build = [settings](rexglue_guide::Menu& menu) { settings->Draw(menu); }});
  lacking("hawx.custom_music", "Custom Music", MenuPlace::kSettingsRow, "custom music yet");
  rexglue_guide::AddMenu({.id = "hawx.cosmetics", .title = "Cosmetics", .place = MenuPlace::kRightBlade,
                          .build = [](rexglue_guide::Menu& menu) { menu.Text("This game does not support cosmetics yet."); }});
}

rex::Result<void> RegisterSettings(rex::SettingsRegistry& registry) {
  return rexglue_guide::RegisterSettings(registry);
}

rex::Result<void> Attach(rex::app::TitleApp& app, const std::filesystem::path& data_root,
                         const std::filesystem::path& settings_file) {
  auto result = rexglue_guide::Install(app.GetUI(), MakeConfig(data_root, settings_file));
  if (result) AddMenus(settings_file);
  return result;
}

void Detach() {
  rexglue_guide::Shutdown();
}

}  // namespace hawx::guide
