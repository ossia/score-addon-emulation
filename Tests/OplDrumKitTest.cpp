// SPDX-License-Identifier: GPL-3.0-or-later
// Drum kits: the channel 1 / channel 10 routing of the executor, and the kit
// presets of score-user-library, each of which must play the whole General
// MIDI drum map (keys 35 to 81) at balanced levels and without clipping.
#include <Process/ExecutionTransaction.hpp>
#include <Emulation/Opl/Controls.hpp>
#include <Emulation/Opl/Executor/Node.hpp>
#include <Emulation/Opl/ProcessModel.hpp>
#include <Execution/DocumentPlugin.hpp>
#include <Process/Dataflow/Port.hpp>
#include <Process/Preset.hpp>
#include <Process/ProcessList.hpp>
#include <score/model/EntitySerialization.hpp>
#include <score/serialization/VisitorCommon.hpp>
#include <ossia/dataflow/execution_state.hpp>
#include <libremidi/ump_events.hpp>
#include <catch2/catch_test_macros.hpp>
#include <score_test/App.hpp>
#include <score_test/Project.hpp>
#include "PresetLibrary.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <memory>
#include <vector>

namespace
{
using namespace Emulation::Opl;
constexpr auto uuid = "2fe73b91-4100-4cbb-b8d8-10e82c9f317a";
Process::ControlInlet& control(ProcessModel& p, int index)
{ return *static_cast<Process::ControlInlet*>(p.inlets()[index + 1]); }
void drain(Execution::DocumentPlugin& plug)
{
  const auto& context = plug.context();
  Execution::ExecutionCommand command;
  ossia::set_thread_pinned(ossia::thread_type::Audio, 0);
  while(context.executionQueue.try_dequeue(command))
  {
    command();
    context.gcQueue.enqueue(Execution::gc(std::move(command)));
  }
  ossia::set_thread_pinned(ossia::thread_type::Ui, 0);
  Execution::GCCommand retired;
  while(context.gcQueue.try_dequeue(retired)) retired();
}

struct Strike
{
  int channel{};
  std::vector<int> keys;
  int velocity{127};
};
// Interleaved stereo of a fresh executor: the strike held 200 ms, then 400 ms
// of release, long enough for every kit's crash and open hi-hat peak.
std::vector<double> render(ossia::execution_state& state, const Bank& source,
    const Settings& settings, Address selected, DrumChannelMode mode, double volume,
    const Strike& strike, int switchTo = -1)
{
  Executor::Node node{state};
  auto engine = std::make_shared<Engine>(state.sampleRate, settings, source);
  auto bank = std::make_shared<const Bank>(source);
  node.setDrumChannels(int(mode));
  node.setVolume(volume);
  node.install(engine, bank, settings, selected);
  if(switchTo >= 0) node.setDrumChannels(switchTo);
  const int frames = int(state.bufferSize);
  ossia::token_request token;
  token.prev_date = ossia::time_value{0};
  token.date = ossia::time_value{int64_t(frames * ossia::flicks_per_second<double> / state.sampleRate)};
  token.start_sample = 0;
  token.length_sample = frames;
  const int64_t release = int64_t(.2 * state.sampleRate), total = int64_t(.6 * state.sampleRate);
  std::vector<double> out;
  out.reserve(std::size_t(total + frames) * 2);
  for(int64_t elapsed = 0; elapsed < total; elapsed += frames)
  {
    for(int key : strike.keys)
    {
      if(elapsed == 0)
        node.midi->data.messages.push_back(libremidi::from_midi1::note_on(strike.channel, key, strike.velocity));
      else if(elapsed < release && elapsed + frames >= release)
        node.midi->data.messages.push_back(libremidi::from_midi1::note_off(strike.channel, key, 0));
    }
    state.samples_since_start += frames;
    ossia::set_thread_pinned(ossia::thread_type::Audio, 0);
    node.run(token, ossia::exec_state_facade{&state});
    ossia::set_thread_pinned(ossia::thread_type::Ui, 0);
    node.midi->data.messages.clear();
    REQUIRE_FALSE(node.error());
    for(int i = 0; i < frames; ++i)
    {
      out.push_back(node.audio->data.channel(0)[i]);
      out.push_back(node.audio->data.channel(1)[i]);
    }
  }
  return out;
}
double peak(const std::vector<double>& samples)
{
  double p{};
  for(double s : samples) p = std::max(p, std::abs(s));
  return p;
}
}

