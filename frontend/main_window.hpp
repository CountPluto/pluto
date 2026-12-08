#pragma once
#ifndef ICE_PDP_MAIN_WINDOW_H
#define ICE_PDP_MAIN_WINDOW_H

#include "ka11.hpp"

#include <QElapsedTimer>
#include <QMainWindow>

#include <array>
#include <atomic>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

class QAction;
class QLabel;
class QPushButton;
class QTimer;

namespace Frontend {

class ConsoleWidget;

class MainWindow : public QMainWindow
{
public:
  explicit MainWindow(std::string image_path,
                      bool show_boot_animation = true,
                      QWidget* parent = nullptr);
  ~MainWindow() override;
  void inject_input(const std::string& text);
  void set_smooth_enabled(bool enabled);
  void set_paused(bool paused);
  [[nodiscard]] QString console_text() const;

private:
  void build_ui();
  void boot();
  void set_running(bool running);
  void set_smooth(bool smooth);
  void worker_loop(std::stop_token stop);
  void ui_tick();
  void step_once();
  void update_debug_view();
  void focus_console();

  static std::optional<std::uint8_t> console_input(void* context);
  static void console_output(void* context, std::uint8_t byte);

  pdp11 cpu_{};
  ConsoleWidget* console_ = nullptr;
  QTimer* timer_ = nullptr;
  std::string image_path_;

  std::mutex machine_mutex_;
  std::mutex input_mutex_;
  QElapsedTimer input_activity_timer_;
  std::mutex output_mutex_;
  std::deque<std::uint8_t> input_queue_;
  std::deque<std::uint8_t> output_queue_;
  std::jthread worker_;

  std::atomic<bool> running_{ true };
  std::atomic<bool> smooth_{ true };
  std::atomic<std::uint64_t> executed_{ 0 };
  bool console_dirty_ = false;
  std::uint64_t console_bytes_ = 0;

  std::array<QLabel*, 6> registers_{};
  QLabel* pc_label_ = nullptr;
  QLabel* sp_label_ = nullptr;
  QLabel* psw_label_ = nullptr;
  QLabel* status_label_ = nullptr;
  QLabel* devices_label_ = nullptr;
  QLabel* state_lamp_ = nullptr;
  QPushButton* run_button_ = nullptr;
  QAction* smooth_action_ = nullptr;
  QAction* run_action_ = nullptr;
};

} // namespace Frontend

#endif
