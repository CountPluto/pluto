/*
Copyright (C) 2026 Amritpal Singh

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU Affero General Public License as published
by the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License
along with this program.  If not, see <https://www.gnu.org/licenses/>.
*/
#pragma once
#ifndef ICE_PDP_KE11A_H
#define ICE_PDP_KE11A_H

#include "../interrupt.hpp"

#include <cstdint>
#include <optional>

namespace Devices {

// PDP-11/20 KE11-A Extended Arithmetic Element.
//
// Registers: DIV 177300, AC 177302, MQ 177304, MUL 177306,
//            SC 177310, NOR 177312, LSH 177314, ASH 177316.
class KE11A
{
public:
  static constexpr std::uint16_t base = 0177300;
  static constexpr std::uint16_t size = 020;

  void reset() noexcept
  {
    ac_ = 0;
    mq_ = 0;
    sc_ = 0;
    sr_ = 0;
  }

  void tick() noexcept {}

  [[nodiscard]] std::optional<Types::Interrupt> pending_interrupt() const
  {
    return std::nullopt;
  }

  [[nodiscard]] std::uint16_t read_word(const std::uint16_t offset) const
  {
    switch (offset & 016) {
      case 002:
        return static_cast<std::uint16_t>(ac_);
      case 004:
        return static_cast<std::uint16_t>(mq_);
      case 010:
        return static_cast<std::uint16_t>((status() << 8) | (sc_ & 077));
      case 012:
        return static_cast<std::uint16_t>(sc_ & 077);
      default:
        return 0;
    }
  }

  [[nodiscard]] std::uint8_t read_byte(const std::uint16_t offset) const
  {
    const std::uint16_t value = read_word(offset & ~1U);
    return static_cast<std::uint8_t>((offset & 1U) ? (value >> 8) : value);
  }

  void write_word(const std::uint16_t offset, const std::uint16_t value)
  {
    switch (offset & 017) {
      case 000: // divide
        divide(static_cast<std::int16_t>(value));
        break;
      case 002:
        ac_ = value;
        break;
      case 003:
        ac_ = (ac_ & 0377) | (static_cast<std::uint16_t>(value) << 8);
        break;
      case 004:
        mq_ = value;
        ac_ = (mq_ & 0100000) ? 0177777 : 0;
        break;
      case 005:
        mq_ = (mq_ & 0377) | (static_cast<std::uint16_t>(value) << 8);
        ac_ = (mq_ & 0100000) ? 0177777 : 0;
        break;
      case 006:
        multiply(static_cast<std::int16_t>(value));
        break;
      case 010:
        sr_ = static_cast<std::uint8_t>((value >> 8) & 0300);
        sc_ = value & 077;
        break;
      case 012:
        normalize();
        break;
      case 014:
        logical_shift(value & 077);
        break;
      case 016:
        arithmetic_shift(value & 077);
        break;
      default:
        break;
    }
    update_dynamic_status();
  }

  void write_byte(const std::uint16_t offset, const std::uint8_t value)
  {
    if ((offset & 1U) != 0) {
      write_word(offset & ~1U,
                 static_cast<std::uint16_t>(value) << 8);
    } else {
      // The EAE sign-extends byte writes to the accumulator/MQ.
      const std::uint16_t extended =
        (value & 0x80) ? static_cast<std::uint16_t>(value | 0177400)
                       : static_cast<std::uint16_t>(value);
      write_word(offset & ~1U, extended);
    }
  }

private:
  static constexpr std::uint32_t dmask = 0xffff;
  static constexpr std::uint32_t sr_c = 0001;
  static constexpr std::uint32_t sr_sxt = 0002;
  static constexpr std::uint32_t sr_z = 0004;
  static constexpr std::uint32_t sr_mqz = 0010;
  static constexpr std::uint32_t sr_acz = 0020;
  static constexpr std::uint32_t sr_acm1 = 0040;
  static constexpr std::uint32_t sr_n = 0100;
  static constexpr std::uint32_t sr_nxv = 0200;
  static constexpr std::uint32_t sr_dyn =
    sr_sxt | sr_z | sr_mqz | sr_acz | sr_acm1;

  [[nodiscard]] static bool sign16(const std::uint32_t value) noexcept
  {
    return (value & 0x8000) != 0;
  }

  [[nodiscard]] std::uint32_t status() const noexcept
  {
    std::uint32_t value = sr_ & ~sr_dyn;
    if (mq_ == 0) {
      value |= sr_mqz;
    }
    if (ac_ == 0) {
      value |= sr_acz;
      if (!sign16(mq_)) {
        value |= sr_sxt;
      }
      if (mq_ == 0) {
        value |= sr_z;
      }
    }
    if (ac_ == 0177777) {
      value |= sr_acm1;
      if (sign16(mq_)) {
        value |= sr_sxt;
      }
    }
    return value;
  }

  void update_dynamic_status() noexcept
  {
    sr_ = static_cast<std::uint8_t>((sr_ & ~sr_dyn) | (status() & sr_dyn));
  }

