// SPDX-License-Identifier: GPL-3.0-or-later
#include "ProcessModel.hpp"
#include <Process/Dataflow/Port.hpp>
#include <Process/Dataflow/PortFactory.hpp>
#include <score/application/ApplicationComponents.hpp>
#include <score/serialization/DataStreamVisitor.hpp>
#include <score/serialization/JSONValueVisitor.hpp>
#include <score/serialization/JSONVisitor.hpp>
#include <stdexcept>
// Only typed semantic control ports persist: never model state, voices or learned assets.
template<> void DataStreamReader::read(const Emulation::Wurli::ProcessModel& p)
{
  m_stream << QStringLiteral("openwurli") << QStringLiteral("200A");
  readPorts(*this, p.m_inlets, p.m_outlets); insertDelimiter();
}
template<> void DataStreamWriter::write(Emulation::Wurli::ProcessModel& p)
{
  QString backend, model;
  m_stream >> backend >> model;
  if(backend != QStringLiteral("openwurli") || model != QStringLiteral("200A"))
    throw std::runtime_error("Unsupported Wurlitzer backend or model.");
  writePorts(*this, components.interfaces<Process::PortFactoryList>(), p.m_inlets, p.m_outlets, &p);
  p.restoreControls(); checkDelimiter();
}
template<> void JSONReader::read(const Emulation::Wurli::ProcessModel& p)
{
  obj["Backend"] = QStringLiteral("openwurli"); obj["Model"] = QStringLiteral("200A");
  readPorts(*this, p.m_inlets, p.m_outlets);
}
template<> void JSONWriter::write(Emulation::Wurli::ProcessModel& p)
{
  const auto backend = obj.tryGet("Backend"), model = obj.tryGet("Model");
  if(!backend || backend->toString() != QStringLiteral("openwurli")
      || !model || model->toString() != QStringLiteral("200A"))
    throw std::runtime_error("Unsupported Wurlitzer backend or model.");
  writePorts(*this, components.interfaces<Process::PortFactoryList>(), p.m_inlets, p.m_outlets, &p);
  p.restoreControls();
}
