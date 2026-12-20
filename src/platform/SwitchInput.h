#pragma once
#ifdef __SWITCH__
#include <switch.h>
#include <array>
#include <vector>

#include "core/Keys.h"

namespace encore {

struct SwitchKeyEvent {
  Key key;
  bool down;
};

/// Reads the Switch's pad and turns it into the game's keys, and asks for initials through the
/// system keyboard when a high score needs them.
class SwitchInput {
 public:
  SwitchInput();
  ~SwitchInput();
  SwitchInput(const SwitchInput&) = delete;
  SwitchInput& operator=(const SwitchInput&) = delete;

  void poll(bool paused, bool menu, std::vector<SwitchKeyEvent>& events);
  static bool promptInitials(std::array<u8, 3>& out);

 private:
  PadState pad_{};
  std::array<bool, 256> pressed_{};
};

}  // namespace encore
#endif
