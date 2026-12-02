// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "Engine.hpp"
#include <Process/Dataflow/WidgetInlets.hpp>
#include <vector>
namespace Emulation::La
{
std::vector<Process::ControlInlet*> makeControls(QObject*);
// The ControlROM or PcmROM chooser, which retries an unchanged path.
Process::ControlInlet* makeRomControl(int control, QObject*);
std::vector<std::pair<QString, ossia::value>> programChoices(const Patch&, int part, const ProgramCatalog*);
}
