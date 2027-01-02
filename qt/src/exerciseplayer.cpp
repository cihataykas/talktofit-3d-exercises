#include "exerciseplayer.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtEndian>

#ifdef Q_OS_MACOS
#include <CoreFoundation/CoreFoundation.h>
#endif

#include <cmath>

static constexpr float Pi = 3.14159265358979f;

ExercisePlayer::Angle::Angle(const CameraSpec &c)
    : center(c.center), yaw(std::atan2(c.from.x, c.from.z)),
      pitch(std::atan2(c.from.y, std::hypot(c.from.x, c.from.z))), height(c.height), width(c.width) {}

ExercisePlayer::Angle ExercisePlayer::Angle::toward(const Angle &target, float t) const {
  Angle result = *this;
  result.center += (target.center - center) * t;
  const float difference = target.yaw - yaw;
  result.yaw += std::atan2(std::sin(difference), std::cos(difference)) * t;
  result.pitch += (target.pitch - pitch) * t;
  result.height += (target.height - height) * t;
  result.width += (target.width - width) * t;
  result.zoom += (target.zoom - zoom) * t;
  return result;
}

void ExercisePlayer::FormBlend::select(const QString &mode, double time, bool animated) {
  if (!animated || weight(mode) == 1) {
    active = false;
    weights = {{mode, 1}};
  } else {
    elapsed = 0;
    from = weights;
    to = mode;
    last = time;
    active = true;
  }
}

void ExercisePlayer::FormBlend::advance(double time) {
  if (!active) return;
  // A slow frame must not skip the change.
  elapsed += std::min(1.0 / 12, std::max(0.0, time - last));
  last = std::max(last, time);
  const float t = float(elapsed / 0.6);
  if (t >= 1) {
    weights = {{to, 1}};
    active = false;
    return;
  }
  const float amount = t * t * (3 - 2 * t);
  weights.clear();
  bool found = false;
  for (const auto &[k, w] : from) {
    float value = w * (1 - amount);
    if (k == to) {
      value += amount;
      found = true;
    }
    weights.append({k, value});
  }
  if (!found) weights.append({to, amount});
}

float ExercisePlayer::FormBlend::weight(const QString &mode) const {
  for (const auto &[k, w] : weights)
    if (k == mode) return w;
  return 0;
}

float ExercisePlayer::AutoOrbit::advance(double time) {
  if (manual) return 0;
  const double dt = std::min(1.0 / 12, std::max(0.0, time - last.value_or(time)));
  last = time;
  // Ease up to one turn a minute.
  const double speed = std::min(1.0, (elapsed + dt * 0.5) / 0.8);
  elapsed += dt;
  return float(dt * speed * 2 * M_PI / 60);
}

ExercisePlayer::ExercisePlayer(QObject *parent) : QObject(parent) {
  m_clock.start();
  m_timer.setTimerType(Qt::PreciseTimer);
  m_timer.setInterval(1000 / 60);
  connect(&m_timer, &QTimer::timeout, this, &ExercisePlayer::tick);
#ifdef Q_OS_MACOS
  // The system's Reduce motion: no turning, no animated camera or forms.
  Boolean valid = false;
  m_reduceMotion = CFPreferencesGetAppBooleanValue(CFSTR("reduceMotion"), CFSTR("com.apple.universalaccess"), &valid) && valid;
#endif
  setTheme("softBlue");
}

ExercisePlayer::~ExercisePlayer() = default;

void ExercisePlayer::setDataFolder(const QString &folder) {
  if (folder == m_dataFolder) return;
  m_dataFolder = folder;
  m_exercises.clear();
  QFile f(QDir(folder).filePath("catalog.json"));
  if (f.open(QIODevice::ReadOnly)) {
    for (const auto &v : QJsonDocument::fromJson(f.readAll()).array()) {
      QJsonObject e = v.toObject();
      const QString id = e.value("id").toString();
      m_exercises.append(QVariantMap{{"id", id}, {"name", e.value("name").toString()}});
    }
  }
  emit dataFolderChanged();
  load();
}

void ExercisePlayer::setExercise(const QString &id) {
  if (id == m_exercise) return;
  m_exercise = id;
  emit exerciseChanged();
  load();
}