TEST_CASE("OPL drum kits play from every MIDI channel when asked, and only then",
          "[emulation][opl][execution][drums]")
{
  score::test::run_in_app([](const score::GUIApplicationContext& ctx) {
    // Models live in a document that does not play: an executed one reports
    // its engine preparation as the process error.
    auto* edited = score::test::new_document(ctx); REQUIRE(edited);
    auto* doc = score::test::new_document(ctx); REQUIRE(doc);
    auto& plug = doc->context().plugin<Execution::DocumentPlugin>();
    plug.reload(true, score::test::base_interval(*doc));
    drain(plug);
    auto& state = *plug.context().execState;
    const Bank bank = factoryBank();
    const Settings settings;
    const Address kick{true, 0, 0, 36}, keys{false, 0, 0, 0};

    const auto drum10 = render(state, bank, settings, kick, DrumChannelMode::Channel10, 1., {9, {36}});
    const auto melodic1 = render(state, bank, settings, kick, DrumChannelMode::Channel10, 1., {0, {36}});
    REQUIRE(peak(drum10) > 1e-3);
    REQUIRE(peak(melodic1) > 1e-3);
    // General MIDI: channel 1 is the melodic part, whatever the editor selects.
    CHECK(drum10 != melodic1);
    for(int channel : {0, 3, 9, 15})
    {
      CAPTURE(channel);
      CHECK(render(state, bank, settings, kick, DrumChannelMode::EveryChannel, 1., {channel, {36}}) == drum10);
    }
    // Editing a melodic patch keeps every channel on a kit: the first one.
    CHECK(render(state, bank, settings, keys, DrumChannelMode::EveryChannel, 1., {0, {36}}) == drum10);
    // Leaving the mode gives the melodic parts back.
    CHECK(render(state, bank, settings, kick, DrumChannelMode::EveryChannel, 1., {0, {36}},
              int(DrumChannelMode::Channel10)) == melodic1);
    CHECK(render(state, bank, settings, kick, DrumChannelMode::Channel10, 1., {0, {36}},
              int(DrumChannelMode::EveryChannel)) == drum10);

    auto* base = score::test::add_process(*edited, QString::fromLatin1(uuid), {}); REQUIRE(base);
    auto& model = static_cast<ProcessModel&>(*base);
    CHECK(control(model, DrumChannels).id() == Id<Process::Port>{77});
    CHECK(control(model, DrumChannels).value() == ossia::value{0});
    control(model, DrumChannels).setValue(1);
    auto preset = model.savePreset();
    auto* other = score::test::add_process(*edited, QString::fromLatin1(uuid), {}); REQUIRE(other);
    auto& restored = static_cast<ProcessModel&>(*other);
    restored.loadPreset(preset);
    CHECK(restored.error().isEmpty());
    CHECK(control(restored, DrumChannels).value() == ossia::value{1});
    const auto json = toValue(score::marshall<JSONObject>(*base));
    JSONObject::Deserializer reader{json};
    ProcessModel document{reader, nullptr};
    CHECK(control(document, DrumChannels).value() == ossia::value{1});
    // Presets saved before the control existed keep the General MIDI routing.
    auto object = QJsonDocument::fromJson(preset.data).object();
    auto controls = object.value(QStringLiteral("Controls")).toArray();
    for(qsizetype i = controls.size(); i-- > 0;)
      if(controls[i].toArray()[0].toInt() == DrumChannels + 1) controls.removeAt(i);
    object[QStringLiteral("Controls")] = controls;
    preset.data = QJsonDocument{object}.toJson(QJsonDocument::Compact);
    restored.loadPreset(preset);
    CHECK(restored.error().isEmpty());
    CHECK(control(restored, DrumChannels).value() == ossia::value{0});
  });
}

