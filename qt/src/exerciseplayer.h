// Plays one exercise: loads it, runs the clock, blends the forms, moves the
// camera. A port of ExercisePlayerView.swift without the drawing, which is
// done by the QML scene (qml/PlayerView.qml) with the geometry in
// exercisegeometry.h.
#pragma once

#include "exerciseclip.h"

#include <QColor>
#include <QElapsedTimer>
#include <QObject>
#include <QQuaternion>
#include <QQmlEngine>
#include <QSizeF>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVector3D>

#include <memory>
#include <optional>

class ExercisePlayer : public QObject {
  Q_OBJECT
  QML_ELEMENT

  Q_PROPERTY(QString dataFolder READ dataFolder WRITE setDataFolder NOTIFY dataFolderChanged)
  Q_PROPERTY(QVariantList exercises READ exercises NOTIFY dataFolderChanged)
  Q_PROPERTY(QString exercise READ exercise WRITE setExercise NOTIFY exerciseChanged)
  Q_PROPERTY(QString sex READ sex WRITE setSex NOTIFY exerciseChanged)
  Q_PROPERTY(QString name READ name NOTIFY loaded)
  Q_PROPERTY(QVariantList mistakes READ mistakes NOTIFY loaded)
  Q_PROPERTY(QVariantList muscles READ muscles NOTIFY loaded)
  Q_PROPERTY(bool ready READ isReady NOTIFY loaded)
  Q_PROPERTY(QString error READ errorString NOTIFY errorChanged)

  Q_PROPERTY(bool playing READ playing WRITE setPlaying NOTIFY playingChanged)
  Q_PROPERTY(int frame READ frame WRITE setFrame NOTIFY posed)
  Q_PROPERTY(int frameCount READ frameCount NOTIFY loaded)
  Q_PROPERTY(int fps READ fps NOTIFY loaded)
  Q_PROPERTY(bool autoOrbit READ autoOrbit WRITE setAutoOrbit NOTIFY autoOrbitChanged)
  Q_PROPERTY(bool reduceMotion MEMBER m_reduceMotion NOTIFY autoOrbitChanged)

  /// The mistake to look at, "" for the whole body. `wrong` false shows the good form there.
  Q_PROPERTY(QString mistake READ mistake WRITE setMistake NOTIFY mistakeChanged)
  Q_PROPERTY(bool wrong READ wrong WRITE setWrong NOTIFY mistakeChanged)
  Q_PROPERTY(bool showingGood READ showingGood NOTIFY mistakeChanged)
  /// 1 is the first muscle of the exercise, 0 all of them.
  Q_PROPERTY(int muscle READ muscle WRITE setMuscle NOTIFY muscleChanged)
  Q_PROPERTY(QColor accent READ accent WRITE setAccent NOTIFY accentChanged)

  Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)
  Q_PROPERTY(QColor backdropEdge READ backdropEdge NOTIFY themeChanged)
  Q_PROPERTY(QColor backdropHalo READ backdropHalo NOTIFY themeChanged)
  Q_PROPERTY(QColor backdropMiddle READ backdropMiddle NOTIFY themeChanged)
  Q_PROPERTY(QColor rimColor READ rimColor NOTIFY themeChanged)
  Q_PROPERTY(QColor bodyColor READ bodyColor NOTIFY themeChanged)
  Q_PROPERTY(QUrl skin READ skin NOTIFY loaded)

  Q_PROPERTY(QSizeF viewSize READ viewSize WRITE setViewSize NOTIFY viewSizeChanged)
  Q_PROPERTY(QVector3D cameraPosition READ cameraPosition NOTIFY cameraChanged)
  Q_PROPERTY(QVector3D cameraTarget READ cameraTarget NOTIFY cameraChanged)
  Q_PROPERTY(bool guideVisible READ guideVisible NOTIFY guideChanged)
  Q_PROPERTY(bool muscleVisible READ muscleVisible NOTIFY guideChanged)

  /// Meshes of equipment: {name} each. Their places are in equipmentPoses.
  Q_PROPERTY(QVariantList equipment READ equipment NOTIFY loaded)
  /// {position, rotation} per item of `equipment`, after every pose.
  Q_PROPERTY(QVariantList equipmentPoses READ equipmentPoses NOTIFY equipmentPosed)
  /// Simple shapes: {shape (0 cylinder, 1 box, 2 ball), color, metalness, roughness}.
  Q_PROPERTY(QVariantList parts READ parts NOTIFY loaded)
  /// {position, rotation, scale, visible, opacity} per part, after every pose.
  Q_PROPERTY(QVariantList partPoses READ partPoses NOTIFY equipmentPosed)
  Q_PROPERTY(bool hasWater READ hasWater NOTIFY loaded)
  Q_PROPERTY(qreal waterHeight READ waterHeight NOTIFY loaded)

