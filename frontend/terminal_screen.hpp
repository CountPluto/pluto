#pragma once
#ifndef ICE_PDP_TERMINAL_SCREEN_H
#define ICE_PDP_TERMINAL_SCREEN_H

#include <array>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>

namespace Frontend {

// Minimal character-cell terminal used by the GUI console. The guest owns line
// discipline and echo; this model only handles display control characters.
class TerminalScreen
{
public:
  static constexpr int columns = 80;
  static constexpr int rows = 24;
  static constexpr std::size_t scrollback_limit = 1000;

  TerminalScreen() { clear(); }

  void clear()
  {
    lines_.fill(std::string(columns, ' '));
    cursor_row_ = 0;
    cursor_col_ = 0;
    bell_count_ = 0;
  }

  void feed(const std::uint8_t byte)
  {
    switch (byte) {
      case 0x07:
        ++bell_count_;
        break;
      case 0x08:
        if (cursor_col_ > 0) {
          --cursor_col_;
        }
        break;
      case 0x09: {
        const int next = ((cursor_col_ / 8) + 1) * 8;
        cursor_col_ = next < columns ? next : columns - 1;
        break;
      }
      case 0x0a:
        line_feed();
        break;
      case 0x0d:
        cursor_col_ = 0;
        break;
      default:
        if (byte >= 0x20 && byte < 0x7f) {
          put(static_cast<char>(byte));
        }
        break;
    }
  }

  void feed(std::string_view text)
  {
    for (const char ch : text) {
      feed(static_cast<std::uint8_t>(ch));
    }
  }

  [[nodiscard]] int cursor_row() const noexcept { return cursor_row_; }
  [[nodiscard]] int cursor_column() const noexcept { return cursor_col_; }
  [[nodiscard]] std::uint64_t bell_count() const noexcept { return bell_count_; }
  [[nodiscard]] const std::array<std::string, rows>& lines() const noexcept
  {
    return lines_;
  }
  [[nodiscard]] const std::deque<std::string>& scrollback() const noexcept
  {
    return scrollback_;
  }

private:
  void put(const char ch)
  {
    if (cursor_col_ >= columns) {
      cursor_col_ = 0;
      line_feed();
    }
    lines_[cursor_row_][cursor_col_] = ch;
    ++cursor_col_;
  }

  void line_feed()
  {
    if (++cursor_row_ >= rows) {
      cursor_row_ = rows - 1;
      scrollback_.push_back(lines_.front());
      if (scrollback_.size() > scrollback_limit) {
        scrollback_.pop_front();
      }
      for (int i = 1; i < rows; ++i) {
        lines_[i - 1] = lines_[i];
      }
      lines_[rows - 1].assign(columns, ' ');
    }
  }

  std::array<std::string, rows> lines_{};
  std::deque<std::string> scrollback_;
  int cursor_row_ = 0;
  int cursor_col_ = 0;
  std::uint64_t bell_count_ = 0;
};

} // namespace Frontend

#endif
