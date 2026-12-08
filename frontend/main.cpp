#include "main_window.hpp"

#include <QApplication>
#include <QCommandLineParser>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QMessageBox>
#include <QPixmap>
#include <QTimer>

int
main(int argc, char* argv[])
{
  QApplication app(argc, argv);
  QCoreApplication::setApplicationName(QStringLiteral("pdp1120-gui"));
  QCoreApplication::setOrganizationName(QStringLiteral("Pluto"));

  QCommandLineParser parser;
  parser.setApplicationDescription(
    QStringLiteral("Pluto PDP-11/20 graphical console"));
  parser.addHelpOption();
  const QCommandLineOption image_option(
    QStringList{ QStringLiteral("i"), QStringLiteral("rf-image") },
    QStringLiteral("RF11 image path"),
    QStringLiteral("path"),
    QStringLiteral(".cache/research-unix-v2-beta/s1s2unix_rf.img"));
  parser.addOption(image_option);
  const QCommandLineOption screenshot_option(
    QStringLiteral("screenshot"),
    QStringLiteral("Render frames, save a PNG, then exit"),
    QStringLiteral("path"));
  parser.addOption(screenshot_option);
  const QCommandLineOption type_option(
    QStringLiteral("type"),
    QStringLiteral("Inject text into the guest console (for automation)"),
    QStringLiteral("text"));
  parser.addOption(type_option);
  const QCommandLineOption no_animation_option(
    QStringLiteral("no-boot-animation"),
    QStringLiteral("Skip the CRT startup animation"));
  parser.addOption(no_animation_option);
  const QCommandLineOption no_smooth_option(
    QStringLiteral("no-smooth"),
    QStringLiteral("Start with smooth full-speed mode disabled"));
  parser.addOption(no_smooth_option);
  const QCommandLineOption paused_option(
    QStringLiteral("paused"),
    QStringLiteral("Start the machine paused"));
  parser.addOption(paused_option);
  const QCommandLineOption screenshot_delay_option(
    QStringLiteral("screenshot-delay"),
    QStringLiteral("Delay before --screenshot in milliseconds"),
    QStringLiteral("ms"),
    QStringLiteral("15000"));
  parser.addOption(screenshot_delay_option);
  parser.process(app);

  const QString path = parser.value(image_option);
  if (!QFileInfo::exists(path)) {
    QMessageBox::critical(nullptr,
                          QStringLiteral("PLUTO"),
                          QStringLiteral("RF image not found:\n%1").arg(path));
    return 1;
  }

  Frontend::MainWindow window(path.toStdString(),
                              !parser.isSet(no_animation_option));
  if (parser.isSet(no_smooth_option)) {
    window.set_smooth_enabled(false);
  }
  if (parser.isSet(paused_option)) {
    window.set_paused(true);
  }
  window.show();

  if (parser.isSet(type_option)) {
    const std::string text = parser.value(type_option).toStdString();
    QTimer::singleShot(5000, &window, [&window, text] {
      window.inject_input(text);
    });
  }

  if (parser.isSet(screenshot_option)) {
    const QString output = parser.value(screenshot_option);
    const int delay = parser.value(screenshot_delay_option).toInt();
    QTimer::singleShot(delay, &app, [&window, &app, output] {
      if (!window.grab().save(output)) {
        QMessageBox::warning(nullptr,
                             QStringLiteral("PLUTO"),
                             QStringLiteral("Could not save screenshot"));
      }
      QFile sidecar(output + QStringLiteral(".txt"));
      if (sidecar.open(QIODevice::WriteOnly | QIODevice::Text)) {
        sidecar.write(window.console_text().toUtf8());
      }
      app.quit();
    });
  }
  return QApplication::exec();
}
