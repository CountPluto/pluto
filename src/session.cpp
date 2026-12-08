#include "session.hpp"

#include "devices/rf11.hpp"
#include "devices/switch_register.hpp"

#include <fstream>
#include <iterator>

namespace Machine {

bool
read_rf_image(const std::string& path,
              std::vector<std::uint8_t>& image,
              std::string& error)
{
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    error = "cannot open RF image: " + path;
    return false;
  }
  image.assign(std::istreambuf_iterator<char>(file),
               std::istreambuf_iterator<char>());
  return true;
}

bool
apply_rf_boot(pdp11& cpu,
              const std::vector<std::uint8_t>& image,
              std::string& error)
{
  if (image.size() < rf_boot_offset + 2048U) {
    error = "RF image too small for boot block";
    return false;
  }

  for (std::uint32_t i = 0; i < 1024U; ++i) {
    const std::uint32_t offset = rf_boot_offset + i * 2U;
    const std::uint16_t word = static_cast<std::uint16_t>(
      image[offset] | (image[offset + 1U] << 8));
    cpu.unibus.write_word(static_cast<std::uint16_t>(rf_boot_load + i * 2U),
                          word);
  }

  cpu.unibus.device<Devices::SwitchRegister>().set_value(0173700);
  cpu.registers[0] = Devices::RF11::base;
  cpu.registers[Types::program_counter] = rf_boot_load;
  return true;
}

} // namespace Machine
