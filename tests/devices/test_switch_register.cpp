/*
 * PDP-11/20 console switch register tests.
 */
#include "devices/switch_register.hpp"
#include "test_framework.hpp"
#include "types.hpp"

#include <cstdint>

using namespace test;

TEST(switch_register_reads_value)
{
  Types::Bus bus;
  bus.reset();
  bus.device<Devices::SwitchRegister>().set_value(0173700);

  t.expect_eq(bus.read_word(0177570), 0173700, "switch value");
}
