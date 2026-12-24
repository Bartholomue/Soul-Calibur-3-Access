// What a newer version of Soulcalibur III Access changes, for the question whether to update: from its changelog, in plain lines.
#pragma once

#include <string>

namespace boot
{
    // The "In short" lines of every version after have, up to latest, the newest first; under "Version x.y.z:" when there are several.
    // A version without them has all its entries. Empty when the changelog has none of these versions.
    std::string changesBetween(const std::string &changelog, const std::string &have, const std::string &latest);
}
