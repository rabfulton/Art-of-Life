#pragma once
#include <array>
#include <cstdint>

namespace al {
constexpr unsigned FontWidth=128, FontHeight=64;
const std::array<std::uint8_t,FontWidth*FontHeight>& fontAtlas();
}
