#include "exerciseplayer.h"

#include <QCommandLineParser>
#include <QDir>
#include <QGuiApplication>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>

// Writes every frame of the loaded exercise as frame-NNN.png, still camera,
// good form, then quits. The Swift example app does the same with CAPTURE_DIR.
static void capture(QQuickWindow *window, ExercisePlayer *player, const QString &folder, QSize size,
                    QList<int> frames) {
  QDir().mkpath(folder);
  player->setPlaying(false);
  player->setAutoOrbit(false);
  if (frames.isEmpty())
    for (int frame = 0; frame < player->frameCount(); ++frame) frames << frame;
  for (int frame : frames) {
    player->setFrame(frame);
    QCoreApplication::processEvents();
    QImage image = window->grabWindow();
    if (image.size() != size) image = image.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    image.convertToFormat(QImage::Format_RGB32).save(QDir(folder).filePath(QString::asprintf("frame-%03d.png", frame)));
    if (frame == frames.first()) qInfo("capture size %dx%d", image.width(), image.height());
  }
  QCoreApplication::exit(0);
}

int main(int argc, char *argv[]) {
  QGuiApplication app(argc, argv);
  app.setApplicationName("TalktoFit 3D Exercises");
  // Fusion draws the mistake buttons in their red and green.
  if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) QQuickStyle::setStyle("Fusion");

  QCommandLineParser parser;
  parser.setApplicationDescription("Plays an exercise of talktofit-3d-exercises with Qt Quick 3D.");
  parser.addHelpOption();
  QCommandLineOption data("data", "The data folder; the one built into the app by default.", "folder",
                          QStringLiteral(":/data"));
  QCommandLineOption exercise("exercise", "Exercise id.", "id", "bodyweight-squat");
  QCommandLineOption sex("sex", "male or female.", "sex", "male");
  QCommandLineOption theme("theme", "softBlue, softPink, silver, dark or darkest.", "theme", "softBlue");
  QCommandLineOption captureDir("capture", "Write every frame to this folder and quit.", "folder");
  QCommandLineOption captureSize("size", "Capture size in pixels.", "WxH", "800x1200");
  QCommandLineOption captureFrames("frames", "Capture only these frames, e.g. 0,30,60.", "list");
  QCommandLineOption mistake("mistake", "Look at this mistake.", "id");
  QCommandLineOption good("good", "With --mistake: show the good form there.");
  QCommandLineOption screenshot("screenshot", "Save the window, controls included, after two seconds and quit.", "file");
  parser.addOptions({data, exercise, sex, theme, captureDir, captureSize, captureFrames, mistake, good, screenshot});
  parser.process(app);

  const QStringList wh = parser.value(captureSize).split('x');
  const QSize size(wh.value(0).toInt(), wh.value(1).toInt());
  const bool capturing = parser.isSet(captureDir);

  QQmlApplicationEngine engine;
  // TTF_LOOK='{"lightScale":1.2}' overrides the look of the scene, for tuning.
  QVariantMap look = QJsonDocument::fromJson(qgetenv("TTF_LOOK")).object().toVariantMap();
  engine.setInitialProperties({
      {"dataFolder", parser.value(data).startsWith(':') ? parser.value(data) : QDir(parser.value(data)).absolutePath()},
      {"exercise", parser.value(exercise)},
      {"sex", parser.value(sex)},
      {"theme", parser.value(theme)},
      {"captureMode", capturing},
      {"mistake", parser.value(mistake)},
      {"wrong", !parser.isSet(good)},
      {"captureSize", size},
      {"look", look},
  });
  QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); },
                   Qt::QueuedConnection);
  engine.loadFromModule("TalktoFit", "Main");
  if (engine.rootObjects().isEmpty()) return 1;

  if (capturing) {
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    auto *player = window->findChild<ExercisePlayer *>("player");
    if (!player || !player->isReady()) {
      qCritical("capture: the exercise did not load: %s", player ? qPrintable(player->errorString()) : "no player");
      return 1;
    }
    const QString folder = parser.value(captureDir);
    QList<int> frames;
    for (const QString &f : parser.value(captureFrames).split(',', Qt::SkipEmptyParts)) frames << f.toInt();
    // Give the window time to be shown, and the camera to reach a mistake.
    QTimer::singleShot(1000, window, [=] { capture(window, player, folder, size, frames); });
  }
  if (parser.isSet(screenshot)) {
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    const QString file = parser.value(screenshot);
    QTimer::singleShot(2000, window, [=] {
      window->grabWindow().save(file);
      QCoreApplication::exit(0);
    });
  }
  return app.exec();
}
