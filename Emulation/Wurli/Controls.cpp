// SPDX-License-Identifier: GPL-3.0-or-later
#include "Controls.hpp"
#include <Emulation/Volume.hpp>
namespace Emulation::Wurli
{
std::vector<Process::ControlInlet*> makeControls(QObject* parent)
{
  const Settings defaults;
  std::vector<Process::ControlInlet*> controls(ControlCount);
  const auto id = [](int c) { return Id<Process::Port>{c + 1}; };
  const char* names[] = {"Volume", "Amplifier drive", "Tremolo depth", "Speaker character"};
  for(int c = Volume; c <= Speaker; ++c)
    controls[c] = new Process::FloatSlider{0.f, c == Volume ? MaxVolume : 1.f, float(controlValue(defaults, c)), QString::fromUtf8(names[c]), id(c), parent};
  controls[Correction] = new Process::Toggle{false, "Model correction", id(Correction), parent};
  controls[VelocityCurve] = new Process::ComboBox{
      {{"Linear", 0}, {"Soft", 1}, {"Hard", 2}, {"Fixed", 3}},
      defaults.velocityCurve, "Velocity curve", id(VelocityCurve), parent};
  controls[VoiceAllocation] = new Process::ComboBox{
      {{"Mono", 0}, {"Poly", 1}, {"MIDI channel", 2}},
      int(defaults.voiceAllocation), "Voice allocation", id(VoiceAllocation), parent};
  controls[Amplifier]->setDescription(QStringLiteral(
      "Physical amplifier volume pot: changes drive and tone, independently of output Volume."));
  return controls;
}
}
