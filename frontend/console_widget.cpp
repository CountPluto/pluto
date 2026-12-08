#include "console_widget.hpp"

#include <QFont>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPen>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QResizeEvent>
#include <QScrollBar>
#include <QWheelEvent>
#include <Qt>

#include <algorithm>
#include <cmath>

namespace Frontend {

ConsoleWidget::ConsoleWidget(QWidget* parent) : QWidget(parent)
{
  setFocusPolicy(Qt::StrongFocus);
  setMinimumSize(640, 420);
  setAttribute(Qt::WA_OpaquePaintEvent);
  effects_timer_.start();

  scrollbar_ = new QScrollBar(Qt::Vertical, this);
  scrollbar_->setObjectName(QStringLiteral("ConsoleScroll"));
  scrollbar_->setSingleStep(1);
  scrollbar_->setPageStep(TerminalScreen::rows);
  scrollbar_->setVisible(false);
  connect(scrollbar_, &QScrollBar::valueChanged, this, [this](const int value) {
    if (updating_scrollbar_) {
      return;
    }
    scroll_offset_ = scrollbar_->maximum() - value;
    update();
  });

  start_animation();
}

void
ConsoleWidget::set_input_handler(std::function<void(std::uint8_t)> handler)
{
  input_handler_ = std::move(handler);
}

void
ConsoleWidget::start_animation()
{
  if (!animation_enabled_) {
    animation_active_ = false;
    return;
  }
  animation_timer_.start();
  animation_active_ = true;
  update();
}

void
ConsoleWidget::skip_animation()
{
  if (animation_active_) {
    animation_active_ = false;
    update();
  }
}

void
ConsoleWidget::set_animation_enabled(const bool enabled)
{
  animation_enabled_ = enabled;
  if (!enabled) {
    animation_active_ = false;
    update();
  }
}

void
ConsoleWidget::set_crt_effects(const bool enabled)
{
  crt_effects_ = enabled;
  update();
}

void
ConsoleWidget::set_paused(const bool paused)
{
  if (paused_ == paused) {
    return;
  }
  paused_ = paused;
  update();
}

void
ConsoleWidget::tick_animation()
{
  if (animation_active_ && animation_timer_.elapsed() >= 3000) {
    animation_active_ = false;
    update_scrollbar();
  }
  if (animation_active_ || crt_effects_) {
    update();
  }
}

void
ConsoleWidget::feed(const std::uint8_t byte)
{
  const int old_history = static_cast<int>(screen_.scrollback().size());
  screen_.feed(byte);
  const int new_history = static_cast<int>(screen_.scrollback().size());
  if (scroll_offset_ > 0) {
    scroll_offset_ += new_history - old_history;
  } else {
    scroll_offset_ = 0;
  }
  dirty_ = true;
}

void
ConsoleWidget::feed(const std::string_view text)
{
  const int old_history = static_cast<int>(screen_.scrollback().size());
  screen_.feed(text);
  const int new_history = static_cast<int>(screen_.scrollback().size());
  if (scroll_offset_ > 0) {
    scroll_offset_ += new_history - old_history;
  } else {
    scroll_offset_ = 0;
  }
  dirty_ = true;
}

void
ConsoleWidget::clear()
{
  screen_.clear();
  scroll_offset_ = 0;
  dirty_ = true;
  update_scrollbar();
  update();
}

void
ConsoleWidget::scroll_to_live()
{
  if (scroll_offset_ == 0) {
    return;
  }
  scroll_offset_ = 0;
  update_scrollbar();
  update();
}

void
ConsoleWidget::scroll_by(const int lines)
{
  const int max_offset = maximum_scroll_offset();
  const int next = std::clamp(scroll_offset_ + lines, 0, max_offset);
  if (next == scroll_offset_) {
    return;
  }
  scroll_offset_ = next;
  update_scrollbar();
  update();
}

int
ConsoleWidget::maximum_scroll_offset() const noexcept
{
  return static_cast<int>(screen_.scrollback().size());
}

void
ConsoleWidget::update_scrollbar()
{
  if (scrollbar_ == nullptr) {
    return;
  }
  const int max_offset = maximum_scroll_offset();
  scroll_offset_ = std::clamp(scroll_offset_, 0, max_offset);
  updating_scrollbar_ = true;
  scrollbar_->setPageStep(TerminalScreen::rows);
  scrollbar_->setRange(0, max_offset);
  scrollbar_->setValue(max_offset - scroll_offset_);
  updating_scrollbar_ = false;
  scrollbar_->setVisible(max_offset > 0 && !animation_active_);
}

QRectF
ConsoleWidget::screenRect() const
{
  const QRectF outer = rect().adjusted(10, 10, -10, -10);
  return outer.adjusted(22, 22, -22, -22);
}

QString
ConsoleWidget::text() const
{
  QString result;
  for (const auto& line : screen_.lines()) {
    result += QString::fromStdString(line).trimmed();
    result += QLatin1Char('\n');
  }
  return result;
}

void
ConsoleWidget::refresh()
{
  if (dirty_) {
    dirty_ = false;
    update();
  }
  update_scrollbar();
}

void
ConsoleWidget::paintEvent(QPaintEvent*)
{
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing, true);

