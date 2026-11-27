#pragma once

#include <string>

namespace luamanager::log {

void Init(std::wstring const& localStateFolder);
void Write(std::wstring const& line);
std::wstring Read();

}  // namespace luamanager::log
