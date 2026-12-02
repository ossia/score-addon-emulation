#pragma once
#include "Parameters.hpp"
#include <Process/Dataflow/WidgetInlets.hpp>
#include <vector>
namespace Emulation::Psg {
std::vector<Process::ControlInlet*> makeControls(QObject*);
}
