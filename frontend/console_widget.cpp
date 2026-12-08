#include "console_widget.hpp"

#include <QFont>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPen>
#include <Qt>

#include <algorithm>

namespace Frontend {

ConsoleWidget::ConsoleWidget(QWidget* parent) : QWidget(parent)
{
  setFocusPolicy(Qt::StrongFocus);
  setMinimumSize(640, 420);
  setAttribute(Qt::WA_OpaquePaintEvent);
}

void
ConsoleWidget::set_input_handler(std::function<void(std::uint8_t)> handler)
{
  input_handler_ = std::move(handler);
}

void
ConsoleWidget::feed(const std::uint8_t byte)
{
  screen_.feed(byte);
  dirty_ = true;
}

void
ConsoleWidget::feed(const std::string_view text)
{
  screen_.feed(text);
  dirty_ = true;
}

void
ConsoleWidget::clear()
{
  screen_.clear();
  dirty_ = true;
  update();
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

  const QRectF screen_rect = outer.adjusted(22, 22, -22, -22);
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
  painter.setPen(QColor(0x7c, 0xff, 0xb2));

  const auto& lines = screen_.lines();
  for (int row = 0; row < TerminalScreen::rows; ++row) {
    const qreal y = origin_y + char_height * (row + 1) - metrics.descent();
    painter.drawText(QPointF(origin_x, y),
                     QString::fromStdString(lines[row]).left(TerminalScreen::columns));
  }

  const int cursor_row = std::clamp(screen_.cursor_row(), 0, TerminalScreen::rows - 1);
  const int cursor_col = std::clamp(screen_.cursor_column(), 0, TerminalScreen::columns - 1);
  const QRectF cursor(origin_x + cursor_col * char_width,
                      origin_y + cursor_row * char_height,
                      char_width,
                      char_height);
  painter.setPen(Qt::NoPen);
  painter.setBrush(QColor(0x7c, 0xff, 0xb2, 170));
  painter.drawRect(cursor);

  // Restrained scanline treatment.
  painter.setPen(QPen(QColor(0x00, 0x00, 0x00, 70), 1));
  for (qreal y = screen_rect.top() + 1; y < screen_rect.bottom(); y += 4) {
    painter.drawLine(QPointF(screen_rect.left(), y),
                     QPointF(screen_rect.right(), y));
  }
}

void
ConsoleWidget::keyPressEvent(QKeyEvent* event)
{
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
  QWidget::mousePressEvent(event);
}

} // namespace Frontend
