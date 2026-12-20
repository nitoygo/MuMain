#pragma once

#include <string>

namespace Data::InputData
{
// Reads Data/Input/KeyActions.json and hands it to Core::Input::SetKeyActionCatalog(). False, with the problems in
// `errorMessage`, when the file can't be read or is wrong.
bool LoadKeyActions(std::string& errorMessage);
} // namespace Data::InputData