  const QRectF outer = rect().adjusted(10, 10, -10, -10);
  painter.setBrush(QColor(0x0b, 0x10, 0x0d));
  painter.setPen(QPen(QColor(0x2c, 0x3b, 0x30), 2));
  painter.drawRoundedRect(outer, 18, 18);

  const QRectF screen_rect = screenRect();
  painter.setBrush(QColor(0x04, 0x0a, 0x06));
  painter.setPen(QPen(QColor(0x18, 0x26, 0x1c), 1));
  painter.drawRoundedRect(screen_rect, 11, 11);

  QFont font(QStringLiteral("Noto Sans Mono"));
  font.setStyleHint(QFont::Monospace);
  font.setBold(false);

  qreal point_size = 18.0;
  QFontMetricsF metrics(font);
  while (point_size > 6.0) {
    font.setPointSizeF(point_size);
    metrics = QFontMetricsF(font);
    const qreal width = metrics.horizontalAdvance(QLatin1Char('M')) *
                        TerminalScreen::columns;
    const qreal height = metrics.lineSpacing() * TerminalScreen::rows;
    if (width <= screen_rect.width() - 24.0 &&
        height <= screen_rect.height() - 24.0) {
      break;
    }
    point_size -= 0.5;
  }
  painter.setFont(font);
  const qreal char_width = metrics.horizontalAdvance(QLatin1Char('M'));
  const qreal char_height = metrics.lineSpacing();
  const qreal text_width = char_width * TerminalScreen::columns;
  const qreal text_height = char_height * TerminalScreen::rows;
  const qreal origin_x = screen_rect.center().x() - text_width / 2.0;
  const qreal origin_y = screen_rect.center().y() - text_height / 2.0;

  painter.setClipRect(screen_rect);

  const auto& history = screen_.scrollback();
  const auto& lines = screen_.lines();
  const int total_lines = static_cast<int>(history.size()) + TerminalScreen::rows;
  const int first_visible = std::max(0, total_lines - TerminalScreen::rows -
                                          scroll_offset_);
  for (int row = 0; row < TerminalScreen::rows; ++row) {
    const int index = first_visible + row;
    const std::string* source = nullptr;
    if (index < static_cast<int>(history.size())) {
      source = &history[static_cast<std::size_t>(index)];
    } else if (index - static_cast<int>(history.size()) < TerminalScreen::rows) {
      source = &lines[static_cast<std::size_t>(index - history.size())];
    }
    if (source == nullptr) {
      continue;
    }
    const QString line =
      QString::fromStdString(*source).left(TerminalScreen::columns);
    if (line.trimmed().isEmpty()) {
      continue;
    }
    const qreal y = origin_y + char_height * (row + 1) - metrics.descent();
    draw_glow_text(painter, QPointF(origin_x, y), line);
  }

  if (scroll_offset_ == 0) {
    const int cursor_row = std::clamp(screen_.cursor_row(), 0, TerminalScreen::rows - 1);
    const int cursor_col = std::clamp(screen_.cursor_column(), 0, TerminalScreen::columns - 1);
    const QRectF cursor(origin_x + cursor_col * char_width,
                        origin_y + cursor_row * char_height,
                        char_width,
                        char_height);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0x7c, 0xff, 0xb2, 170));
    painter.drawRect(cursor);
  } else {
    painter.setPen(QColor(0xc8, 0xa8, 0x5a, 190));
    painter.setFont(QFont(QStringLiteral("Noto Sans Mono"), 9));
    painter.drawText(QPointF(screen_rect.left() + 8, screen_rect.top() + 16),
                     QStringLiteral("HISTORY +%1").arg(scroll_offset_));
  }

  paint_animation(painter, screen_rect);
  paint_crt_effects(painter, screen_rect);
  paint_pause_badge(painter, screen_rect);
}

