#pragma once
// Skip intro videos: empty stand-ins laid over the game's logo and intro movies. The player's
// game files are not touched.
#include <filesystem>
#include <fstream>

#include <rex/filesystem/file_system.h>
#include <rex/logging/log_category.h>

namespace hawx::skip_intro {

inline void Install(rex::filesystem::IFileSystem& files, const std::filesystem::path& data_root) {
  constexpr const char* kMovies[]{"logo_wide",        "UBIpresents",    "UBIpresents_fr", "UBIpresents_ger",
                                  "UBIpresents_it",   "UBIpresents_sp", "intro_movie"};
  const auto folder = data_root / "skip-intro";
  std::error_code error;
  std::filesystem::create_directories(folder / "Data" / "Movies", error);
  for (const char* name : kMovies)
    std::ofstream(folder / "Data" / "Movies" / (std::string(name) + ".wmv"), std::ios::binary);
  if (const auto added = files.AddVFSOverlay("game:", {folder, nullptr}); !added)
    REXSYS_WARN("H.A.W.X skip intro: {}", added.error().GetDescription());
}

}  // namespace hawx::skip_intro
