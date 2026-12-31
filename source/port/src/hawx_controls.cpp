// Mouse, controller, vibration and gyro settings (hawx_controls.h).
#include "generated/default/hawx_funcs.h"

#include <rex/ppc/hook.h>
#include <rex/settings_registry.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>

#include "../guide/src/guest.h"
#include "hawx_controls.h"

namespace {

class Settings final : public rex::SettingOwner {
 public:
  Settings() : SettingOwner("hawx_controls") {}
  REX_SETTING(bool, mouse_raw, true, "Use the mouse's own movement, without the system pointer speed");
  REX_SETTING(rex::f64, mouse_sensitivity_x, 1.0, "Horizontal mouse sensitivity", rex::Range{0.1, 5.0});
  REX_SETTING(rex::f64, mouse_sensitivity_y, 1.0, "Vertical mouse sensitivity", rex::Range{0.1, 5.0});
  REX_SETTING(bool, mouse_invert_y, false, "Invert the mouse's up and down");
  REX_SETTING(bool, mouse_acceleration, false, "Faster mouse movement turns further");
  REX_SETTING(bool, mouse_smoothing, false, "Average mouse movement over two reads");
  REX_SETTING(rex::f64, stick_sensitivity_x, 1.0, "Horizontal flight stick sensitivity", rex::Range{0.25, 2.0});
  REX_SETTING(rex::f64, stick_sensitivity_y, 1.0, "Vertical flight stick sensitivity", rex::Range{0.25, 2.0});
  REX_SETTING(rex::f64, left_trigger_deadzone, 0.0, "Left trigger deadzone", rex::Range{0.0, 0.9});
  REX_SETTING(rex::f64, right_trigger_deadzone, 0.0, "Right trigger deadzone", rex::Range{0.0, 0.9});
  REX_SETTING(rex::f64, vibration_strength, 1.0, "Vibration strength", rex::Range{0.0, 1.0});
  REX_SETTING(bool, gyro_aim, false, "Fly by tilting a DualSense or Switch controller");
  REX_SETTING(rex::f64, gyro_sensitivity, 1.0, "Gyro sensitivity", rex::Range{0.1, 5.0});
  REX_SETTING(bool, flight_stick, true, "Fly with a flight stick or HOTAS");
  REX_SETTING(bool, throttle_invert, false, "Reverse the flight stick's throttle");
  REX_SETTING(rex::i32, twist_axis, 2, "Flight stick axis that yaws (twist or rudder); -1 for none", rex::Range{-1, 7});
  REX_SETTING(rex::i32, throttle_axis, 3, "Flight stick or throttle axis for speed; -1 for none", rex::Range{-1, 7});
} settings;

std::atomic<bool> focused{true};
std::mutex mouse_mutex;
float mouse_dx = 0, mouse_dy = 0;

bool SDLCALL Watch(void*, SDL_Event* event) {
  if (event->type == SDL_EVENT_MOUSE_MOTION) {
    std::lock_guard lock(mouse_mutex);
    mouse_dx += event->motion.xrel;
    mouse_dy += event->motion.yrel;
  } else if (event->type == SDL_EVENT_WINDOW_FOCUS_LOST) {
    focused = false;
  } else if (event->type == SDL_EVENT_WINDOW_FOCUS_GAINED) {
    focused = true;
  }
  return true;
}

bool Flag(const char* name) {
  const auto found = REX_SETTINGS().Find(name);
  return found && found.value()->GetText() == "true";
}

int16_t Get16(const uint8_t* p) { return int16_t((p[0] << 8) | p[1]); }
void Put16(uint8_t* p, float v) {
  const auto n = int16_t(std::clamp(v, -32768.0f, 32767.0f));
  p[0] = uint8_t(uint16_t(n) >> 8);
  p[1] = uint8_t(n);
}

uint8_t Trigger(uint8_t value, double zone) {
  if (zone <= 0.0) return value;
  const float v = value / 255.0f, z = float(zone);
  return v <= z ? 0 : uint8_t(std::lround((v - z) / (1.0f - z) * 255.0f));
}

SDL_Gamepad* GyroPad() {
  int count = 0;
  SDL_JoystickID* ids = SDL_GetGamepads(&count);
  SDL_Gamepad* found = nullptr;
  for (int i = 0; ids && i < count && !found; ++i) {
    SDL_Gamepad* pad = SDL_GetGamepadFromID(ids[i]);
    if (pad && SDL_GamepadHasSensor(pad, SDL_SENSOR_GYRO)) found = pad;
  }
  SDL_free(ids);
  return found;
}

// Flight sticks and throttles are joysticks SDL has no gamepad layout for, so the runtime
// ignores them. They are added here on top of the controller or keyboard:
// stick = left stick, trigger = B (cannon), thumb = A (missile), then X, Y, LB, RB, Back,
// Start, LS, RS; hat = D-pad; twist = LB / RB (yaw); throttle = RT forward, LT back.
void AddFlightStick(uint8_t* state) {
  int count = 0;
  SDL_JoystickID* ids = SDL_GetJoysticks(&count);
  SDL_Joystick* stick = nullptr;
  SDL_Joystick* throttle = nullptr;
  for (int i = 0; ids && i < count; ++i) {
    if (SDL_IsGamepad(ids[i])) continue;
    SDL_Joystick* device = SDL_GetJoystickFromID(ids[i]);
    if (!device) device = SDL_OpenJoystick(ids[i]);
    if (!device) continue;
    if (SDL_GetJoystickType(device) == SDL_JOYSTICK_TYPE_THROTTLE) {
      if (!throttle) throttle = device;
    } else if (!stick && SDL_GetNumJoystickAxes(device) >= 2 && SDL_GetNumJoystickButtons(device) >= 2) {
      stick = device;
    }
  }
  SDL_free(ids);
  if (!stick && !throttle) return;

  const auto axis = [](SDL_Joystick* device, int n) {
    if (!device || n < 0 || n >= SDL_GetNumJoystickAxes(device)) return 0.0f;
    return std::clamp(SDL_GetJoystickAxis(device, n) / 32767.0f, -1.0f, 1.0f);
  };
  uint16_t buttons = uint16_t((state[4] << 8) | state[5]);
  if (stick) {
    const float x = axis(stick, 0), y = axis(stick, 1);
    if (std::fabs(x) > 0.08f) Put16(state + 8, x * 32767.0f * float(settings.stick_sensitivity_x.Get()));
    // Pushing forward reads negative on a joystick and positive on a controller.
    if (std::fabs(y) > 0.08f) Put16(state + 10, -y * 32767.0f * float(settings.stick_sensitivity_y.Get()));
    static constexpr uint16_t kButtons[] = {0x2000, 0x1000, 0x4000, 0x8000, 0x0100,
                                            0x0200, 0x0020, 0x0010, 0x0040, 0x0080};
    const int held = std::min(SDL_GetNumJoystickButtons(stick), int(std::size(kButtons)));
    for (int n = 0; n < held; ++n)
      if (SDL_GetJoystickButton(stick, n)) buttons |= kButtons[n];
    if (SDL_GetNumJoystickHats(stick) > 0) {
      const Uint8 hat = SDL_GetJoystickHat(stick, 0);
      if (hat & SDL_HAT_UP) buttons |= 0x0001;
      if (hat & SDL_HAT_DOWN) buttons |= 0x0002;
      if (hat & SDL_HAT_LEFT) buttons |= 0x0004;
      if (hat & SDL_HAT_RIGHT) buttons |= 0x0008;
    }
    const float twist = axis(stick, settings.twist_axis.Get());
    if (twist < -0.5f) buttons |= 0x0100;
    if (twist > 0.5f) buttons |= 0x0200;
  }
  state[4] = uint8_t(buttons >> 8);
  state[5] = uint8_t(buttons);

  SDL_Joystick* lever = throttle ? throttle : stick;
  const int n = settings.throttle_axis.Get();
  if (!lever || n < 0 || n >= SDL_GetNumJoystickAxes(lever)) return;
  // A lever rests anywhere, so it does nothing until it is first moved.
  static SDL_JoystickID seen = 0;
  static float start = 0;
  static bool moved = false;
  const float raw = axis(lever, n);
  if (seen != SDL_GetJoystickID(lever)) seen = SDL_GetJoystickID(lever), start = raw, moved = false;
  if (!moved && std::fabs(raw - start) < 0.05f) return;
  moved = true;
  const float push = settings.throttle_invert.Get() ? raw : -raw;  // forward is faster
  const auto pull = [](float amount) { return uint8_t(std::lround(std::clamp((amount - 0.15f) / 0.85f, 0.0f, 1.0f) * 255.0f)); };
  state[7] = std::max(state[7], pull(push));
  state[6] = std::max(state[6], pull(-push));
}

}  // namespace

