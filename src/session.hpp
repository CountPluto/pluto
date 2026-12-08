#pragma once
#ifndef ICE_PDP_SESSION_H
#define ICE_PDP_SESSION_H

#include "ka11.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace Machine {

inline constexpr std::uint32_t rf_boot_offset = 01700000U;
inline constexpr std::uint16_t rf_boot_load = 054000;

bool read_rf_image(const std::string& path,
                   std::vector<std::uint8_t>& image,
                   std::string& error);
bool apply_rf_boot(pdp11& cpu,
                   const std::vector<std::uint8_t>& image,
                   std::string& error);

} // namespace Machine

#endif
