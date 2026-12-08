/*
 * Bus tests for the fixed, compile-time peripheral dispatch.
 */
#include "test_framework.hpp"
#include "types.hpp"

#include <cstdint>

using namespace test;

namespace {

struct TestDevice
{
  static constexpr std::uint16_t base = 0177500;
  static constexpr std::uint16_t size = 4;

  std::uint16_t word = 0;
  std::uint8_t byte = 0;

  [[nodiscard]] std::uint16_t read_word(std::uint16_t offset) const
  {
    return offset == 0 ? word : 0;
  }

  void write_word(std::uint16_t offset, std::uint16_t value)
  {
    if (offset == 0) {
      word = value;
    }
  }

  [[nodiscard]] std::uint8_t read_byte(std::uint16_t offset) const
  {
    return offset == 0 ? byte : 0;
  }

  void write_byte(std::uint16_t offset, std::uint8_t value)
  {
    if (offset == 0) {
      byte = value;
    }
  }

  void reset()
  {
    word = 0;
    byte = 0;
  }

  void tick() {}

  [[nodiscard]] std::optional<Types::Interrupt> pending_interrupt() const
  {
    return std::nullopt;
  }
};

} // namespace

TEST(bus_dispatches_word_access_to_device)
{
  Types::BasicBus<TestDevice> bus;
  bus.reset();

  bus.write_word(TestDevice::base, 012345);

  t.expect_eq(bus.read_word(TestDevice::base), 012345, "device word");
  t.expect_true(!bus.bus_error(), "no bus error");
}

TEST(bus_dispatches_byte_access_to_device)
{
  Types::BasicBus<TestDevice> bus;
  bus.reset();

  bus.write_byte(TestDevice::base, 0252);

  t.expect_eq(bus.read_byte(TestDevice::base), 0252, "device byte");
  t.expect_true(!bus.bus_error(), "no bus error");
}

TEST(bus_reset_resets_devices)
{
  Types::BasicBus<TestDevice> bus;
  bus.write_word(TestDevice::base, 077777);
  bus.write_byte(TestDevice::base, 0377);

  bus.reset();

  t.expect_eq(bus.read_word(TestDevice::base), 0, "word reset");
  t.expect_eq(bus.read_byte(TestDevice::base), 0, "byte reset");
  t.expect_true(!bus.bus_error(), "no bus error");
}

TEST(bus_unmapped_io_sets_error)
{
  Types::BasicBus<TestDevice> bus;
  bus.reset();
  bus.clear_bus_error();

  const std::uint16_t value = bus.read_word(0177600);

  t.expect_eq(value, 0, "unmapped read");
  t.expect_true(bus.bus_error(), "bus error");
}

TEST(bus_odd_word_access_sets_error)
{
  Types::BasicBus<TestDevice> bus;
  bus.reset();
  bus.clear_bus_error();

  const std::uint16_t value = bus.read_word(0157777);

  t.expect_eq(value, 0, "odd read");
  t.expect_true(bus.bus_error(), "bus error");
}

TEST(bus_last_ram_word_is_readable)
{
  Types::BasicBus<TestDevice> bus;
  bus.reset();

  bus.write_word(0157776, 012345);

  t.expect_eq(bus.read_word(0157776), 012345, "last RAM word");
  t.expect_true(!bus.bus_error(), "no bus error");
}

TEST(bus_interrupt_keeps_highest_priority)
{
  Types::BasicBus<TestDevice> bus;
  bus.reset();

  bus.request_interrupt(Types::Interrupt{000100, 4});
  bus.request_interrupt(Types::Interrupt{000200, 6});
  bus.request_interrupt(Types::Interrupt{000300, 3});

  const auto interrupt = bus.pending_interrupt();
  t.expect_true(interrupt.has_value(), "interrupt pending");
  t.expect_eq(interrupt->interrupt.vector, 000200, "vector");
  t.expect_eq(interrupt->interrupt.priority, 6, "priority");
}

TEST(bus_reset_devices_preserves_ram_and_clears_interrupts)
{
  Types::BasicBus<TestDevice> bus;
  bus.reset();
  bus.write_word(01000, 012345);
  bus.request_interrupt(Types::Interrupt{000100, 5});

  bus.reset_devices();

  t.expect_eq(bus.read_word(01000), 012345, "RAM preserved");
  t.expect_true(!bus.pending_interrupt().has_value(), "interrupt cleared");
}
