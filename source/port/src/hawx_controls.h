#pragma once
#include <cstdint>

#include <rex/settings_registry.h>

// Mouse, controller, vibration and gyro settings. Every default leaves the
// game's input as the runtime gives it.
namespace hawx::controls {
rex::Result<void> RegisterSettings(rex::SettingsRegistry& registry);
// Reshapes the XINPUT_STATE the game is about to read (big-endian, 16 bytes).
void AdjustPad(uint32_t user, uint8_t* state);
}