TEST_CASE("Opale drum kit presets play the General MIDI drum map evenly on channels 1 and 10",
          "[emulation][opl][preset][drums]")
{
  const auto folder = Emulation::Test::presetFolder(QStringLiteral("Opale"));
  score::test::run_in_app([&](const score::GUIApplicationContext& ctx) {
    auto& factories = ctx.interfaces<Process::ProcessFactoryList>();
    // Models live in a document that does not play: an executed one reports
    // its engine preparation as the process error.
    auto* edited = score::test::new_document(ctx); REQUIRE(edited);
    auto* doc = score::test::new_document(ctx); REQUIRE(doc);
    auto& plug = doc->context().plugin<Execution::DocumentPlugin>();
    plug.reload(true, score::test::base_interval(*doc));
    drain(plug);
    auto& state = *plug.context().execState;
    auto* base = score::test::add_process(*edited, QString::fromLatin1(uuid), {}); REQUIRE(base);
    auto& model = static_cast<ProcessModel&>(*base);
    const auto kits = {"Fat Man GM kit", "DMXOPL standard kit", "DMXOPL power kit",
                       "DMXOPL 808 kit", "Fat Man orchestral kit"};
    std::vector<double> medians;
    for(const char* name : kits)
    {
      CAPTURE(name);
      auto preset = Emulation::Test::loadPreset(factories, folder, QString::fromLatin1(name));
      REQUIRE(preset);
      CHECK(preset->category == QStringLiteral("OPL/Drum kits"));
      model.loadPreset(*preset);
      REQUIRE(model.error().toStdString() == "");
      REQUIRE(model.selectedAddress().percussion);
      REQUIRE(model.bank());
      CHECK(control(model, DrumChannels).value() == ossia::value{1});
      const auto settings = model.settings();
      const auto selected = model.selectedAddress();
      const double volume = ossia::convert<double>(control(model, Volume).value());
      std::vector<double> peaks;
      for(int key = 35; key <= 81; ++key)
      {
        CAPTURE(key);
        const auto channel10 = render(state, *model.bank(), settings, selected,
            DrumChannelMode::EveryChannel, volume, {9, {key}});
        const auto channel1 = render(state, *model.bank(), settings, selected,
            DrumChannelMode::EveryChannel, volume, {0, {key}});
        CHECK(channel1 == channel10);
        const double p = peak(channel10);
        // Silent: below -50 dBFS. Clipping: the output reaches full scale.
        CHECK(p > 0.00316);
        CHECK(p < 1.);
        peaks.push_back(p);
      }
      auto sorted = peaks;
      std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());
      const double median = sorted[sorted.size() / 2];
      medians.push_back(median);
      for(int key = 35; key <= 81; ++key)
      {
        CAPTURE(key);
        const double db = 20. * std::log10(peaks[key - 35] / median);
        CAPTURE(db);
        // Within a kit, velocity alone levels every key. On the General MIDI
        // velocity curve, 40 log10(v / 127), velocity 32 is 24 dB down and
        // velocity 64 is 12 dB down: the median key at velocity 32 matches a
        // key 24 dB quieter at full velocity, and a key 12 dB louder than the
        // median matches it at velocity 64.
        CHECK(db > -24.);
        CHECK(db < 12.);
      }
      // A full-velocity backbeat with a crash does not clip either.
      CHECK(peak(render(state, *model.bank(), settings, selected, DrumChannelMode::EveryChannel,
                 volume, {0, {36, 38, 42, 49}})) < 1.);
    }
    // Across kits: switching presets keeps the same loudness within 3 dB.
    const auto [low, high] = std::minmax_element(medians.begin(), medians.end());
    CHECK(20. * std::log10(*high / *low) < 3.);
  });
}