void ExercisePlayer::setSex(const QString &sex) {
  if (sex == m_sex) return;
  m_sex = sex;
  emit exerciseChanged();
  load();
}

QUrl ExercisePlayer::skin() const {
  const QString file = QDir(m_dataFolder).filePath("skins/" + m_sex + ".jpg");
  // :/data/… in the resources is qrc:/data/… for QML.
  return file.startsWith(':') ? QUrl("qrc" + file) : QUrl::fromLocalFile(file);
}

void ExercisePlayer::load() {
  if (m_dataFolder.isEmpty()) return;
  const QDir data(m_dataFolder);
  try {
    QFile catalog(data.filePath("catalog.json"));
    if (!catalog.open(QIODevice::ReadOnly)) throw AssetError("no catalog.json");
    QJsonObject entry;
    for (const auto &v : QJsonDocument::fromJson(catalog.readAll()).array())
      if (v.toObject().value("id").toString() == m_exercise) entry = v.toObject();
    if (entry.isEmpty()) throw AssetError(("no exercise " + m_exercise).toStdString());

    const ExerciseAsset asset = ExerciseAsset::clip(data.filePath("clips/" + m_exercise + "-" + m_sex + ".bin"));
    const ExerciseAsset rig = ExerciseAsset::shared(data.filePath("rigs/" + asset.string("rig")));
    rig.verifyRig(asset.string("rigHash"));
    auto clip = std::make_unique<ExerciseClip>(asset, rig);
    const auto framing = asset.camera();
    if (!framing) throw AssetError("no camera");

    m_name = entry.value("name").toString();
    m_mistakes.clear();
    m_regions.clear();
    for (const auto &v : entry.value("mistakes").toArray()) {
      QJsonObject m = v.toObject();
      m_mistakes.append(m.toVariantMap());
      m_regions.insert(m.value("id").toString(), m.value("region").toString());
    }
    m_muscles.clear();
    m_shares.clear();
    for (const auto &v : entry.value("muscles").toArray()) {
      m_muscles.append(v.toObject().toVariantMap());
      m_shares.append(0.8f * float(v.toObject().value("share").toDouble()));
    }
    m_guides = asset.guides();
    m_shadows = asset.floatRows("shadows");
    if (asset.header.contains("water"))
      m_water = float(asset.header.value("water").toDouble());
    else
      m_water.reset();
    // Equipment: the prop (twice for two hands), what stands still, the
    // pieces of a machine, and the machine parts that move.
    QHash<QString, EquipmentMesh> meshes;
    QList<Item> items;
    auto mesh = [&](const QString &name) {
      if (!meshes.contains(name))
        meshes.insert(name, EquipmentMesh::from(ExerciseAsset::shared(data.filePath("equipment/" + name))));
    };
    QVariantList names;
    if (asset.header.contains("prop")) {
      const QString name = asset.string("prop");
      mesh(name);
      const QList<int> &joints = clip->propIndices();
      if (joints.isEmpty()) {
        items.append({Item::Prop, -1, {}, {}});
        names.append(name);
      }
      for (int joint : joints) {
        items.append({Item::Prop, joint, {}, {}});
        names.append(name);
      }
    }
    if (asset.header.contains("stationary")) {
      const QString name = asset.string("stationary");
      mesh(name);
      items.append({Item::Still, 0, {}, {}});
      names.append(name);
    }
    for (const Piece &piece : asset.pieces()) {
      mesh(piece.name);
      const float *v = piece.place;
      items.append({Item::Still, 0, Vec3(v[0], v[1], v[2]), Quat(Vec3(v[3], v[4], v[5]), v[6]).normalized()});
      names.append(piece.name);
    }
    const QStringList rigid = asset.strings("rigid");
    for (int i = 0; i < rigid.size(); ++i) {
      mesh(rigid[i]);
      items.append({Item::Machine, i, {}, {}});
      names.append(rigid[i]);
    }
    m_angle = Angle(*framing);
    m_overview = m_angle;
    m_initial = m_angle;
    const auto bounds = asset.floatRows("bounds");
    if (bounds.size() == 2 && bounds[0].size() == 3 && bounds[1].size() == 3)
      m_limits = std::pair{Vec3(bounds[0][0], bounds[0][1], bounds[0][2]), Vec3(bounds[1][0], bounds[1][1], bounds[1][2])};
    else
      m_limits.reset();
    m_clip = std::move(clip);
    m_meshes = meshes;
    m_items = items;
    m_equipmentItems.clear();
    for (const QVariant &name : names) m_equipmentItems.append(QVariantMap{{"name", name}});
    m_partItems.clear();
    m_partState.clear();
    for (const auto &part : m_clip->parts()) {
      const int rgb = int(part[3]);
      const bool metal = rgb == 0xD4DCDE || rgb == 0xBAC1C2;
      m_partItems.append(QVariantMap{{"shape", int(part[0])}, {"color", QColor::fromRgb(rgb)},
                                     {"metalness", metal ? 0.45 : 0.0}, {"roughness", metal ? 0.29 : 0.72}});
      PartPose pose;
      pose.scale = Vec3(part[1], 1, part[2]);
      m_partState.append(pose);
    }
    m_orbit = AutoOrbit();
    m_muscle = 0;
    m_frame = 0;
    m_lastTime.reset();
    m_transition.reset();
    m_guideCache.clear();
    m_guide = {};
    m_error.clear();
    emit errorChanged();
    m_clip->pose(0, m_form.weights);
    rebuildMuscles();
    emit loaded();
    emit muscleChanged();
    renderPose();
    if (!m_mistakeId.isEmpty()) selectGuide(false);
    placeCamera();
    updateClock();
  } catch (const std::exception &e) {
    m_error = QString::fromUtf8(e.what());
    qWarning("ExercisePlayer: %s", e.what());
    emit errorChanged();
  }
}