  void multiply(const std::int16_t value)
  {
    const std::int32_t a = static_cast<std::int16_t>(mq_);
    const std::int32_t b = value;
    const std::int32_t product = a * b;
    ac_ = static_cast<std::uint16_t>((product >> 16) & dmask);
    mq_ = static_cast<std::uint16_t>(product & dmask);
    sc_ = 0;
    sr_ = sign16(ac_) ? static_cast<std::uint8_t>(sr_n | sr_nxv) : 0;
  }

  void divide(const std::int16_t value)
  {
    if (value == 0) {
      sr_ = static_cast<std::uint8_t>(sr_nxv);
      return;
    }

    std::int32_t dividend = static_cast<std::int32_t>((ac_ << 16) | mq_);
    if (sign16(ac_)) {
      dividend |= static_cast<std::int32_t>(0xff000000U);
    }
    const std::int32_t divisor = value;
    const std::int32_t quotient = dividend / divisor;
    const std::int32_t remainder = dividend % divisor;

    if (quotient > 32767 || quotient < -32768) {
      // SIMH's documented divide-failure sequence.
      const int sign = sign16(ac_ ^ static_cast<std::uint16_t>(value)) ? 0 : 1;
      ac_ = static_cast<std::uint16_t>((ac_ << 1) | (mq_ >> 15));
      ac_ = static_cast<std::uint16_t>(
        (sign ? ac_ - value : ac_ + value) & dmask);
      mq_ = static_cast<std::uint16_t>(((mq_ << 1) | sign) & dmask);
      sr_ = sr_nxv;
      if (sign == 0) {
        sr_ |= sr_c;
      }
      sc_ = 15;
    } else {
      sc_ = 0;
      mq_ = static_cast<std::uint16_t>(quotient & dmask);
      ac_ = static_cast<std::uint16_t>(remainder & dmask);
      sr_ = (quotient > 32767 || quotient < -32768) ? sr_nxv : 0;
    }
    if (sign16(mq_)) {
      sr_ ^= (sr_n | sr_nxv);
    }
  }

  void normalize()
  {
    for (sc_ = 0; sc_ < 31; ++sc_) {
      if ((ac_ == 0140000 && mq_ == 0) ||
          (sign16(ac_) != sign16(ac_ << 1))) {
        break;
      }
      ac_ = static_cast<std::uint16_t>(((ac_ << 1) | (mq_ >> 15)) & dmask);
      mq_ = static_cast<std::uint16_t>((mq_ << 1) & dmask);
    }
    sr_ = sign16(ac_) ? static_cast<std::uint8_t>(sr_n | sr_nxv) : 0;
  }

  void logical_shift(const std::uint16_t count)
  {
    sc_ = 0;
    sr_ = 0;
    const std::uint16_t shift = count & 077;
    if (shift == 0) {
      return;
    }
    std::uint64_t value = (static_cast<std::uint64_t>(ac_) << 16) | mq_;
    if (shift < 32) {
      const std::uint64_t lost = value >> (64 - shift);
      value <<= shift;
      if (lost & 1) {
        sr_ |= sr_c;
      }
      if (lost != 0) {
        sr_ |= sr_nxv;
      }
    } else {
      const std::uint16_t right = static_cast<std::uint16_t>(64 - shift);
      if ((value >> right) & 1) {
        sr_ |= sr_c;
      }
      value = right == 0 ? 0 : value >> right;
    }
    ac_ = static_cast<std::uint16_t>((value >> 16) & dmask);
    mq_ = static_cast<std::uint16_t>(value & dmask);
    if (sign16(ac_)) {
      sr_ ^= (sr_n | sr_nxv);
    }
  }

  void arithmetic_shift(const std::uint16_t count)
  {
    sc_ = 0;
    sr_ = 0;
    const std::uint16_t shift = count & 077;
    if (shift == 0) {
      return;
    }
    const bool negative = sign16(ac_);
    std::uint64_t value = (static_cast<std::uint64_t>(ac_) << 16) | mq_;
    if (negative) {
      value |= ~0xffffffffULL;
    }
    if (shift < 32) {
      const std::uint64_t lost = value >> (64 - shift);
      value <<= shift;
      if (lost & 1) {
        sr_ |= sr_c;
      }
      if ((lost != 0 && !negative) || (lost != ~0ULL && negative)) {
        sr_ |= sr_nxv;
      }
    } else {
      const std::uint16_t right = static_cast<std::uint16_t>(64 - shift);
      if ((value >> right) & 1) {
        sr_ |= sr_c;
      }
      value = (shift == 32) ? (negative ? ~0ULL : 0)
                            : ((value >> right) |
                               (negative ? (~0ULL << (shift - 32)) : 0));
    }
    ac_ = static_cast<std::uint16_t>((value >> 16) & dmask);
    mq_ = static_cast<std::uint16_t>(value & dmask);
    if (sign16(ac_)) {
      sr_ ^= (sr_n | sr_nxv);
    }
  }

  std::uint16_t ac_ = 0;
  std::uint16_t mq_ = 0;
  std::uint16_t sc_ = 0;
  std::uint8_t sr_ = 0;
};

} // namespace Devices

#endif
