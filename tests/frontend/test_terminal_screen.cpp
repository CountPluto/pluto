#include "terminal_screen.hpp"
#include "test_framework.hpp"

using namespace test;
using Frontend::TerminalScreen;

TEST(terminal_screen_prints_and_crlf)
{
  TerminalScreen screen;
  screen.feed("hello");
  t.expect_true(screen.lines()[0].substr(0, 5) == "hello", "text");
  t.expect_eq(screen.cursor_column(), 5, "cursor");
  screen.feed("\r\nnext");
  t.expect_true(screen.lines()[1].substr(0, 4) == "next", "next line");
}

TEST(terminal_screen_wraps_at_80_columns)
{
  TerminalScreen screen;
  std::string line(80, 'x');
  screen.feed(line);
  screen.feed("y");
  t.expect_true(screen.lines()[0] == line, "first line full");
  t.expect_eq(screen.lines()[1][0], 'y', "wrapped");
}

TEST(terminal_screen_scrolls_with_scrollback)
{
  TerminalScreen screen;
  for (int i = 0; i < 25; ++i) {
    screen.feed("line");
    screen.feed(std::to_string(i));
    if (i < 24) {
      screen.feed("\r\n");
    }
  }
  t.expect_true(!screen.scrollback().empty(), "scrollback");
  t.expect_true(screen.lines()[TerminalScreen::rows - 1].starts_with("line24"),
                "last line");
}

TEST(terminal_screen_handles_backspace_tab_bell)
{
  TerminalScreen screen;
  screen.feed("ab\b");
  screen.feed("c");
  t.expect_true(screen.lines()[0].substr(0, 2) == "ac", "backspace");
  screen.feed("\tX");
  t.expect_eq(screen.lines()[0][8], 'X', "tab");
  screen.feed("\a");
  t.expect_eq(screen.bell_count(), 1, "bell");
}