void ExercisePlayer::rebuildMuscles() {
  m_muscleSurface = {};
  bool any = false;
  for (float s : m_shares) any |= s > 0;
  if (m_clip && any) {
    // The union once; a tap isolates a muscle in the same buffer.
    m_muscleSurface = SurfaceData::build(m_clip->muscleWeights(m_shares, 0), m_clip->triangles);
    if (m_muscle != 0) {
      const QList<float> w = m_clip->muscleWeights(m_shares, m_muscle);
      for (qsizetype i = 0; i < m_muscleSurface.ids.size(); ++i) m_muscleSurface.strength[i] = w[m_muscleSurface.ids[i]];
    }
  }
  emit muscleSurfaceChanged();
  emit guideChanged();
}

void ExercisePlayer::setMuscle(int muscle) {
  if (muscle == m_muscle) return;
  m_muscle = muscle;
  if (m_clip && !m_muscleSurface.isEmpty()) {
    const QList<float> w = m_clip->muscleWeights(m_shares, muscle);
    for (qsizetype i = 0; i < m_muscleSurface.ids.size(); ++i) m_muscleSurface.strength[i] = w[m_muscleSurface.ids[i]];
    emit muscleSurfaceChanged();
  }
  emit muscleChanged();
}

void ExercisePlayer::setAccent(const QColor &c) {
  if (c == m_accent) return;
  m_accent = c;
  emit accentChanged();
}

void ExercisePlayer::setTheme(const QString &theme) {
  auto rgb = [](int v) { return QColor::fromRgb(v); };
  Palette p;
  if (theme == "softPink") {
    p = {rgb(0xecafc3), rgb(0xffdeea), rgb(0xf5c2d6), rgb(0xffa0cb), rgb(0xded5d9)};
  } else if (theme == "silver") {
    p = {rgb(0xe9ebee), rgb(0xffffff), rgb(0xd3d8df), rgb(0xdfe9f3), rgb(0xd3d7dd)};
  } else if (theme == "darkest") {
    p = {rgb(0x000000), rgb(0x39393b), rgb(0x19191a), rgb(0xffffff), rgb(0xccccce)};
  } else {
    const bool night = theme == "dark";
    p = {rgb(night ? 0x101724 : 0xeff4fa), rgb(night ? 0x293f65 : 0xffffff), rgb(night ? 0x192944 : 0xe2ecfa),
         rgb(0x73b0ff), rgb(0xcad5e1)};
  }
  m_theme = theme;
  m_palette = p;
  emit themeChanged();
}

