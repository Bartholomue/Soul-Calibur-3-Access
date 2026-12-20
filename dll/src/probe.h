// The probe (SC3_ACCESS_PROBE=<file>): every frame's text and label items as a diff, for working out new screens.
#pragma once

#include "host.h"

#include <string>

namespace sc3a::probe
{
    void attach(const std::string &path);
    void event(const Sc3aEvent &e);
    void detach();
}