public:
  explicit ExercisePlayer(QObject *parent = nullptr);
  ~ExercisePlayer() override;

  QString dataFolder() const { return m_dataFolder; }
  void setDataFolder(const QString &folder);
  QVariantList exercises() const { return m_exercises; }
  QString exercise() const { return m_exercise; }
  void setExercise(const QString &id);
  QString sex() const { return m_sex; }
  void setSex(const QString &sex);
  QString name() const { return m_name; }
  QVariantList mistakes() const { return m_mistakes; }
  QVariantList muscles() const { return m_muscles; }
  bool isReady() const { return bool(m_clip); }
  QString errorString() const { return m_error; }

  bool playing() const { return m_playing; }
  void setPlaying(bool playing);
  int frame() const { return m_frame; }
  void setFrame(int frame);
  int frameCount() const { return m_clip ? m_clip->frameCount() : 0; }
  int fps() const { return m_clip ? m_clip->fps : 30; }
  bool autoOrbit() const { return m_autoOrbitEnabled; }
  void setAutoOrbit(bool on);

  QString mistake() const { return m_mistakeId; }
  void setMistake(const QString &id);
  bool wrong() const { return m_wrong; }
  void setWrong(bool wrong);
  bool showingGood() const { return m_mode == "good"; }
  int muscle() const { return m_muscle; }
  void setMuscle(int muscle);
  QColor accent() const { return m_accent; }
  void setAccent(const QColor &c);

  QString theme() const { return m_theme; }
  void setTheme(const QString &theme);
  QColor backdropEdge() const { return m_palette.edge; }
  QColor backdropHalo() const { return m_palette.halo; }
  QColor backdropMiddle() const { return m_palette.middle; }
  QColor rimColor() const { return m_palette.rim; }
  QColor bodyColor() const { return m_palette.body; }
  QUrl skin() const;

  QSizeF viewSize() const { return m_viewSize; }
  void setViewSize(const QSizeF &size);
  QVector3D cameraPosition() const { return m_cameraPosition; }
  QVector3D cameraTarget() const { return m_cameraTarget; }
  bool guideVisible() const { return !m_guide.isEmpty(); }
  bool muscleVisible() const { return m_guide.isEmpty() && !m_muscleSurface.isEmpty(); }
  QVariantList equipment() const { return m_equipmentItems; }
  QVariantList equipmentPoses() const { return m_equipmentPoses; }
  QVariantList parts() const { return m_partItems; }
  QVariantList partPoses() const { return m_partPoses; }
  bool hasWater() const { return m_water.has_value(); }
  qreal waterHeight() const { return m_water.value_or(0); }

  /// Drag by pixels, pinch by a factor. Both stop the automatic turn.
  Q_INVOKABLE void orbit(qreal dx, qreal dy);
  Q_INVOKABLE void zoom(qreal factor);
  Q_INVOKABLE void takeControl() { m_orbit.manual = true; }
  /// Picks the muscle under a ray in scene coordinates, like a tap on the iPhone.
  Q_INVOKABLE int tap(const QVector3D &origin, const QVector3D &direction);
  /// The mistake first, then the good form, then the whole body again.
  Q_INVOKABLE void cycleMistake(const QString &id);

  // For the geometry.
  const ExerciseClip *clip() const { return m_clip.get(); }
  const SurfaceData &muscleSurface() const { return m_muscleSurface; }
  const SurfaceData &guideSurface() const { return m_guide; }
  float pulse() const;
  const QList<QList<float>> &shadows() const { return m_shadows; }
  const EquipmentMesh *equipmentMesh(const QString &name) const {
    auto it = m_meshes.constFind(name);
    return it == m_meshes.cend() ? nullptr : &*it;
  }