void ExercisePlayer::setPlaying(bool playing) {
  if (playing == m_playing) return;
  m_playing = playing;
  emit playingChanged();
  updateClock();
}

void ExercisePlayer::setFrame(int frame) {
  if (!m_clip) return;
  m_frame = std::clamp(frame, 0, frameCount() - 1);
  renderPose();
}

void ExercisePlayer::setAutoOrbit(bool on) {
  if (on == m_autoOrbitEnabled) return;
  m_autoOrbitEnabled = on;
  emit autoOrbitChanged();
}

void ExercisePlayer::setMistake(const QString &id) {
  if (id == m_mistakeId) return;
  const bool had = !m_mistakeId.isEmpty();
  m_mistakeId = id;
  selectGuide(had);
  showForm();
  emit mistakeChanged();
}

void ExercisePlayer::setWrong(bool wrong) {
  if (wrong == m_wrong) return;
  m_wrong = wrong;
  showForm();
  emit mistakeChanged();
}

void ExercisePlayer::cycleMistake(const QString &id) {
  if (id != m_mistakeId) {
    setMistake(id);
    setWrong(true);
  } else if (m_wrong) {
    setWrong(false);
  } else {
    setMistake(QString());
  }
}

void ExercisePlayer::showForm() {
  const QString mode = m_wrong && !m_mistakeId.isEmpty() ? m_mistakeId : QStringLiteral("good");
  if (mode == m_mode) return;
  m_mode = mode;
  const bool animate = m_clip && !m_reduceMotion;
  m_form.select(mode, now(), animate);
  if (animate)
    updateSurface();
  else
    renderPose();
  updateClock();
}

void ExercisePlayer::updateClock() {
  if (!m_playing) m_lastTime.reset();
  if (!m_playing || !m_mistakeId.isEmpty() || m_transition) m_orbit.pause();
  if (!(m_playing || m_transition || m_form.active) || !m_clip) {
    m_timer.stop();
    m_lastTime.reset();
    return;
  }
  if (!m_timer.isActive()) m_timer.start();
}

void ExercisePlayer::tick() {
  if (!m_clip) return;
  const double time = now();
  if (m_transition) {
    const float t = float(std::min(1.0, std::max(0.0, (time - m_transition->time) / 0.44)));
    m_angle = m_transition->start.toward(m_transition->end, t * t * (3 - 2 * t));
    if (t == 1) m_transition.reset();
    placeCamera();
  } else if (m_playing && m_mistakeId.isEmpty() && m_autoOrbitEnabled && !m_reduceMotion) {
    const float turn = m_orbit.advance(time);
    if (turn > 0 && m_angle) {
      m_angle->yaw += turn;
      placeCamera();
    }
  }
  bool needsPose = m_form.active;
  if (m_form.active) m_form.advance(time);
  if (m_playing) {
    const double start = m_lastTime.value_or(time);
    // Ramp the tempo without jumping to another rep.
    const double cadence = m_clip->acceleratesTempo() ? m_form.weight("tempo") : 0;
    const double rate = double(m_clip->fps) * (1 + cadence);
    const int advance = std::max(0, int(std::round((time - start) * rate)));
    m_lastTime = start + advance / rate;
    if (advance > 0) {
      m_frame = (m_frame + advance) % m_clip->frameCount();
      needsPose = true;
    }
  }
  if (needsPose) renderPose();
  if (!m_playing && !m_transition && !m_form.active) updateClock();
}

void ExercisePlayer::renderPose() {
  if (!m_clip) return;
  const Vec3 bar = m_clip->pose(m_frame, m_form.weights);
  updateEquipment(bar);
  if (!m_mistakeId.isEmpty() && !m_transition) revealGuide();
  emit posed();
  emit equipmentPosed();
}

static QVariantMap placeMap(Vec3 p, Quat q) {
  return {{"position", QVector3D(p.x, p.y, p.z)}, {"rotation", QQuaternion(q.r, q.v.x, q.v.y, q.v.z)}};
}

