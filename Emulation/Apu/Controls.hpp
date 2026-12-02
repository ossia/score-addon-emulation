#pragma once
#include "Parameters.hpp"
#include <Process/Dataflow/WidgetInlets.hpp>
#include <vector>
namespace Emulation::Apu {
std::vector<Process::ControlInlet*> makeControls(QObject*);
// The role's Layer membership toggle, with the stock default and name.
Process::ControlInlet* makeLayerControl(int role,QObject*);
QString controlLabel(Model,int);
void updateControlMetadata(Process::ControlInlet&,Model,int);
}
