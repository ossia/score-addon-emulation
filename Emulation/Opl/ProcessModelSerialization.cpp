#include "ProcessModel.hpp"
#include <Process/Dataflow/Port.hpp>
#include <Process/Dataflow/PortFactory.hpp>
#include <score/application/ApplicationComponents.hpp>
#include <score/serialization/DataStreamVisitor.hpp>
#include <score/serialization/JSONValueVisitor.hpp>
#include <score/serialization/JSONVisitor.hpp>
#include <stdexcept>

// The edited inline WOPL is authoritative. The external path is provenance only:
// restoring a document never reloads it and never substitutes factory presets.
template <>
void DataStreamReader::read(const Emulation::Opl::ProcessModel& proc)
{
  m_stream << QStringLiteral("ymfm");
  m_stream << proc.storedPath() << proc.bankData();
  readPorts(*this, proc.m_inlets, proc.m_outlets);
  insertDelimiter();
}
template <>
void DataStreamWriter::write(Emulation::Opl::ProcessModel& proc)
{
  QString backend;
  m_stream >> backend;
  if(backend != QStringLiteral("ymfm"))
    throw std::runtime_error("Unsupported OPL emulator backend");
  QByteArray bank;
  m_stream >> proc.m_filePath >> bank;
  writePorts(*this, components.interfaces<Process::PortFactoryList>(),
      proc.m_inlets, proc.m_outlets, &proc);
  proc.restoreBank(bank);
  checkDelimiter();
}
template <>
void JSONReader::read(const Emulation::Opl::ProcessModel& proc)
{
  obj["Backend"] = QStringLiteral("ymfm");
  obj["File"] = proc.storedPath();
  obj["WOPL"] = QString::fromLatin1(proc.bankData().toBase64());
  readPorts(*this, proc.m_inlets, proc.m_outlets);
}
template <>
void JSONWriter::write(Emulation::Opl::ProcessModel& proc)
{
  const auto backend = obj.tryGet("Backend");
  const auto file = obj.tryGet("File");
  const auto encoded = obj.tryGet("WOPL");
  if(!backend || backend->toString() != QStringLiteral("ymfm") || !file || !encoded)
    throw std::runtime_error("Unsupported OPL emulator backend or missing bank");
  proc.m_filePath = file->toString();
  const auto bank = QByteArray::fromBase64(encoded->toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
  writePorts(*this, components.interfaces<Process::PortFactoryList>(),
      proc.m_inlets, proc.m_outlets, &proc);
  proc.restoreBank(bank);
}
