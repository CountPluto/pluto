/*
 * KE11-A EAE tests.
 */
#include "devices/ke11a.hpp"
#include "test_framework.hpp"
#include "types.hpp"

#include <cstdint>

using namespace test;

TEST(ke11a_accumulator_and_mq)
{
  Types::Bus bus;
  bus.reset();

  bus.write_word(0177304, 000123);
  bus.write_word(0177302, 012345);

  t.expect_eq(bus.read_word(0177302), 012345, "AC");
  t.expect_eq(bus.read_word(0177304), 000123, "MQ");
}

TEST(ke11a_multiply)
{
  Types::Bus bus;
  bus.reset();
  bus.write_word(0177304, 2);
  bus.write_word(0177306, 3);

  t.expect_eq(bus.read_word(0177302), 0, "AC high");
  t.expect_eq(bus.read_word(0177304), 6, "MQ low");
}

TEST(ke11a_divide)
{
  Types::Bus bus;
  bus.reset();
  bus.write_word(0177302, 0);
  bus.write_word(0177304, 10);
  bus.write_word(0177300, 2);

  t.expect_eq(bus.read_word(0177302), 0, "AC remainder");
  t.expect_eq(bus.read_word(0177304), 5, "MQ quotient");
}