// Stand a part between its two ends, like `align` in the Swift player.
static void align(Vec3 a, Vec3 b, Vec3 &position, Vec3 &scale, Quat &rotation, bool &visible) {
  const float len = length(b - a);
  visible = len > 0.0001f;
  if (!visible) return;
  scale.y = len;
  rotation = Quat::fromTo(Vec3(0, 1, 0), (b - a) / len);
  position = (a + b) * 0.5f;
}

void ExercisePlayer::updateEquipment(Vec3 bar) {
  m_equipmentPoses.clear();
  for (Item &item : m_items) {
    if (item.kind == Item::Prop) {
      if (item.index < 0) {
        item.position = bar;
        item.rotation = Quat();
      } else {
        m_clip->propTransform(item.index, item.position, item.rotation);
      }
    } else if (item.kind == Item::Machine) {
      m_clip->machineTransform(item.index, item.position, item.rotation);
    }
    m_equipmentPoses.append(placeMap(item.position, item.rotation));
  }
  const auto &parts = m_clip->parts();
  const auto &ends = m_clip->endpoints();
  int moving = 0;
  for (int i = 0; i < parts.size(); ++i) {
    const auto &part = parts[i];
    PartPose &pose = m_partState[i];
    if (part.size() == 4) {
      align(ends[2 * moving], ends[2 * moving + 1], pose.position, pose.scale, pose.rotation, pose.visible);
      ++moving;
    } else {
      align(Vec3(part[4], part[5], part[6]), Vec3(part[7], part[8], part[9]), pose.position, pose.scale, pose.rotation,
            pose.visible);
    }
  }
  m_partPoses.clear();
  for (const PartPose &p : m_partState) {
    QVariantMap map = placeMap(p.position, p.rotation);
    map.insert("scale", QVector3D(p.scale.x, p.scale.y, p.scale.z));
    map.insert("visible", p.visible);
    map.insert("opacity", p.faded ? 0.2 : 1.0);
    m_partPoses.append(map);
  }
}

// Fade the parts of a machine that cross the line of sight to the mark of a
// mistake. The whole station stays in the overview.
bool ExercisePlayer::revealGuide() {
  if (!m_clip || m_partState.isEmpty()) return false;
  const auto guide = m_guides.constFind(m_mistakeId);
  const bool hasCenter = !m_mistakeId.isEmpty() && guide != m_guides.cend();
  const Vec3 direction = m_cameraBack;
  bool changed = false;
  for (PartPose &part : m_partState) {
    bool occluded = false;
    if (hasCenter) {
      const Quat q = part.rotation.conjugate();
      const Vec3 a = q.act(guide->center + direction * 0.10f - part.position);
      const Vec3 d = q.act(direction);
      const Vec3 extent = part.scale * 0.5f + Vec3(0.105f, 0.105f, 0.105f);
      float start = 0, end = 6;
      for (int axis = 0; axis < 3; ++axis) {
        if (std::fabs(d[axis]) < 1e-5f) {
          if (std::fabs(a[axis]) > extent[axis]) end = -1;
        } else {
          const float u = (-extent[axis] - a[axis]) / d[axis];
          const float v = (extent[axis] - a[axis]) / d[axis];
          start = std::max(start, std::min(u, v));
          end = std::min(end, std::max(u, v));
        }
      }
      occluded = start < end;
    }
    changed |= occluded != part.faded;
    part.faded = occluded;
  }
  if (changed) {
    for (int i = 0; i < m_partState.size(); ++i) {
      QVariantMap map = m_partPoses.value(i).toMap();
      map.insert("opacity", m_partState[i].faded ? 0.2 : 1.0);
      m_partPoses[i] = map;
    }
  }
  return changed;
}

float ExercisePlayer::pulse() const {
  if (!m_clip) return 0.55f;
  const float phase = float(m_frame) / float(m_clip->frameCount()) * 8 * Pi;
  return m_reduceMotion ? 0.55f : 0.5f + 0.5f * std::sin(phase);
}

void ExercisePlayer::updateSurface() {
  if (!m_mistakeId.isEmpty()) emit posed();
}