void
ConsoleWidget::draw_glow_text(QPainter& painter,
                              const QPointF& position,
                              const QString& text)
{
  if (!crt_effects_) {
    painter.setPen(QColor(0x7c, 0xff, 0xb2));
    painter.drawText(position, text);
    return;
  }

  // A modest phosphor halo plus chromatic edge fringe. Keep the solid glyphs
  // on top so the result stays readable.
  painter.setPen(QColor(0x7c, 0xff, 0xb2, 34));
  painter.drawText(position + QPointF(-1.2, 0.0), text);
  painter.drawText(position + QPointF(1.2, 0.0), text);
  painter.drawText(position + QPointF(0.0, -1.2), text);
  painter.drawText(position + QPointF(0.0, 1.2), text);

  painter.setPen(QColor(0xff, 0x62, 0x62, 18));
  painter.drawText(position + QPointF(-1.8, 0.0), text);
  painter.setPen(QColor(0x62, 0xdf, 0xff, 18));
  painter.drawText(position + QPointF(1.8, 0.0), text);

  painter.setPen(QColor(0x9c, 0xff, 0xc3));
  painter.drawText(position, text);
}

void
ConsoleWidget::paint_crt_effects(QPainter& painter, const QRectF& screen_rect)
{
  if (!crt_effects_) {
    return;
  }

  painter.save();
  painter.setClipRect(screen_rect);
  const qreal t = static_cast<qreal>(effects_timer_.elapsed()) / 1000.0;

  // Scanlines.
  painter.setPen(QPen(QColor(0x00, 0x00, 0x00, 68), 1));
  for (qreal y = screen_rect.top() + 1; y < screen_rect.bottom(); y += 3) {
    painter.drawLine(QPointF(screen_rect.left(), y),
                     QPointF(screen_rect.right(), y));
  }

  // Slow rolling refresh band.
  const qreal band_center =
    screen_rect.top() + std::fmod(t * 54.0, screen_rect.height() + 120.0) - 60.0;
  QLinearGradient band(0.0, band_center - 42.0, 0.0, band_center + 42.0);
  band.setColorAt(0.0, QColor(0x9c, 0xff, 0xc3, 0));
  band.setColorAt(0.45, QColor(0x9c, 0xff, 0xc3, 9));
  band.setColorAt(0.55, QColor(0x9c, 0xff, 0xc3, 9));
  band.setColorAt(1.0, QColor(0x9c, 0xff, 0xc3, 0));
  painter.fillRect(QRectF(screen_rect.left(),
                          band_center - 42.0,
                          screen_rect.width(),
                          84.0),
                   band);

  // Very slow flicker; enough to feel alive without hurting readability.
  const int flicker = static_cast<int>(4.0 + 4.0 * std::sin(t * 7.3));
  painter.fillRect(screen_rect, QColor(0x00, 0x00, 0x00, flicker));

  // Vignette and curved-glass falloff.
  QRadialGradient vignette(screen_rect.center(),
                           std::max(screen_rect.width(), screen_rect.height()) * 0.72);
  vignette.setColorAt(0.0, QColor(0x00, 0x00, 0x00, 0));
  vignette.setColorAt(0.55, QColor(0x00, 0x00, 0x00, 18));
  vignette.setColorAt(0.82, QColor(0x00, 0x00, 0x00, 96));
  vignette.setColorAt(1.0, QColor(0x00, 0x00, 0x00, 185));
  painter.fillRect(screen_rect, vignette);

  // Sparse phosphor speckle.
  QRandomGenerator random(static_cast<quint32>(effects_timer_.elapsed() / 33));
  for (int i = 0; i < 90; ++i) {
    const qreal x = screen_rect.left() + random.bounded(screen_rect.width());
    const qreal y = screen_rect.top() + random.bounded(screen_rect.height());
    painter.setPen(QColor(0xb0, 0xff, 0xc8, 16 + (i % 22)));
    painter.drawPoint(QPointF(x, y));
  }

  // A faint glass reflection across the upper-left of the tube.
  QLinearGradient glass(screen_rect.topLeft(),
                        QPointF(screen_rect.left() + screen_rect.width() * 0.7,
                                screen_rect.top() + screen_rect.height() * 0.7));
  glass.setColorAt(0.0, QColor(0xff, 0xff, 0xff, 10));
  glass.setColorAt(0.35, QColor(0xff, 0xff, 0xff, 2));
  glass.setColorAt(1.0, QColor(0xff, 0xff, 0xff, 0));
  painter.fillRect(screen_rect, glass);

  painter.restore();
}

