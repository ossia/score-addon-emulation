#pragma once
#include "Parameters.hpp"
#include <Process/Dataflow/WidgetInlets.hpp>
#include <vector>
namespace Emulation::Wavetable {
std::vector<Process::ControlInlet*> makeControls(QObject*);
}
