// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstdint>
#include <limits>

namespace Emulation
{
// MIDI 1 has no note identity, and a keyboard does not pair its messages: a key
// struck again from half-way sends a second note-on and one note-off, and a busy
// port may drop a note-off. A note-off therefore ends its key, whatever number of
// note-ons preceded it, so that no lost or extra message outlives the next release.
// One entry per channel/key serves coalesced retriggers and last-note-priority mono lines.
struct HeldNotes
{
  struct Key
  {
    uint64_t order{};
    int velocity{};
    bool held{};
  };
  struct Selection
  {
    int channel{-1}, note{-1};
    uint64_t order{};
  };
  std::array<std::array<Key, 128>, 16> keys{};
  uint64_t sequence{};

  bool press(int channel, int note, int velocity, bool accepted = true) noexcept
  {
    if(sequence == std::numeric_limits<uint64_t>::max()) return false;
    if(accepted)
    {
      auto& key = keys[channel][note];
      key.order = ++sequence; key.velocity = velocity; key.held = true;
    }
    return true;
  }
  bool release(int channel, int note, bool pedal) noexcept
  {
    auto& key = keys[channel][note];
    if(!key.held) return false;
    key.held = false;
    if(!pedal) key.order = 0;
    return true;
  }
  void releasePedal(int channel) noexcept
  {
    for(auto& key : keys[channel]) if(!key.held) key.order = 0;
  }
  void stopChannel(int channel, bool pedal) noexcept
  {
    for(auto& key : keys[channel])
    {
      key.held = false;
      if(!pedal) key.order = 0;
    }
  }
  void stop() noexcept
  {
    for(int channel = 0; channel < 16; ++channel) stopChannel(channel, false);
  }
  Selection latest(int channel = -1, int excludedChannel = -1) const noexcept
  {
    Selection result;
    const int first = channel < 0 ? 0 : channel;
    const int end = channel < 0 ? 16 : channel + 1;
    for(int ch = first; ch < end; ++ch)
      if(ch != excludedChannel)
        for(int note = 0; note < 128; ++note)
          if(keys[ch][note].order > result.order)
            result = {ch, note, keys[ch][note].order};
    return result;
  }
};
}
