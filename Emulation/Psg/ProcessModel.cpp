#include "ProcessModel.hpp"
#include "Controls.hpp"
#include <Process/Dataflow/Port.hpp>
#include <Process/PresetHelpers.hpp>
#include <QScopedValueRollback>
#include <cmath>
#include <algorithm>
#include <stdexcept>
#include <wobjectimpl.h>
W_OBJECT_IMPL(Emulation::Psg::ProcessModel)
namespace Emulation::Psg {
ProcessModel::ProcessModel(const TimeVal& duration, const QString&, const Id<Process::ProcessModel>& id, QObject* parent)
  : Process::ProcessModel{duration, id, Metadata<ObjectKey_k, ProcessModel>::get(), parent}
{
  metadata().setInstanceName(*this);
  m_inlets.push_back(new Process::MidiInlet{"MIDI In", Id<Process::Port>{0}, this});
  for(auto* c : makeControls(this)) m_inlets.push_back(c);
  auto* out = new Process::AudioOutlet{"Stereo Out", Id<Process::Port>{0}, this};
  out->setPropagate(true); m_outlets.push_back(out);
  wireControls();
}
ProcessModel::~ProcessModel() = default;
QString ProcessModel::effect() const noexcept { return {}; }
Settings ProcessModel::settings() const
{
  Settings s;
  for(int c = 0; c < ControlCount; ++c) {
    const double value = ossia::convert<double>(static_cast<Process::ControlInlet*>(inlets()[c + 1])->value());
    if(!validControlValue(c, value)) {
      s.clock = 0; return s;
    }
    setControl(s, c, value);
  }
  return s;
}
void ProcessModel::loadPreset(const Process::Preset& preset)
{
  const auto doc = readJson(preset.data);
  if(!doc.IsArray())
  { setControlError(QStringLiteral("Invalid PSG preset.")); return; }
  // A preset stores every control exactly once.
  std::array<ossia::value, ControlCount> values;
  std::array<bool, ControlCount> seen{};
  for(const auto& entry : doc.GetArray())
  {
    if(!entry.IsArray() || entry.Size() != 2 || !entry[0].IsInt()
        || entry[0].GetInt() < 1 || entry[0].GetInt() > ControlCount || seen[entry[0].GetInt() - 1])
    { setControlError(QStringLiteral("Invalid PSG preset control entry.")); return; }
    seen[entry[0].GetInt() - 1] = true;
    values[entry[0].GetInt() - 1] = JsonValue{entry[1]}.to<ossia::value>();
  }
  if(std::find(seen.begin(), seen.end(), false) != seen.end())
  { setControlError(QStringLiteral("PSG preset does not store every control.")); return; }
  Settings next;
  for(int c = 0; c < ControlCount; ++c)
  {
    const double value = ossia::convert<double>(values[c]);
    if(!validControlValue(c, value))
    { setControlError(QStringLiteral("Invalid PSG preset control value.")); return; }
    setControl(next, c, value);
  }
  if(const char* error = validate(next))
  { setControlError(QString::fromUtf8(error)); return; }
  values[SoftwareEnvelope] = int(next.softwareEnvelope);
  {
    // Native preset recall and undo publish one complete, validated setting.
    QScopedValueRollback guard{m_loadingPreset, true};
    for(int c = 0; c < ControlCount; ++c)
      static_cast<Process::ControlInlet*>(inlets()[c + 1])->setValue(values[c]);
    m_acceptedValues = values;
  }
  setControlError({});
  settingsChanged();
}
void ProcessModel::validatePorts() const
{
  if(m_inlets.size() != ControlCount + 1 || m_outlets.size() != 1
      || !qobject_cast<Process::MidiInlet*>(m_inlets[0])
      || !qobject_cast<Process::AudioOutlet*>(m_outlets[0]))
    throw std::runtime_error("Invalid PSG port layout.");
  for(int c = 0; c < ControlCount; ++c)
    if(!qobject_cast<Process::ControlInlet*>(m_inlets[c + 1]) || m_inlets[c + 1]->id() != Id<Process::Port>{c + 1})
      throw std::runtime_error("Invalid PSG control ID.");
  if(!qobject_cast<Process::ComboBox*>(m_inlets[SoftwareEnvelope + 1]))
    throw std::runtime_error("Invalid PSG envelope source control.");
}
void ProcessModel::wireControls()
{
  validatePorts();
  if(auto e = validate(settings())) throw std::runtime_error(e);
  for(int c = 0; c < ControlCount; ++c) {
    auto* inlet = static_cast<Process::ControlInlet*>(m_inlets[c + 1]);
    m_acceptedValues[c] = inlet->value();
    connect(inlet, &Process::ControlInlet::valueChanged,
        this, [this, c, inlet](const ossia::value& value) {
      if(m_loadingPreset) return;
      const auto* e = validate(settings());
      if(e) {
        QScopedValueRollback guard{m_loadingPreset, true};
        inlet->setValue(m_acceptedValues[c]);
        setControlError(QString::fromUtf8(e));
        return;
      }
      if(c == SoftwareEnvelope) {
        const int source = ossia::convert<int>(value);
        QScopedValueRollback guard{m_loadingPreset, true};
        inlet->setValue(source);
      }
      m_acceptedValues[c] = inlet->value();
      setControlError({});
      settingsChanged();
    });
  }
}
void ProcessModel::setEngineError(QString error)
{
  m_engineError = std::move(error);
  refreshError();
}
void ProcessModel::setControlError(QString error)
{
  m_controlError = std::move(error);
  refreshError();
}
void ProcessModel::refreshError()
{
  auto error = m_engineError.isEmpty() ? m_controlError : m_engineError;
  if(error == m_error) return;
  m_error = std::move(error); errorChanged();
}
}
