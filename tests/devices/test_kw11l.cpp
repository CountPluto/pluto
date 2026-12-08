/*
 * KW11-L line clock tests.
 */
#include "devices/kw11l.hpp"
#include "test_framework.hpp"
#include "types.hpp"

#include <cstdint>

using namespace test;

TEST(kw11l_monitor_sets_and_clears)
{
  Types::Bus bus;
  bus.reset();
  auto& clock = bus.device<Devices::KW11L>();
  clock.set_period(2);

  clock.tick();
  t.expect_eq(bus.read_word(0177546) & 000200, 0, "not yet");

  clock.tick();
  t.expect_eq(bus.read_word(0177546) & 000200, 000200, "monitor");

  bus.write_word(0177546, 0);
  t.expect_eq(bus.read_word(0177546) & 000200, 0, "cleared");
}

TEST(kw11l_interrupt)
{
  Types::Bus bus;
  bus.reset();
  auto& clock = bus.device<Devices::KW11L>();
  clock.set_period(1);
  bus.write_word(0177546, 000100); // interrupt enable
  clock.tick();

  const auto interrupt = bus.pending_interrupt();
  t.expect_true(interrupt.has_value(), "interrupt");
  t.expect_eq(interrupt->vector, 0000100, "vector");
  t.expect_eq(interrupt->priority, 6, "priority");

  bus.acknowledge_interrupt();
  t.expect_true(!bus.pending_interrupt().has_value(), "acknowledged");

  bus.write_word(0177546, 0);
  t.expect_true(!bus.pending_interrupt().has_value(), "cleared");
}