// Frame once on selection. Changing form keeps the same angle.
void ExercisePlayer::selectGuide(bool hadMistake) {
  if (!m_clip || !m_angle) return;
  const Angle start = *m_angle;
  if (!hadMistake) m_overview = start;
  const auto guide = m_guides.constFind(m_mistakeId);
  const bool hasGuide = !m_mistakeId.isEmpty() && guide != m_guides.cend();
  const QString region = m_regions.value(m_mistakeId);
  const float radius = hasGuide && guide->radius ? *guide->radius : 0.08f;
  m_guide = {};
  if (!region.isEmpty() && radius > 0) {
    const QString key = region + " " + QString::number(radius);
    if (!m_guideCache.contains(key)) {
      const QList<float> w = m_clip->guideWeights(region, radius);
      m_guideCache.insert(key, w.isEmpty() ? SurfaceData{} : SurfaceData::build(w, m_clip->triangles));
    }
    m_guide = m_guideCache.value(key);
  }
  emit guideChanged();
  updateSurface();
  const std::optional<Angle> target = hasGuide ? std::optional<Angle>(Angle(*guide)) : m_overview;
  if (!target) return;
  if (m_reduceMotion) {
    m_transition.reset();
    m_angle = target;
    placeCamera();
  } else {
    m_transition = Transition{start, *target, now()};
  }
  updateClock();
}

void ExercisePlayer::setViewSize(const QSizeF &size) {
  if (size == m_viewSize) return;
  m_viewSize = size;
  emit viewSizeChanged();
  placeCamera();
}

void ExercisePlayer::placeCamera() {
  if (!m_angle || m_viewSize.width() <= 0 || m_viewSize.height() <= 0) return;
  const Angle &angle = *m_angle;
  Vec3 center = angle.center;
  const float yaw = angle.yaw, pitch = angle.pitch;
  const Vec3 direction(std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch));
  const float ratio = float(m_viewSize.height() / m_viewSize.width());
  float height = std::max(angle.height, angle.width * ratio);
  // The authored framing holds at the starting angle. On a turn, fit the
  // whole space the exercise needs.
  if (m_mistakeId.isEmpty() && m_limits && m_initial) {
    const Vec3 right(std::cos(yaw), 0, -std::sin(yaw));
    const Vec3 up = cross(direction, right);
    const Vec3 delta = m_limits->second - m_limits->first;
    const float fit = std::max(dot(abs3(right), delta) * ratio, dot(abs3(up), delta));
    const float turn = std::min(1.0f, 3 * std::hypot(std::sin((yaw - m_initial->yaw) / 2), std::sin((pitch - m_initial->pitch) / 2)));
    const float blend = turn * turn * (3 - 2 * turn);
    center += ((m_limits->first + m_limits->second) * 0.5f - center) * blend;
    height += std::max(0.0f, fit + 0.18f - height) * blend;
  }
  const float dist = height / (2 * std::tan(Pi / 60) * angle.zoom);
  const Vec3 eye = center + direction * dist;
  m_cameraBack = direction;
  m_cameraPosition = QVector3D(eye.x, eye.y, eye.z);
  m_cameraTarget = QVector3D(center.x, center.y, center.z);
  emit cameraChanged();
  if (!m_transition && m_clip && revealGuide()) emit equipmentPosed();
}

void ExercisePlayer::orbit(qreal dx, qreal dy) {
  if (!m_angle) return;
  m_orbit.manual = true;
  m_transition.reset();
  m_angle->yaw -= float(dx) * 0.013f;
  m_angle->pitch = std::min(1.56f, std::max(-1.56f, m_angle->pitch + float(dy) * 0.013f));
  updateClock();
  placeCamera();
}

void ExercisePlayer::zoom(qreal factor) {
  if (!m_angle) return;
  m_orbit.manual = true;
  m_transition.reset();
  m_angle->zoom = std::min(4.0f, std::max(0.40f, m_angle->zoom * float(factor)));
  updateClock();
  placeCamera();
}

int ExercisePlayer::tap(const QVector3D &origin, const QVector3D &direction) {
  if (!m_clip) return 0;
  QVector3D d = direction.normalized();
  const int hit = m_clip->hit(Vec3(origin.x(), origin.y(), origin.z()), Vec3(d.x(), d.y(), d.z()));
  setMuscle(m_muscle == hit ? 0 : hit);
  return m_muscle;
}