namespace hawx::controls {

rex::Result<void> RegisterSettings(rex::SettingsRegistry& registry) { return registry.Register(settings); }

void AdjustPad(uint32_t user, uint8_t* state) {
  static const bool watching = SDL_AddEventWatch(Watch, nullptr);
  (void)watching;
  if (user != 0) return;
  static std::mutex mutex;
  std::lock_guard lock(mutex);
  static float last_dx = 0, last_dy = 0;
  static bool raw_applied = true;
  uint8_t before[12];
  std::copy(state + 4, state + 16, before);

  if (const bool raw = settings.mouse_raw.Get(); raw != raw_applied) {
    SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE, raw ? "0" : "1");
    raw_applied = raw;
  }

  state[6] = Trigger(state[6], settings.left_trigger_deadzone.Get());
  state[7] = Trigger(state[7], settings.right_trigger_deadzone.Get());

  // The left stick flies the plane.
  float lx = Get16(state + 8), ly = Get16(state + 10);
  lx *= float(settings.stick_sensitivity_x.Get());
  ly *= float(settings.stick_sensitivity_y.Get());
  if (settings.gyro_aim.Get()) {
    if (SDL_Gamepad* pad = GyroPad()) {
      float g[3]{};
      if (!SDL_GamepadSensorEnabled(pad, SDL_SENSOR_GYRO)) {
        SDL_SetGamepadSensorEnabled(pad, SDL_SENSOR_GYRO, true);
      } else if (SDL_GetGamepadSensorData(pad, SDL_SENSOR_GYRO, g, 3)) {
        const float k = 32767.0f / 4.0f * float(settings.gyro_sensitivity.Get());
        if (std::fabs(g[2]) > 0.03f) lx -= g[2] * k;  // roll
        if (std::fabs(g[0]) > 0.03f) ly -= g[0] * k;  // pitch
      }
    }
  }
  Put16(state + 8, lx);
  Put16(state + 10, ly);
  if (focused && settings.flight_stick.Get()) AddFlightStick(state);

