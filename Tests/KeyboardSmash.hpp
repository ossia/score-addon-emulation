// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <random>

namespace Emulation::Test
{
// What a keyboard smash sends on one channel: bursts holding more keys than any
// instrument has voices, keys struck again from half-way (a second note-on and
// no note-off), both note-off forms, note-offs lost on a busy port and pedal
// changes, with renders of random lengths in between. It ends with every key up
// and the pedal released; the keys whose note-off was lost are still held.
template <typename Send, typename Wait>
void keyboardSmash(unsigned seed, int count, uint8_t channel, Send&& send, Wait&& wait)
{
  using Message = std::array<uint8_t, 3>;
  std::mt19937 rng{seed};
  std::array<bool, 128> down{};
  bool pedal{};
  for(int i = 0; i < count; ++i)
  {
    const bool burst = (i / 250) % 2 == 0;
    const auto note = uint8_t(21 + rng() % 88);
    const auto r = rng() % 100;
    if(r < 2)
    {
      pedal = !pedal;
      send(Message{uint8_t(0xb0 | channel), 64, uint8_t(pedal ? 127 : 0)});
    }
    else if(!down[note])
    {
      if(burst || r < 30)
      {
        send(Message{uint8_t(0x90 | channel), note, uint8_t(1 + rng() % 127)});
        down[note] = true;
      }
    }
    else if(r < 12)
      send(Message{uint8_t(0x90 | channel), note, uint8_t(1 + rng() % 127)});
    else if(!burst || r < 25)
    {
      if(r >= 15) send(Message{uint8_t((r & 1 ? 0x80 : 0x90) | channel), note, 0});
      down[note] = false;
    }
    if(rng() % 16 == 0) wait(std::size_t(rng() % 512));
  }
  for(int n = 0; n < 128; ++n)
    if(down[n]) send(Message{uint8_t(0x80 | channel), uint8_t(n), 0});
  if(pedal) send(Message{uint8_t(0xb0 | channel), 64, 0});
}
}