void
ConsoleWidget::paint_pause_badge(QPainter& painter, const QRectF& screen_rect)
{
  if (!paused_ || animation_active_) {
    return;
  }

  painter.save();
  painter.setClipRect(screen_rect);
  const QRectF badge(screen_rect.right() - 132.0,
                     screen_rect.top() + 10.0,
                     120.0,
                     30.0);
  painter.setBrush(QColor(0x2b, 0x20, 0x0b, 225));
  painter.setPen(QPen(QColor(0xff, 0xc8, 0x6a, 220), 1));
  painter.drawRoundedRect(badge, 5, 5);
  QFont font(QStringLiteral("Noto Sans Mono"));
  font.setStyleHint(QFont::Monospace);
  font.setPointSizeF(10.0);
  font.setBold(true);
  painter.setFont(font);
  painter.setPen(QColor(0xff, 0xd9, 0x91));
  painter.drawText(badge, Qt::AlignCenter, QStringLiteral("PAUSED"));
  painter.restore();
}

void
ConsoleWidget::paint_animation(QPainter& painter, const QRectF& screen_rect)
{
  if (!animation_active_) {
    return;
  }

  const qint64 elapsed = animation_timer_.elapsed();
  painter.save();
  painter.setClipRect(screen_rect);

  if (elapsed < 240) {
    // CRT power-on: a bright raster opens vertically from the centre line.
    painter.fillRect(screen_rect, QColor(0x02, 0x07, 0x04));
    const qreal progress = static_cast<qreal>(elapsed) / 240.0;
    const qreal h = std::max(1.0, screen_rect.height() * progress * 0.55);
    const QRectF beam(screen_rect.left(),
                      screen_rect.center().y() - h / 2.0,
                      screen_rect.width(),
                      h);
    painter.fillRect(beam, QColor(0x7c, 0xff, 0xb2, static_cast<int>(80 + 100 * progress)));
    painter.setPen(QPen(QColor(0xd8, 0xff, 0xd0, 220), 2));
    painter.drawLine(QPointF(screen_rect.left(), screen_rect.center().y()),
                     QPointF(screen_rect.right(), screen_rect.center().y()));
    painter.restore();
    return;
  }

  const qreal fade = elapsed > 2600
    ? std::clamp(1.0 - (elapsed - 2600) / 400.0, 0.0, 1.0)
    : 1.0;
  painter.setOpacity(fade);
  painter.fillRect(screen_rect, QColor(0x02, 0x07, 0x04));

  QFont title(QStringLiteral("Noto Sans Mono"));
  title.setStyleHint(QFont::Monospace);
  title.setBold(true);
  title.setPointSizeF(std::max(18.0, screen_rect.height() / 18.0));
  painter.setFont(title);
  painter.setPen(QColor(0x7c, 0xff, 0xb2));
  painter.drawText(QRectF(screen_rect.left() + 36,
                          screen_rect.top() + screen_rect.height() * 0.15,
                          screen_rect.width() - 72,
                          56),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   QStringLiteral("PLUTO"));

  QFont subtitle(QStringLiteral("Noto Sans Mono"));
  subtitle.setStyleHint(QFont::Monospace);
  subtitle.setPointSizeF(std::max(9.0, screen_rect.height() / 55.0));
  painter.setFont(subtitle);
  painter.setPen(QColor(0xc8, 0xa8, 0x5a));
  painter.drawText(QRectF(screen_rect.left() + 38,
                          screen_rect.top() + screen_rect.height() * 0.24,
                          screen_rect.width() - 76,
                          32),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   QStringLiteral("PDP-11/20  //  SYSTEM CONSOLE  //  RF11 BOOT"));

  struct Diagnostic
  {
    qint64 at;
    const char* text;
    bool accent;
  };
  static constexpr Diagnostic diagnostics[] = {
    { 420, "CORE MEMORY 56K ................ OK", false },
    { 620, "KA11 PROCESSOR ................. OK", false },
    { 820, "KW11-L LINE CLOCK .............. OK", false },
    { 1020, "KL11 CONSOLE ................... OK", false },
    { 1220, "RF11 FIXED DISK ................ READY", true },
    { 1420, "KE11-A EAE ..................... OK", false },
    { 1760, "BOOTING FROM RF11 TRACK 120 ...", true },
  };

  QFont mono(QStringLiteral("Noto Sans Mono"));
  mono.setStyleHint(QFont::Monospace);
  mono.setPointSizeF(std::max(8.0, screen_rect.height() / 48.0));
  painter.setFont(mono);
  const QFontMetricsF metrics(mono);
  qreal y = screen_rect.top() + screen_rect.height() * 0.38;
  for (const Diagnostic& diagnostic : diagnostics) {
    if (elapsed < diagnostic.at) {
      continue;
    }
    painter.setPen(diagnostic.accent ? QColor(0xff, 0xc8, 0x6a)
                                     : QColor(0x7c, 0xff, 0xb2));
    painter.drawText(QPointF(screen_rect.left() + 42, y),
                     QString::fromLatin1(diagnostic.text));
    y += metrics.lineSpacing();
  }

  const qreal progress = std::clamp((elapsed - 300.0) / 2200.0, 0.0, 1.0);
  const QRectF bar(screen_rect.left() + 42,
                   screen_rect.bottom() - 74,
                   screen_rect.width() - 84,
                   12);
  painter.setPen(QPen(QColor(0x2f, 0x4c, 0x35), 1));
  painter.setBrush(QColor(0x0a, 0x18, 0x0d));
  painter.drawRect(bar);
  painter.setPen(Qt::NoPen);
  painter.setBrush(QColor(0x7c, 0xff, 0xb2));
  painter.drawRect(QRectF(bar.left() + 2,
                          bar.top() + 2,
                          (bar.width() - 4) * progress,
                          bar.height() - 4));

  painter.setPen(QColor(0x9d, 0xb8, 0x8a));
  painter.drawText(QPointF(screen_rect.left() + 42, screen_rect.bottom() - 90),
                   QStringLiteral("%1%  //  PRESS ANY KEY TO SKIP")
                     .arg(static_cast<int>(progress * 100.0)));

  painter.restore();
}

