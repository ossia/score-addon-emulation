// SPDX-License-Identifier: GPL-3.0-or-later
#include "Controls.hpp"
#include <Emulation/Volume.hpp>
namespace Emulation::Sid
{
namespace
{
void describe(Process::ControlInlet& inlet, int c)
{
  switch(c)
  {
    case VoiceMode:
      inlet.setDescription("Mono plays all three oscillators with last-note priority. Poly allocates three voices. MIDI channel maps channels 1 to 3 to oscillators 1 to 3. The filter and chip volume remain shared.");
      break;
    case BackgroundNoise:
      inlet.setDescription(QStringLiteral("The chip's analog hiss, and released oscillators faintly bleeding through the envelope DAC. Changing it prepares a new chip."));
      break;
    default: break;
  }
  if(c < OscillatorBase || c >= OscillatorEnd) return;
  const int oscillator = (c - OscillatorBase) / OscillatorFieldCount;
  const auto field = OscillatorField((c - OscillatorBase) % OscillatorFieldCount);
  if(field == Attack || field == Decay || field == Release)
    inlet.setDescription(QStringLiteral("SID envelope rate code: 0 fastest, 15 slowest; not milliseconds."));
  else if(field == Sustain)
    inlet.setDescription(QStringLiteral("SID sustain level: 0 silent, 15 full level."));
  else if(field == Sync || field == Ring)
    inlet.setDescription(QStringLiteral("Osc %1 to Osc %2%3").arg((oscillator + 2) % 3 + 1)
        .arg(oscillator + 1).arg(field == Ring ? QStringLiteral(" (triangle ring modulation)") : QStringLiteral(" (hard sync)")));
}
}
std::vector<Process::ControlInlet*> makeControls(QObject* parent)
{
  std::vector<Process::ControlInlet*> v(ControlCount);
  const auto p = defaultPatch();
  const auto id = [](int c) { return Id<Process::Port>{c + 1}; };
  const auto integer = [&](int c, int lo, int hi, QString name) {
    v[c] = new Process::IntSlider{lo, hi, int(controlValue(p, c)), name, id(c), parent};
  };
  const auto toggle = [&](int c, QString name) {
    v[c] = new Process::Toggle{bool(controlValue(p, c)), name, id(c), parent};
  };
  v[ChipModel] = new Process::ComboBox{{{QStringLiteral("MOS 6581"), 0}, {QStringLiteral("CSG 8580"), 1}}, 0,
      QStringLiteral("Chip model"), id(ChipModel), parent};
  v[ClockType] = new Process::ComboBox{{{QStringLiteral("PAL"), 0}, {QStringLiteral("NTSC"), 1}}, 0,
      QStringLiteral("Clock"), id(ClockType), parent};
  v[VoiceMode] = new Process::ComboBox{{{QStringLiteral("Mono"), 0}, {QStringLiteral("Poly"), 1},
      {QStringLiteral("MIDI channel"), 2}}, 0, QStringLiteral("Voice allocation"), id(VoiceMode), parent};
  integer(FilterCurve, 0, 100, QStringLiteral("Filter calibration"));
  v[Volume] = new Process::FloatSlider{0.f, MaxVolume, 1.f, QStringLiteral("Volume"), id(Volume), parent};
  integer(Cutoff, 0, 2047, QStringLiteral("Filter cutoff register"));
  integer(Resonance, 0, 15, QStringLiteral("Filter resonance"));
  v[FilterMode] = new Process::ComboBox{{{QStringLiteral("Off"), 0}, {QStringLiteral("Low pass"), 1},
      {QStringLiteral("Band pass"), 2}, {QStringLiteral("LP + BP"), 3}, {QStringLiteral("High pass"), 4},
      {QStringLiteral("Notch"), 5}, {QStringLiteral("BP + HP"), 6}, {QStringLiteral("LP + BP + HP"), 7}}, 1,
      QStringLiteral("Filter mode"), id(FilterMode), parent};
  integer(ChipVolume, 0, 15, QStringLiteral("Chip volume"));
  toggle(Voice3Off, QStringLiteral("Voice 3 direct off"));
  v[CombinedStrength] = new Process::ComboBox{{{QStringLiteral("Average"), 0}, {QStringLiteral("Weak"), 1},
      {QStringLiteral("Strong"), 2}}, 0, QStringLiteral("Combined waveform strength"), id(CombinedStrength), parent};
  for(int o = 0; o < 3; ++o)
  {
    const auto c = [o](OscillatorField f) { return oscillatorControl(o, f); };
    const auto name = [o](const char* s) { return QStringLiteral("Osc %1 %2").arg(o + 1).arg(QString::fromLatin1(s)); };
    // Every hardware waveform combination is selectable, including noise combinations.
    v[c(Waveform)] = new Process::ComboBox{{{QStringLiteral("Off"), 0}, {QStringLiteral("Triangle"), 1},
        {QStringLiteral("Saw"), 2}, {QStringLiteral("Tri + saw"), 3}, {QStringLiteral("Pulse"), 4},
        {QStringLiteral("Tri + pulse"), 5}, {QStringLiteral("Saw + pulse"), 6}, {QStringLiteral("Tri + saw + pulse"), 7},
        {QStringLiteral("Noise"), 8}, {QStringLiteral("Noise + tri"), 9}, {QStringLiteral("Noise + saw"), 10},
        {QStringLiteral("Noise + tri + saw"), 11}, {QStringLiteral("Noise + pulse"), 12},
        {QStringLiteral("Noise + tri + pulse"), 13}, {QStringLiteral("Noise + saw + pulse"), 14},
        {QStringLiteral("All"), 15}}, 2, name("wave"), id(c(Waveform)), parent};
    integer(c(PulseWidth), 0, 4095, name("pulse width"));
    toggle(c(Sync), name("sync")); toggle(c(Ring), name("ring"));
    integer(c(Attack), 0, 15, name("attack rate")); integer(c(Decay), 0, 15, name("decay rate"));
    integer(c(Sustain), 0, 15, name("sustain level")); integer(c(Release), 0, 15, name("release rate"));
    integer(c(Semitones), -48, 48, name("semitones")); integer(c(Cents), -100, 100, name("cents"));
    toggle(c(FilterRoute), name("filter routing"));
  }
  toggle(BackgroundNoise, QStringLiteral("Background noise"));
  for(int c = 0; c < ControlCount; ++c) describe(*v[c], c);
  return v;
}
}
