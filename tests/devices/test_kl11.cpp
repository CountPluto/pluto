/*
 * KL11 Teletype Control tests.
 *
 * Register map from the KL11 manual:
 *   TKS 177560, TKB 177562, TPS 177564, TPB 177566
 * Interrupt vectors: reader 060, punch 064, both BR4.
 */
#include "devices/kl11.hpp"
#include "test_framework.hpp"
#include "types.hpp"

#include <cstdint>
#include <optional>

using namespace test;

namespace {

struct Backend
{
  static inline std::optional<std::uint8_t> next_input;
  static inline std::uint8_t last_output = 0;

  static std::optional<std::uint8_t> read()
  {
    const std::optional<std::uint8_t> byte = next_input;
    next_input.reset();
    return byte;
  }

  static void write(std::uint8_t byte) { last_output = byte; }
};

} // namespace

TEST(kl11_reset_status)
{
  Types::Bus bus;
  bus.reset();
  bus.device<Devices::KL11>().attach(Backend::read, Backend::write);

  t.expect_eq(bus.read_word(0177560), 0, "TKS reset");
  t.expect_eq(bus.read_word(0177564), 000200, "TPS READY");
}

TEST(kl11_output_writes_character)
{
  Types::Bus bus;
  bus.reset();
  bus.device<Devices::KL11>().attach(Backend::read, Backend::write);

  bus.write_byte(0177566, 'A');

  t.expect_eq(Backend::last_output, 'A', "output byte");
  t.expect_eq(bus.read_word(0177564) & 000200, 0, "not ready yet");

  for (int i = 0; i < 8; ++i) {
    bus.tick();
  }
  t.expect_eq(bus.read_word(0177564) & 000200, 000200, "TPS READY");
}

TEST(kl11_input_sets_done_and_read_clears_it)
{
  Types::Bus bus;
  bus.reset();
  bus.device<Devices::KL11>().attach(Backend::read, Backend::write);
  Backend::next_input = 'Z';

  bus.tick();

  t.expect_eq(bus.read_word(0177560) & 000200, 000200, "DONE");
  t.expect_eq(bus.read_word(0177562), 'Z', "TKB");
  t.expect_eq(bus.read_word(0177560) & 000200, 0, "DONE cleared");
}

TEST(kl11_reader_interrupt)
{
  Types::Bus bus;
  bus.reset();
  bus.device<Devices::KL11>().attach(Backend::read, Backend::write);
  bus.write_word(0177560, 000100); // ID
  Backend::next_input = 'Q';

  bus.tick();

  const auto interrupt = bus.pending_interrupt();
  t.expect_true(interrupt.has_value(), "reader interrupt");
  t.expect_eq(interrupt->interrupt.vector, 000060, "reader vector");
  t.expect_eq(interrupt->interrupt.priority, 4, "reader priority");

  (void)bus.read_word(0177562);

  t.expect_true(!bus.pending_interrupt().has_value(), "DONE clear removes interrupt");
}

TEST(kl11_punch_interrupt)
{
  Types::Bus bus;
  bus.reset();
  bus.device<Devices::KL11>().attach(Backend::read, Backend::write);
  bus.write_word(0177564, 000100); // ID

  const auto interrupt = bus.pending_interrupt();

  t.expect_true(interrupt.has_value(), "punch interrupt");
  t.expect_eq(interrupt->interrupt.vector, 000064, "punch vector");
  t.expect_eq(interrupt->interrupt.priority, 4, "punch priority");
}
