#pragma once
#ifndef ICE_PDP_CONSOLE_WIDGET_H
#define ICE_PDP_CONSOLE_WIDGET_H

#include "terminal_screen.hpp"

#include <QElapsedTimer>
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
  void start_animation();
  void skip_animation();
  void set_animation_enabled(bool enabled);
  void tick_animation();
  void set_crt_effects(bool enabled);
  [[nodiscard]] bool crt_effects() const noexcept { return crt_effects_; }
  [[nodiscard]] bool animation_active() const noexcept { return animation_active_; }
  [[nodiscard]] const TerminalScreen& screen() const noexcept { return screen_; }
  [[nodiscard]] QString text() const;

protected:
  void paintEvent(QPaintEvent* event) override;
  void keyPressEvent(QKeyEvent* event) override;
  void mousePressEvent(QMouseEvent* event) override;

private:
  void paint_animation(QPainter& painter, const QRectF& screen_rect);
  void paint_crt_effects(QPainter& painter, const QRectF& screen_rect);
  void draw_glow_text(QPainter& painter,
                      const QPointF& position,
                      const QString& text);

  TerminalScreen screen_;
  std::function<void(std::uint8_t)> input_handler_;
  bool dirty_ = false;
  QElapsedTimer animation_timer_;
  QElapsedTimer effects_timer_;
  bool animation_active_ = false;
  bool animation_enabled_ = true;
  bool crt_effects_ = true;
};

} // namespace Frontend

#endif
