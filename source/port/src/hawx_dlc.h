#pragma once
// The player's own add-on packages. Anything for this game in <data>/DLC (DLC/Mods and other
// subfolders included) is registered where it is at launch; nothing is copied or changed.
#include <algorithm>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

#include <rex/logging/log_category.h>
#include <rex/string/text.h>
#include <rex/xam/content_manager.h>

namespace hawx::dlc {

inline std::mutex mutex;
inline std::vector<std::string> names;  // for the Guide's Download Content page
inline std::filesystem::path mods_folder;

inline void Install(rex::xam::IContentManager& content, const std::filesystem::path& folder) {
  constexpr u32 kTitleId = 0x55530816;
  std::error_code error;
  mods_folder = (folder / "Mods").lexically_normal().make_preferred();
  std::filesystem::create_directories(mods_folder, error);
  std::vector<std::string> found, files;
  for (std::filesystem::recursive_directory_iterator file(folder, error), end; !error && file != end;
       file.increment(error)) {
    if (!file->is_regular_file(error)) continue;
    const auto info = content.InspectPackage(file->path());
    if (!info || info->title_id != kTitleId ||
        info->content_type != rex::kernel::XContentType::kMarketplaceContent)
      continue;
    rex::xam::InstallOptions options;
    options.require_running_title = false;
    options.extract = false;
    const auto installed = content.InstallContent(file->path(), options);
    if (!installed) {
      REXSYS_WARN("H.A.W.X DLC: {}", installed.error().GetDescription());
      continue;
    }
    files.push_back(installed->GetFileName());
    const auto english = info->display_names.find(rex::kernel::XLanguage::kEnglish);
    const auto& shown = english != info->display_names.end() ? english->second
                        : info->display_names.empty()        ? std::u16string()
                                                             : info->display_names.begin()->second;
    found.push_back(shown.empty() ? rex::string::PathToUTF8(file->path().filename()) : rex::string::ToUTF8(shown));
  }
  if (error) {
    REXSYS_WARN("H.A.W.X DLC: the DLC folder could not be read fully");
  } else {
    // Forget packages the player has taken out of the folder (this only removes the registration).
    for (const auto& old : content.ListInstalledPackages(kTitleId)) {
      if (old.in_place && std::find(files.begin(), files.end(), old.data.GetFileName()) == files.end())
        (void)content.DeleteContent(0, old.data);
    }
  }
  REXSYS_INFO("H.A.W.X DLC: {} package(s) ready", found.size());
  std::sort(found.begin(), found.end());
  std::lock_guard lock(mutex);
  names = std::move(found);
}

inline std::vector<std::string> Names() {
  std::lock_guard lock(mutex);
  return names;
}

}  // namespace hawx::dlc