void
ConsoleWidget::keyPressEvent(QKeyEvent* event)
{
  if (animation_active_) {
    skip_animation();
    event->accept();
    return;
  }

  if (event->key() == Qt::Key_PageUp) {
    scroll_by(TerminalScreen::rows - 1);
    event->accept();
    return;
  }
  if (event->key() == Qt::Key_PageDown) {
    scroll_by(-(TerminalScreen::rows - 1));
    event->accept();
    return;
  }
  if (event->key() == Qt::Key_Home && (event->modifiers() & Qt::ControlModifier)) {
    scroll_offset_ = maximum_scroll_offset();
    update_scrollbar();
    update();
    event->accept();
    return;
  }
  if (event->key() == Qt::Key_End && (event->modifiers() & Qt::ControlModifier)) {
    scroll_to_live();
    event->accept();
    return;
  }
  if (scroll_offset_ != 0) {
    scroll_to_live();
  }

  if (!input_handler_) {
    QWidget::keyPressEvent(event);
    return;
  }

  int key = event->key();
  switch (key) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
      input_handler_('\n');
      event->accept();
      return;
    case Qt::Key_Backspace:
      input_handler_(0x08);
      event->accept();
      return;
    case Qt::Key_Tab:
      input_handler_('\t');
      event->accept();
      return;
    case Qt::Key_Escape:
      input_handler_(0x1b);
      event->accept();
      return;
    case Qt::Key_Up:
      input_handler_(0x1b);
      input_handler_('[');
      input_handler_('A');
      event->accept();
      return;
    case Qt::Key_Down:
      input_handler_(0x1b);
      input_handler_('[');
      input_handler_('B');
      event->accept();
      return;
    default:
      break;
  }

  if ((event->modifiers() & Qt::ControlModifier) != 0 &&
      key >= Qt::Key_A && key <= Qt::Key_Z) {
    input_handler_(static_cast<std::uint8_t>(key - Qt::Key_A + 1));
    event->accept();
    return;
  }

  const QByteArray text = event->text().toUtf8();
  for (const char ch : text) {
    input_handler_(static_cast<std::uint8_t>(ch));
  }
  if (!text.isEmpty()) {
    event->accept();
    return;
  }
  QWidget::keyPressEvent(event);
}

void
ConsoleWidget::mousePressEvent(QMouseEvent* event)
{
  setFocus(Qt::MouseFocusReason);
  if (animation_active_) {
    skip_animation();
    event->accept();
    return;
  }
  QWidget::mousePressEvent(event);
}

void
ConsoleWidget::wheelEvent(QWheelEvent* event)
{
  if (animation_active_) {
    skip_animation();
  } else if (event->angleDelta().y() > 0) {
    scroll_by(3);
  } else if (event->angleDelta().y() < 0) {
    scroll_by(-3);
  }
  event->accept();
}

void
ConsoleWidget::resizeEvent(QResizeEvent* event)
{
  QWidget::resizeEvent(event);
  if (scrollbar_ == nullptr) {
    return;
  }
  const QRectF screen_rect = screenRect();
  scrollbar_->setGeometry(static_cast<int>(screen_rect.right()) - 14,
                          static_cast<int>(screen_rect.top()) + 8,
                          12,
                          static_cast<int>(screen_rect.height()) - 16);
  scrollbar_->raise();
  update_scrollbar();
}

} // namespace Frontend