  // The mouse moves the camera (the right stick).
  float dx, dy;
  {
    std::lock_guard mouse(mouse_mutex);
    dx = mouse_dx;
    dy = mouse_dy;
    mouse_dx = mouse_dy = 0;
  }
  if (focused && Flag("hid.mnk_mode") && Flag("hid.mnk_mouse")) {
    if (settings.mouse_smoothing.Get()) {
      const float sx = (dx + last_dx) * 0.5f, sy = (dy + last_dy) * 0.5f;
      last_dx = dx;
      last_dy = dy;
      dx = sx;
      dy = sy;
    }
    float gain = 200.0f;  // the runtime's own scale per count; its setting is held at its smallest (main.cpp)
    if (settings.mouse_acceleration.Get()) gain *= 1.0f + std::min(std::hypot(dx, dy) / 40.0f, 1.0f);
    const float down = settings.mouse_invert_y.Get() ? -1.0f : 1.0f;
    Put16(state + 12, Get16(state + 12) + dx * gain * float(settings.mouse_sensitivity_x.Get()));
    Put16(state + 14, Get16(state + 14) - dy * down * gain * float(settings.mouse_sensitivity_y.Get()));
  }

  // The game looks again only when the packet number moves.
  static uint8_t shown[12];
  static uint8_t flip = 0;
  if (!std::equal(before, before + 12, state + 4) && !std::equal(shown, shown + 12, state + 4)) flip ^= 1;
  std::copy(state + 4, state + 16, shown);
  state[3] ^= flip;
}

}  // namespace hawx::controls

// Vibration strength: XamInputSetState(user, flags, XINPUT_VIBRATION*).
extern "C" REX_FUNC(__imp__XamInputSetState) {
  using namespace rexglue_guide::guest;
  uint8_t* motors = At(ctx.r5.u32);
  const float strength = float(settings.vibration_strength.Get());
  uint8_t original[4];
  if (motors && strength < 1.0f) {
    std::copy(motors, motors + 4, original);
    for (int i = 0; i < 4; i += 2) {
      const auto v = uint16_t(((original[i] << 8) | original[i + 1]) * strength);
      motors[i] = uint8_t(v >> 8);
      motors[i + 1] = uint8_t(v);
    }
  }
  CallOriginal("__imp__XamInputSetState", ctx, base);
  if (motors && strength < 1.0f) std::copy(original, original + 4, motors);
}
