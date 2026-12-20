// Our strings are UTF-8; Windows' own functions want UTF-16. (Its "A" functions and fopen take the system's code page,
// which loses the accents in a folder's name.)
#pragma once

#include <string>

namespace sc3a
{
    std::wstring wide(const std::string &utf8);
    std::string utf8(const std::wstring &wide);
}