signals:
  void dataFolderChanged();
  void exerciseChanged();
  void loaded();
  void posed();
  void errorChanged();
  void playingChanged();
  void autoOrbitChanged();
  void mistakeChanged();
  void muscleChanged();
  void accentChanged();
  void themeChanged();
  void viewSizeChanged();
  void cameraChanged();
  void guideChanged();
  void muscleSurfaceChanged();
  void equipmentPosed();

private:
  struct Palette { QColor edge, halo, middle, rim, body; };
  struct Angle {
    Vec3 center;
    float yaw = 0, pitch = 0, height = 0, width = 0, zoom = 1;
    Angle() = default;
    explicit Angle(const CameraSpec &c);
    Angle toward(const Angle &target, float t) const;
  };
  // Form changes run on their own timeline, so a paused rep still blends.
  struct FormBlend {
    FormWeights weights = {{"good", 1}};
    bool active = false;
    FormWeights from;
    QString to;
    double last = 0, elapsed = 0;
    void select(const QString &mode, double time, bool animated);
    void advance(double time);
    float weight(const QString &mode) const;
  };
  // Uses the playback clock, not the frame, so loops never reset the camera.
  struct AutoOrbit {
    std::optional<double> last;
    double elapsed = 0;
    bool manual = false;
    void pause() { last.reset(); elapsed = 0; }
    float advance(double time);
  };

  void load();
  void renderPose();
  void updateSurface();
  void updateClock();
  void tick();
  void placeCamera();
  void selectGuide(bool hadMistake);
  void showForm();
  void rebuildMuscles();
  void updateEquipment(Vec3 barPosition);
  bool revealGuide();
  double now() const { return m_clock.nsecsElapsed() / 1e9; }

  QString m_dataFolder, m_exercise = "bodyweight-squat", m_sex = "male", m_name, m_error;
  QVariantList m_exercises, m_mistakes, m_muscles;
  QList<float> m_shares;
  QList<QList<float>> m_shadows;
  std::optional<float> m_water;
  QHash<QString, EquipmentMesh> m_meshes;
  // Which item is what: a prop held by a joint (or the bar when -1), a mesh
  // standing still, or a moving machine part.
  struct Item { enum Kind { Prop, Still, Machine } kind; int index; Vec3 position; Quat rotation; };
  QList<Item> m_items;
  QVariantList m_equipmentItems, m_equipmentPoses, m_partItems, m_partPoses;
  struct PartPose { Vec3 position, scale; Quat rotation; bool visible = true; bool faded = false; };
  QList<PartPose> m_partState;
  Vec3 m_cameraBack;
  QHash<QString, QString> m_regions;
  std::unique_ptr<ExerciseClip> m_clip;
  QHash<QString, CameraSpec> m_guides;
  std::optional<Angle> m_angle, m_overview, m_initial;
  struct Transition { Angle start, end; double time; };
  std::optional<Transition> m_transition;
  std::optional<std::pair<Vec3, Vec3>> m_limits;

  bool m_playing = true, m_autoOrbitEnabled = true, m_reduceMotion = false, m_wrong = true;
  int m_frame = 0, m_muscle = 0;
  QString m_mistakeId, m_mode = "good";
  FormBlend m_form;
  AutoOrbit m_orbit;
  std::optional<double> m_lastTime;
  QColor m_accent = QColor(0xff, 0x3b, 0x30);  // systemRed
  QString m_theme = "softBlue";
  Palette m_palette;
  QSizeF m_viewSize;
  QVector3D m_cameraPosition, m_cameraTarget;
  SurfaceData m_muscleSurface, m_guide;
  QHash<QString, SurfaceData> m_guideCache;
  QList<float> m_muscleUnion;

  QTimer m_timer;
  QElapsedTimer m_clock;
  bool m_loadPending = false;
};
