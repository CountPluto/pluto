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
class QResizeEvent;
class QScrollBar;
class QWheelEvent;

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
  void set_paused(bool paused);
  [[nodiscard]] bool crt_effects() const noexcept { return crt_effects_; }
  [[nodiscard]] bool animation_active() const noexcept { return animation_active_; }
  void scroll_to_live();
  [[nodiscard]] const TerminalScreen& screen() const noexcept { return screen_; }
  [[nodiscard]] QString text() const;

protected:
  void paintEvent(QPaintEvent* event) override;
  void keyPressEvent(QKeyEvent* event) override;
  void mousePressEvent(QMouseEvent* event) override;
  void wheelEvent(QWheelEvent* event) override;
  void resizeEvent(QResizeEvent* event) override;

private:
  void paint_animation(QPainter& painter, const QRectF& screen_rect);
  void paint_crt_effects(QPainter& painter, const QRectF& screen_rect);
  void paint_pause_badge(QPainter& painter, const QRectF& screen_rect);
  void draw_glow_text(QPainter& painter,
                      const QPointF& position,
                      const QString& text);
  void update_scrollbar();
  void scroll_by(int lines);
  [[nodiscard]] int maximum_scroll_offset() const noexcept;
  [[nodiscard]] QRectF screenRect() const;

  TerminalScreen screen_;
  std::function<void(std::uint8_t)> input_handler_;
  bool dirty_ = false;
  QElapsedTimer animation_timer_;
  QElapsedTimer effects_timer_;
  bool animation_active_ = false;
  bool animation_enabled_ = true;
  bool crt_effects_ = true;
  bool paused_ = false;
  QScrollBar* scrollbar_ = nullptr;
  int scroll_offset_ = 0;
  bool updating_scrollbar_ = false;
};

} // namespace Frontend

#endif
