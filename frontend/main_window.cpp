#include "main_window.hpp"

#include "console_widget.hpp"
#include "devices/ke11a.hpp"
#include "devices/kl11.hpp"
#include "devices/kw11l.hpp"
#include "devices/rf11.hpp"
#include "devices/switch_register.hpp"
#include "session.hpp"

#include <QAction>
#include <QApplication>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QFont>
#include <QFontMetrics>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSplitter>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <chrono>
#include <thread>

namespace Frontend {
namespace {

QString
octal(const std::uint16_t value)
{
  return QString::number(value, 8).rightJustified(6, QLatin1Char('0'));
}

QString
flag_text(const std::uint16_t psw)
{
  return QStringLiteral("N%1 Z%2 V%3 C%4")
    .arg((psw >> 3) & 1)
    .arg((psw >> 2) & 1)
    .arg((psw >> 1) & 1)
    .arg(psw & 1);
}

} // namespace

MainWindow::MainWindow(std::string image_path,
                       const bool show_boot_animation,
                       QWidget* parent)
  : QMainWindow(parent), image_path_(std::move(image_path))
{
  build_ui();
  input_activity_timer_.start();
  console_->set_animation_enabled(show_boot_animation);
  boot();

  timer_ = new QTimer(this);
  timer_->setTimerType(Qt::PreciseTimer);
  timer_->setInterval(16);
  connect(timer_, &QTimer::timeout, this, [this] { ui_tick(); });
  timer_->start();

  worker_ = std::jthread([this](const std::stop_token stop) { worker_loop(stop); });
  QTimer::singleShot(0, this, [this] { focus_console(); });
}

MainWindow::~MainWindow()
{
  if (timer_ != nullptr) {
    timer_->stop();
  }
  if (worker_.joinable()) {
    worker_.request_stop();
    worker_.join();
  }
}

void
MainWindow::inject_input(const std::string& text)
{
  input_activity_timer_.restart();
  const std::scoped_lock lock(input_mutex_);
  for (const char ch : text) {
    input_queue_.push_back(static_cast<std::uint8_t>(ch));
  }
}

QString
MainWindow::console_text() const
{
  return console_ != nullptr ? console_->text() : QString();
}

void
MainWindow::build_ui()
{
  const QFileInfo image_info(QString::fromStdString(image_path_));
  const QString image_name =
    image_info.fileName().isEmpty() ? QStringLiteral("NO IMAGE")
                                    : image_info.fileName();
  setWindowTitle(
    QStringLiteral("PLUTO — DEC PDP-11/20 — %1").arg(image_name));
  resize(1280, 820);
  setStyleSheet(QStringLiteral(
    "QMainWindow { background: #11150f; }"
    "QWidget { color: #d8d2b0; font-family: monospace; }"
    "QGroupBox { border: 1px solid #59634d; border-radius: 6px;"
    " margin-top: 12px; padding-top: 10px; background: #1d2419; }"
    "QGroupBox::title { subcontrol-origin: margin; left: 9px;"
    " padding: 0 4px; color: #b9d18f; }"
    "QLabel { color: #d8d2b0; }"
    "QPushButton { background: #293323; color: #e7dca8;"
    " border: 1px solid #657350; border-radius: 4px; padding: 5px 10px; }"
    "QPushButton:hover { background: #3a4830; }"
    "QToolBar { background: #171d14; border: 0; spacing: 4px; }"
    "QToolButton { background: transparent; color: #d8d2b0;"
    " padding: 4px 9px; border: 1px solid transparent; border-radius: 4px;"
    " outline: none; }"
    "QToolButton:hover { background: #222a1e; border-color: #4b5740; }"
    "QToolButton:focus { background: transparent; border-color: transparent;"
    " outline: none; }"
    "QToolButton:checked { background: #3a4830; border: 1px solid #7cffb2;"
    " color: #b9d18f; }"
    "QToolButton:checked:hover, QToolButton:checked:focus {"
    " background: #3a4830; border: 1px solid #7cffb2; color: #b9d18f; }"
    "QStatusBar { background: #171d14; color: #9aa880; }"
    "#IdentityBar { background: #1a2117; border-bottom: 1px solid #4b5740; }"
    "#IdentityBrand { color: #b9d18f; font-weight: bold;"
    " letter-spacing: 1px; }"
    "#IdentityHardware { color: #e7dca8; }"
    "#IdentityMedia { color: #9fd8ff; }"
    "#IdentityLamp { color: #7cffb2; }"
    "#IdentitySep { color: #4b5740; }"
    "#ConsoleScroll { background: #07110c; width: 10px; border: 0; }"
    "#ConsoleScroll::handle { background: #3d633f; border-radius: 3px;"
    " min-height: 24px; }"
    "#ConsoleScroll::add-line, #ConsoleScroll::sub-line { height: 0; }"
    "#ConsoleScroll::add-page, #ConsoleScroll::sub-page { background: transparent; }"));

  console_ = new ConsoleWidget(this);
  console_->set_input_handler([this](const std::uint8_t byte) {
    input_activity_timer_.restart();
    const std::scoped_lock lock(input_mutex_);
    input_queue_.push_back(byte);
  });

  auto* processor = new QGroupBox(QStringLiteral("PROCESSOR"), this);
  auto* processor_layout = new QFormLayout(processor);
  processor_layout->setContentsMargins(10, 14, 10, 10);
  for (int i = 0; i < 6; ++i) {
    registers_[static_cast<std::size_t>(i)] = new QLabel(octal(0), processor);
    processor_layout->addRow(QStringLiteral("R%1").arg(i),
                             registers_[static_cast<std::size_t>(i)]);
  }
  pc_label_ = new QLabel(octal(0), processor);
  sp_label_ = new QLabel(octal(0), processor);
  psw_label_ = new QLabel(QStringLiteral("000000  N0 Z0 V0 C0"), processor);
  processor_layout->addRow(QStringLiteral("PC"), pc_label_);
  processor_layout->addRow(QStringLiteral("SP"), sp_label_);
  processor_layout->addRow(QStringLiteral("PSW"), psw_label_);

  status_label_ = new QLabel(QStringLiteral("BOOTING"), this);
  status_label_->setStyleSheet(QStringLiteral("color: #b9d18f; font-weight: bold;"));
  devices_label_ = new QLabel(QStringLiteral("waiting for devices"), this);
  devices_label_->setWordWrap(true);

  auto* device_box = new QGroupBox(QStringLiteral("DEVICES"), this);
  auto* device_layout = new QVBoxLayout(device_box);
  device_layout->setContentsMargins(10, 14, 10, 10);
  device_layout->addWidget(devices_label_);

  auto* side = new QWidget(this);
  side->setMinimumWidth(290);
  side->setMaximumWidth(380);
  auto* side_layout = new QVBoxLayout(side);
  side_layout->setContentsMargins(8, 8, 8, 8);
  side_layout->addWidget(status_label_);
  side_layout->addWidget(processor);
  side_layout->addWidget(device_box);
  side_layout->addStretch(1);

  auto* identity = new QFrame(this);
  identity->setObjectName(QStringLiteral("IdentityBar"));
  auto* identity_layout = new QHBoxLayout(identity);
  identity_layout->setContentsMargins(14, 5, 14, 5);
  identity_layout->setSpacing(12);

  auto* brand = new QLabel(QStringLiteral("PLUTO // SYSTEM CONSOLE"), identity);
  brand->setObjectName(QStringLiteral("IdentityBrand"));
  auto* hardware = new QLabel(QStringLiteral("DEC PDP-11/20"), identity);
  hardware->setObjectName(QStringLiteral("IdentityHardware"));

  const QFontMetrics image_metrics(identity->font());
  const QString elided_image =
    image_metrics.elidedText(image_name, Qt::ElideMiddle, 250);
  auto* media = new QLabel(QStringLiteral("RF11 · %1").arg(elided_image), identity);
  media->setObjectName(QStringLiteral("IdentityMedia"));
  media->setToolTip(image_info.absoluteFilePath());

  auto* separator = new QFrame(identity);
  separator->setFrameShape(QFrame::VLine);
  separator->setObjectName(QStringLiteral("IdentitySep"));
  auto* separator2 = new QFrame(identity);
  separator2->setFrameShape(QFrame::VLine);
  separator2->setObjectName(QStringLiteral("IdentitySep"));

  state_lamp_ = new QLabel(QStringLiteral("● WAIT"), identity);
  state_lamp_->setObjectName(QStringLiteral("IdentityLamp"));
  auto* lamp = state_lamp_;

  identity_layout->addWidget(brand);
  identity_layout->addWidget(separator);
  identity_layout->addWidget(hardware);
  identity_layout->addWidget(separator2);
  identity_layout->addWidget(media);
  identity_layout->addStretch(1);
  identity_layout->addWidget(lamp);

  auto* splitter = new QSplitter(Qt::Horizontal, this);
  splitter->addWidget(console_);
  splitter->addWidget(side);
  splitter->setStretchFactor(0, 1);
  splitter->setStretchFactor(1, 0);
  splitter->setSizes({ 930, 320 });

  auto* central = new QWidget(this);
  auto* central_layout = new QVBoxLayout(central);
  central_layout->setContentsMargins(0, 0, 0, 0);
  central_layout->setSpacing(0);
  central_layout->addWidget(identity);
  central_layout->addWidget(splitter, 1);
  setCentralWidget(central);

  auto* toolbar = addToolBar(QStringLiteral("Machine"));
  toolbar->setMovable(false);
  run_action_ = toolbar->addAction(QStringLiteral("Pause"));
  auto* run_action = run_action_;
  auto* step_action = toolbar->addAction(QStringLiteral("Step"));
  auto* reset_action = toolbar->addAction(QStringLiteral("Reset + Boot"));
  toolbar->addSeparator();
  auto* crt_action = toolbar->addAction(QStringLiteral("CRT FX ON"));
  crt_action->setCheckable(true);
  crt_action->setChecked(true);
  crt_action->setToolTip(QStringLiteral("Toggle CRT post-processing"));
  connect(crt_action, &QAction::toggled, this, [this, crt_action](const bool enabled) {
    console_->set_crt_effects(enabled);
    crt_action->setText(enabled ? QStringLiteral("CRT FX ON")
                                : QStringLiteral("CRT FX OFF"));
  });
  smooth_action_ = toolbar->addAction(QStringLiteral("Smooth ON"));
  auto* smooth_action = smooth_action_;
  smooth_action->setCheckable(true);
  smooth_action->setChecked(true);
  smooth_action->setToolTip(
    QStringLiteral("Full speed: larger CPU slices; OFF: throttled idle"));
  connect(smooth_action, &QAction::toggled, this, [this, smooth_action](const bool enabled) {
    set_smooth(enabled);
    smooth_action->setText(enabled ? QStringLiteral("Smooth ON")
                                   : QStringLiteral("Smooth OFF"));
  });
  connect(run_action, &QAction::triggered, this, [this] {
    set_running(!running_.load());
  });
  connect(step_action, &QAction::triggered, this, [this] {
    set_running(false);
    step_once();
  });
  connect(reset_action, &QAction::triggered, this, [this] { boot(); });

  statusBar()->showMessage(QStringLiteral("PLUTO online"));
}

void
MainWindow::boot()
{
  std::string error;
  std::vector<std::uint8_t> image;
  if (!Machine::read_rf_image(image_path_, image, error)) {
    QMessageBox::critical(this, QStringLiteral("PLUTO"), QString::fromStdString(error));
    set_running(false);
    return;
  }

  {
    const std::scoped_lock lock(machine_mutex_);
    cpu_.reset();
    cpu_.unibus.device<Devices::RF11>().set_image(image);
    if (!Machine::apply_rf_boot(cpu_, image, error)) {
      set_running(false);
    } else {
      cpu_.unibus.device<Devices::KL11>().attach(
        &MainWindow::console_input, &MainWindow::console_output, this);
    }
  }
  if (!error.empty() && !running_.load()) {
    QMessageBox::critical(this, QStringLiteral("PLUTO"), QString::fromStdString(error));
    return;
  }

  {
    const std::scoped_lock lock(input_mutex_);
    input_queue_.clear();
  }
  {
    const std::scoped_lock lock(output_mutex_);
    output_queue_.clear();
  }
  if (console_ != nullptr) {
    console_->clear();
  }
  console_bytes_ = 0;
  executed_.store(0);
  set_running(true);
  update_debug_view();
  focus_console();
}

void
MainWindow::set_running(const bool running)
{
  running_.store(running);
  if (run_action_ != nullptr) {
    run_action_->setText(running ? QStringLiteral("Pause") : QStringLiteral("Run"));
  }
  if (console_ != nullptr) {
    console_->set_paused(!running);
  }
  update_debug_view();
}

void
MainWindow::set_paused(const bool paused)
{
  set_running(!paused);
}

void
MainWindow::set_smooth(const bool smooth)
{
  smooth_.store(smooth);
}

void
MainWindow::set_smooth_enabled(const bool enabled)
{
  set_smooth(enabled);
  if (smooth_action_ != nullptr) {
    smooth_action_->setChecked(enabled);
    smooth_action_->setText(enabled ? QStringLiteral("Smooth ON")
                                    : QStringLiteral("Smooth OFF"));
  }
}

void
MainWindow::worker_loop(const std::stop_token stop)
{
  using clock = std::chrono::steady_clock;
  while (!stop.stop_requested()) {
    if (!running_.load()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
      continue;
    }

    std::uint64_t completed = 0;
    const bool full_speed = smooth_.load();
    const auto slice = std::chrono::milliseconds(full_speed ? 8 : 2);
    const auto start = clock::now();
    {
      const std::scoped_lock lock(machine_mutex_);
      while (clock::now() - start < slice && !cpu_.faulted && !cpu_.halted) {
        if (cpu_.waiting) {
          for (int i = 0; i < 1024 && cpu_.waiting; ++i) {
            (void)cpu_.step();
          }
        } else if (!cpu_.step()) {
          break;
        } else {
          ++completed;
        }
      }
    }
    if (completed != 0) {
      executed_.fetch_add(completed, std::memory_order_relaxed);
    }
    if (full_speed) {
      std::this_thread::yield();
    } else {
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
  }
}

void
MainWindow::ui_tick()
{
  std::deque<std::uint8_t> pending;
  {
    const std::scoped_lock lock(output_mutex_);
    pending.swap(output_queue_);
  }
  if (!pending.empty()) {
    for (const std::uint8_t byte : pending) {
      console_->feed(byte);
      ++console_bytes_;
    }
    console_->refresh();
  }
  console_->tick_animation();
  update_debug_view();
}

void
MainWindow::step_once()
{
  {
    const std::scoped_lock lock(machine_mutex_);
    if (cpu_.faulted || cpu_.halted) {
      return;
    }
    if (cpu_.waiting) {
      (void)cpu_.step();
    } else if (cpu_.step()) {
      executed_.fetch_add(1, std::memory_order_relaxed);
    }
  }
  console_->refresh();
  update_debug_view();
}

void
MainWindow::update_debug_view()
{
  const std::scoped_lock lock(machine_mutex_);
  for (int i = 0; i < 6; ++i) {
    registers_[static_cast<std::size_t>(i)]->setText(
      octal(cpu_.registers[static_cast<std::size_t>(i)]));
  }
  pc_label_->setText(octal(cpu_.registers[Types::program_counter]));
  sp_label_->setText(octal(cpu_.registers[Types::stack_pointer]));
  psw_label_->setText(
    QStringLiteral("%1  %2")
      .arg(octal(cpu_.registers[Types::status]), flag_text(cpu_.registers[Types::status])));

  const bool recently_active =
    input_activity_timer_.isValid() && input_activity_timer_.elapsed() < 400;

  QString state = QStringLiteral("RUNNING");
  QString lamp_text = QStringLiteral("● RUN");
  QString lamp_style = QStringLiteral("color: #7cffb2;");
  if (cpu_.faulted) {
    state = QStringLiteral("FAULT");
    lamp_text = QStringLiteral("● FAULT");
    lamp_style = QStringLiteral("color: #ff7d6a;");
  } else if (cpu_.halted) {
    state = QStringLiteral("HALT");
    lamp_text = QStringLiteral("● HALT");
    lamp_style = QStringLiteral("color: #ff7d6a;");
  } else if (!running_.load()) {
    state = QStringLiteral("PAUSED");
    lamp_text = QStringLiteral("● PAUSED");
    lamp_style = QStringLiteral("color: #ffc86a;");
  } else if (cpu_.waiting && !recently_active) {
    state = QStringLiteral("IDLE");
    lamp_text = QStringLiteral("● IDLE");
    lamp_style = QStringLiteral("color: #9aa880;");
  } else if (cpu_.waiting && recently_active) {
    state = QStringLiteral("ACTIVE");
    lamp_text = QStringLiteral("● ACTIVE");
    lamp_style = QStringLiteral("color: #7cffb2;");
  }
  if (state_lamp_ != nullptr) {
    state_lamp_->setText(lamp_text);
    state_lamp_->setStyleSheet(lamp_style);
  }
  status_label_->setText(
    QStringLiteral("%1   %2 instructions   %3 console bytes")
      .arg(state)
      .arg(executed_.load())
      .arg(console_bytes_));

  const std::uint16_t lks = cpu_.unibus.read_word(Devices::KW11L::base);
  const std::uint16_t tks = cpu_.unibus.read_word(Devices::KL11::base);
  const std::uint16_t tps = cpu_.unibus.read_word(Devices::KL11::base + 4);
  const std::uint16_t dcs = cpu_.unibus.read_word(Devices::RF11::base);
  const std::uint16_t ke_ac = cpu_.unibus.read_word(Devices::KE11A::base + 2);
  devices_label_->setText(
    QStringLiteral("KL11  TKS %1  TPS %2\n"
                   "KW11  LKS %3\n"
                   "RF11  DCS %4\n"
                   "KE11  AC  %5\n"
                   "SW    173700")
      .arg(octal(tks), octal(tps), octal(lks), octal(dcs), octal(ke_ac)));

  statusBar()->showMessage(
    QStringLiteral("PC %1  PSW %2  %3 instructions")
      .arg(octal(cpu_.registers[Types::program_counter]),
           octal(cpu_.registers[Types::status]))
      .arg(executed_.load()));
}

void
MainWindow::focus_console()
{
  if (console_ != nullptr) {
    console_->setFocus(Qt::OtherFocusReason);
  }
}

std::optional<std::uint8_t>
MainWindow::console_input(void* context)
{
  auto* window = static_cast<MainWindow*>(context);
  const std::scoped_lock lock(window->input_mutex_);
  if (window->input_queue_.empty()) {
    return std::nullopt;
  }
  const std::uint8_t byte = window->input_queue_.front();
  window->input_queue_.pop_front();
  return byte;
}

void
MainWindow::console_output(void* context, const std::uint8_t byte)
{
  auto* window = static_cast<MainWindow*>(context);
  const std::scoped_lock lock(window->output_mutex_);
  window->output_queue_.push_back(byte);
}

} // namespace Frontend
