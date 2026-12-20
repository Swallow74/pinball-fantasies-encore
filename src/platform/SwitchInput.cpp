#include "platform/SwitchInput.h"

#ifdef __SWITCH__
#include <switch.h>
#include <switch/applets/swkbd.h>

#include <cctype>
#include <string>

#include "core/Log.h"

namespace encore {
namespace {

struct Mapping {
  u64 buttons;
  Key key;
};

constexpr std::array<Mapping, 11> kUnpaused = {{
    {HidNpadButton_L | HidNpadButton_ZL, Key::ShiftLeft},
    {HidNpadButton_R | HidNpadButton_ZR, Key::ShiftRight},
    {HidNpadButton_Up, Key::ArrowUp},
    {HidNpadButton_Down, Key::ArrowDown},
    {HidNpadButton_Left, Key::ArrowLeft},
    {HidNpadButton_Right, Key::ArrowRight},
    {HidNpadButton_A, Key::Enter},
    {HidNpadButton_B | HidNpadButton_Minus, Key::Escape},
    {HidNpadButton_X, Key::Space},
    {HidNpadButton_Plus, Key::P},
    {HidNpadButton_Y, Key::A},
}};

constexpr std::array<Mapping, 6> kPaused = {{
    {HidNpadButton_L | HidNpadButton_Y, Key::A},
    {HidNpadButton_R, Key::S},
    {HidNpadButton_ZL, Key::M},
    {HidNpadButton_ZR, Key::R},
    {HidNpadButton_B | HidNpadButton_Minus, Key::Escape},
    {HidNpadButton_Plus, Key::P},
}};

// Front menu: the original picks a table with F1-F4 and opens the options with F5;
// the shoulders stand for the four tables (flippers do nothing in the menu).
constexpr std::array<Mapping, 13> kMenu = {{
    {HidNpadButton_L, Key::F1},
    {HidNpadButton_R, Key::F2},
    {HidNpadButton_ZL, Key::F3},
    {HidNpadButton_ZR, Key::F4},
    {HidNpadButton_X, Key::F5},
    {HidNpadButton_Up, Key::ArrowUp},
    {HidNpadButton_Down, Key::ArrowDown},
    {HidNpadButton_Left, Key::ArrowLeft},
    {HidNpadButton_Right, Key::ArrowRight},
    {HidNpadButton_A, Key::Enter},
    {HidNpadButton_B | HidNpadButton_Minus, Key::Escape},
    {HidNpadButton_Y, Key::Space},
    {HidNpadButton_Plus, Key::P},
}};

template <std::size_t N>
void pollMode(const PadState& pad, const std::array<Mapping, N>& mappings, std::array<bool, 256>& pressed,
              std::vector<SwitchKeyEvent>& events) {
  const u64 held = padGetButtons(&pad);
  std::array<bool, 256> mapped{};
  for (const Mapping& m : mappings) {
    const auto index = static_cast<std::size_t>(m.key);
    mapped[index] = true;
    const bool now = (held & m.buttons) != 0;
    if (now != pressed[index]) {
      pressed[index] = now;
      events.push_back({m.key, now});
    }
  }
  for (std::size_t i = 0; i < pressed.size(); ++i) {
    if (pressed[i] && !mapped[i]) {
      pressed[i] = false;
      events.push_back({static_cast<Key>(i), false});
    }
  }
}

}  // namespace

SwitchInput::SwitchInput() {
  padConfigureInput(1, HidNpadStyleSet_NpadStandard);
  padInitializeDefault(&pad_);
  pressed_.fill(false);
}

SwitchInput::~SwitchInput() = default;

void SwitchInput::poll(bool paused, bool menu, std::vector<SwitchKeyEvent>& events) {
  padUpdate(&pad_);
  if (menu)
    pollMode(pad_, kMenu, pressed_, events);
  else if (paused)
    pollMode(pad_, kPaused, pressed_, events);
  else
    pollMode(pad_, kUnpaused, pressed_, events);
}

bool SwitchInput::promptInitials(std::array<u8, 3>& out) {
  SwkbdConfig kbd{};
  Result rc = swkbdCreate(&kbd, 0);
  if (R_FAILED(rc)) {
    log::error("swkbdCreate failed: " + std::to_string(rc));
    out = {' ', ' ', ' '};
    return false;
  }
  swkbdConfigMakePresetDefault(&kbd);
  swkbdConfigSetHeaderText(&kbd, "High score initials");
  swkbdConfigSetGuideText(&kbd, "Enter three letters");
  swkbdConfigSetStringLenMin(&kbd, 3);
  swkbdConfigSetStringLenMax(&kbd, 3);
  swkbdConfigSetInitialCursorPos(&kbd, 0);
  char buf[4] = {};
  rc = swkbdShow(&kbd, buf, sizeof(buf));
  swkbdClose(&kbd);
  if (R_FAILED(rc)) {
    out = {' ', ' ', ' '};
    return false;
  }
  for (int i = 0; i < 3; ++i) {
    char c = buf[i];
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    if ((c >= 'A' && c <= 'Z') || c == ' ')
      out[i] = static_cast<u8>(c);
    else
      out[i] = ' ';
  }
  return true;
}

}  // namespace encore
#endif
