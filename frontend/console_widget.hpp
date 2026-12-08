#pragma once
#ifndef ICE_PDP_CONSOLE_WIDGET_H
#define ICE_PDP_CONSOLE_WIDGET_H

#include "terminal_screen.hpp"

#include <QWidget>

#include <cstdint>
#include <functional>
#include <string_view>

class QKeyEvent;
class QMouseEvent;
class QPaintEvent;

namespace Frontend {

class ConsoleWidget : public QWidget
{
public:
  explicit ConsoleWidget(QWidget* parent = nullptr);

  void set_input_handler(std::function<void(std::uint8_t)> handler);
  void feed(std::uint8_t byte);
  void feed(std::string_view text);
  void refresh();
  void clear();
  [[nodiscard]] const TerminalScreen& screen() const noexcept { return screen_; }
  [[nodiscard]] QString text() const;

protected:
  void paintEvent(QPaintEvent* event) override;
  void keyPressEvent(QKeyEvent* event) override;
  void mousePressEvent(QMouseEvent* event) override;

private:
  TerminalScreen screen_;
  std::function<void(std::uint8_t)> input_handler_;
  bool dirty_ = false;
};

} // namespace Frontend

#endif
