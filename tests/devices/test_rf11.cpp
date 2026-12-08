/*
 * RF11/RS11 DECdisk tests.
 *
 * Registers: DCS 177460, WC 177462, CMA 177464, DAR 177466,
 *            DAE 177470, DBR 177472, MA 177474, ADS 177476.
 * Vector 204, BR5.
 */
#include "devices/rf11.hpp"
#include "test_framework.hpp"
#include "types.hpp"

#include <cstdint>
#include <vector>

using namespace test;

namespace {

constexpr std::uint16_t RF_DCS = 0177460;
constexpr std::uint16_t RF_WC = 0177462;
constexpr std::uint16_t RF_CMA = 0177464;
constexpr std::uint16_t RF_DAR = 0177466;
constexpr std::uint16_t RF_DAE = 0177470;

void
set_image_word(std::vector<std::uint8_t>& image,
               std::uint32_t word,
               std::uint16_t value)
{
  image[word * 2U] = static_cast<std::uint8_t>(value & 0xff);
  image[word * 2U + 1U] = static_cast<std::uint8_t>(value >> 8);
}

std::uint16_t
get_image_word(const std::vector<std::uint8_t>& image, std::uint32_t word)
{
  return static_cast<std::uint16_t>(image[word * 2U] |
                                    (image[word * 2U + 1U] << 8));
}

} // namespace

TEST(rf11_reset_status_and_registers)
{
  Types::Bus bus;
  bus.reset();
  auto& rf = bus.device<Devices::RF11>();
  rf.set_image(std::vector<std::uint8_t>(524288, 0));

  bus.write_word(RF_WC, 012345);
  bus.write_word(RF_CMA, 01000);
  bus.write_word(RF_DAR, 000777);

  t.expect_eq(bus.read_word(RF_WC), 012345, "WC");
  t.expect_eq(bus.read_word(RF_CMA), 01000, "CMA");
  t.expect_eq(bus.read_word(RF_DAR), 000777, "DAR");
  t.expect_eq(bus.read_word(RF_DCS) & 000200, 000200, "RDY");
}

TEST(rf11_read_transfers_disk_to_memory)
{
  Types::Bus bus;
  bus.reset();
  auto& rf = bus.device<Devices::RF11>();
  std::vector<std::uint8_t> image(524288, 0);
  set_image_word(image, 0, 012345);
  set_image_word(image, 1, 054321);
  rf.set_image(std::move(image));

  bus.write_word(RF_CMA, 01000);
  bus.write_word(RF_WC, 0177776); // -2
  bus.write_word(RF_DCS, 000005); // READ + GO

  t.expect_eq(bus.read_word(01000), 012345, "first word");
  t.expect_eq(bus.read_word(01002), 054321, "second word");
  t.expect_eq(bus.read_word(RF_WC), 0, "WC done");
  t.expect_eq(bus.read_word(RF_DCS) & 000200, 000200, "RDY");
}

TEST(rf11_write_transfers_memory_to_disk)
{
  Types::Bus bus;
  bus.reset();
  auto& rf = bus.device<Devices::RF11>();
  std::vector<std::uint8_t> image(524288, 0);
  rf.set_image(image);

  bus.write_word(01000, 012345);
  bus.write_word(01002, 054321);
  bus.write_word(RF_CMA, 01000);
  bus.write_word(RF_WC, 0177776); // -2
  bus.write_word(RF_DCS, 000003); // WRITE + GO

  const auto& bytes = bus.device<Devices::RF11>().image();
  t.expect_eq(get_image_word(bytes, 0), 012345, "first word");
  t.expect_eq(get_image_word(bytes, 1), 054321, "second word");
}

TEST(rf11_interrupt_and_dcs_read_acknowledges)
{
  Types::Bus bus;
  bus.reset();
  auto& rf = bus.device<Devices::RF11>();
  rf.set_image(std::vector<std::uint8_t>(524288, 0));

  bus.write_word(RF_CMA, 01000);
  bus.write_word(RF_WC, 0177777); // -1
  bus.write_word(RF_DCS, 000105); // IE + READ + GO

  const auto interrupt = bus.pending_interrupt();
  t.expect_true(interrupt.has_value(), "interrupt");
  t.expect_eq(interrupt->interrupt.vector, 0000204, "vector");
  t.expect_eq(interrupt->interrupt.priority, 5, "priority");

  bus.acknowledge_interrupt(interrupt->source);
  t.expect_true(!bus.pending_interrupt().has_value(), "acknowledged");
}

TEST(rf11_boot_block_address)
{
  Types::Bus bus;
  bus.reset();
  auto& rf = bus.device<Devices::RF11>();
  std::vector<std::uint8_t> image(524288, 0);
  constexpr std::uint32_t boot_word = 120U * 2048U;
  set_image_word(image, boot_word, 077777);
  rf.set_image(std::move(image));

  bus.write_word(RF_DAE, 3);
  bus.write_word(RF_DAR, 0140000);
  bus.write_word(RF_CMA, 054000);
  bus.write_word(RF_WC, 0176000); // -1024
  bus.write_word(RF_DCS, 000005); // READ + GO

  t.expect_eq(bus.read_word(054000), 077777, "boot word");
  t.expect_eq(bus.read_word(RF_WC), 0, "boot WC");
}

TEST(rf11_acknowledge_clears_only_rf11_source)
{
  Types::Bus bus;
  bus.reset();
  auto& rf = bus.device<Devices::RF11>();
  rf.set_image(std::vector<std::uint8_t>(524288, 0));

  bus.request_interrupt(Types::Interrupt{0000200, 4});
  bus.write_word(RF_CMA, 01000);
  bus.write_word(RF_WC, 0177777);
  bus.write_word(RF_DCS, 000105); // IE + READ + GO

  const auto rf_request = bus.pending_interrupt();
  t.expect_true(rf_request.has_value(), "rf request");
  t.expect_eq(rf_request->interrupt.priority, 5, "rf priority");
  t.expect_eq(rf_request->source, 3, "rf source");

  bus.acknowledge_interrupt(rf_request->source);

  const auto manual = bus.pending_interrupt();
  t.expect_true(manual.has_value(), "manual survives");
  t.expect_eq(manual->source, 0, "manual source");
}
