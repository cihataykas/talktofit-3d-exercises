#include "exerciseclip.h"

#include <QJsonArray>
#include <QSet>

#include <cmath>
#include <limits>

Quat Joint::rotation() const {
  return Quat::fromMatrix(Mat3::rows(x.xyz(), y.xyz(), z.xyz())).normalized();
}

Joint Joint::interpolate(const Joint &a, const Joint &b, float t, Vec3 pivot) {
  if (t <= 0) return a;
  if (t >= 1) return b;
  const Quat q = Quat::slerp(a.rotation(), b.rotation(), t);
  const Mat3 r = q.matrix();
  const Vec4 p(pivot, 1);
  const Vec3 offset = a.apply(p) * (1 - t) + b.apply(p) * t - q.act(pivot);
  return {Vec4(r.r[0], offset.x), Vec4(r.r[1], offset.y), Vec4(r.r[2], offset.z)};
}

// Dual quaternion skinning in one common bind space, for the arms.
ExerciseClip::Rigid::Rigid(const Joint &joint, Vec3 origin, Quat frame) {
  const Quat rotation = joint.rotation() * frame.conjugate();
  real = rotation.vector();
  const Vec3 t = Vec3(joint.x.w, joint.y.w, joint.z.w) - rotation.act(origin);
  dual = (Quat(t, 0) * rotation).vector() * 0.5f;
}

void ExerciseClip::Rigid::add(const Rigid &value, float weight) {
  const float w = dot(real, value.real) < 0 ? -weight : weight;
  real += value.real * w;
  dual += value.dual * w;
}

Vec3 ExerciseClip::Rigid::transform(Vec3 rest) const {
  const float len = std::max(1e-8f, length(real));
  const Quat rotation = Quat::fromVector(real / len);
  const Vec3 translation = (Quat::fromVector(dual / len) * rotation.conjugate()).v * 2.0f;
  return rotation.act(rest) + translation;
}

SurfaceData SurfaceData::build(const QList<float> &weights, const QList<int> &triangles) {
  SurfaceData s;
  QHash<int, quint16> lookup;
  for (qsizetype i = 0; i + 2 < triangles.size(); i += 3) {
    const int face[3] = {triangles[i], triangles[i + 1], triangles[i + 2]};
    if (!(weights[face[0]] > 0 || weights[face[1]] > 0 || weights[face[2]] > 0)) continue;
    for (int id : face) {
      auto it = lookup.constFind(id);
      if (it != lookup.cend()) {
        s.indices.append(*it);
      } else {
        if (s.ids.size() > 65535) throw AssetError("overlay too large");
        const quint16 index = quint16(s.ids.size());
        lookup.insert(id, index);
        s.indices.append(index);
        s.ids.append(id);
      }
    }
  }
  s.strength.reserve(s.ids.size());
  for (int id : s.ids) s.strength.append(weights[id]);
  return s;
}

ExerciseClip::Path ExerciseClip::readPath(const ExerciseAsset &asset, const QString &key, int count) const {
  Path path;
  path.samples = asset.array<Joint>(key);
  if (asset.header.contains("prop") && !asset.header.contains("propJoints"))
    path.positions = asset.points(key + "Bar");
  else
    path.positions = QList<Vec3>(path.samples.size() / count);
  int moving = 0;
  for (const auto &part : m_parts)
    if (part.size() == 4) ++moving;
  const int stride = moving * 2;
  if (stride) path.endpoints = asset.points(key + "Parts");
  const int machines = int(asset.strings("rigid").size());
  if (machines) path.places = asset.array<float>(key + "Rigid");
  if (path.endpoints.size() != qsizetype(stride) * path.positions.size() ||
      path.places.size() != qsizetype(7) * machines * path.positions.size() ||
      path.positions.size() < 2 || path.samples.size() != path.positions.size() * count)
    throw AssetError(("bad path " + key).toStdString());
  return path;
}

ExerciseClip::ExerciseClip(const ExerciseAsset &asset, const ExerciseAsset &rig) {
  const QStringList names = rig.strings("joints");
  const int count = int(names.size());
  const QList<quint16> map16 = rig.array<quint16>("weld");
  m_spans = rig.array<quint8>("spans");
  m_bones = rig.array<quint8>("bones");
  m_bind = rig.array<Vec4>("bind");
  qsizetype spanTotal = 0;
  for (quint8 s : m_spans) spanTotal += s;
  int maxBone = 0, maxWeld = 0;
  for (quint8 b : m_bones) maxBone = std::max(maxBone, int(b));
  for (quint16 w : map16) maxWeld = std::max(maxWeld, int(w));
  if (count == 0 || spanTotal != m_bind.size() || m_bind.size() != m_bones.size() || maxBone >= count ||
      maxWeld >= m_spans.size())
    throw AssetError("bad rig");

  const QString rigName = asset.string("rig");
  const bool female = rigName.endsWith("-female");
  const float height = female ? 1.71f : 1.82f;
  const bool bench = names.contains("spine");
  // The hand has its own sculpted local coordinates.
  const bool open = rigName.contains("-palm-");
  for (int j = 0; j < count; ++j)
    if (names[j].startsWith("grip")) m_handBones.insert(j);
  for (const QString &name : names) {
    if (!name.startsWith("grip")) {
      m_restFrames.append(Quat());
      continue;
    }
    const float s = name.endsWith("L") ? -1 : 1;
    const Vec3 along = normalize(Vec3(s * (open ? 0.38f : (female ? 0.43f : 0.35f)), -1, open ? 0.12f : 0.10f));
    const Vec3 side = normalize(cross(along, Vec3(0, 0, open ? -1.0f : 1.0f)));
    m_restFrames.append(Quat::fromMatrix(Mat3::columns(side, along, cross(side, along))));
  }
  for (int j = 0; j < count; ++j) {
    const QString &name = names[j];
    if (m_handBones.contains(j)) {
      const float s = name.endsWith("L") ? -1 : 1;
      const Vec3 wrist = (female ? Vec3(s * 0.184f, 0.541f, 0) : Vec3(s * 0.212f, 0.520f, -0.004f)) * height;
      m_restOrigins.append(wrist + m_restFrames[j].act(Vec3(0, 0.09f, open ? 0 : 0.015f)));
    } else {
      m_restOrigins.append(bench && (name == "spine" || name == "pelvis") ? Vec3(0, 0.6f * height, 0) : Vec3());
    }
  }
  for (const QString &key : names) {
    const float side = key.endsWith("L") ? -1 : 1;
    if (key.startsWith("upper"))
      m_pivots.append((female ? Vec3(side * 0.081f, 0.795f, -0.039f) : Vec3(side * 0.106f, 0.782f, -0.029f)) * height);
    else if (key.startsWith("fore"))
      m_pivots.append((female ? Vec3(side * 0.132f, 0.646f, -0.035f) : Vec3(side * 0.162f, 0.641f, -0.032f)) * height);
    else
      m_pivots.append(Vec3());
  }
  int cursor = 0;
  m_armBlends.reserve(m_spans.size());
  for (quint8 size : m_spans) {
    bool arm = false;
    if (size > 1) {
      for (int j = cursor; j < cursor + size; ++j) {
        if (!(m_bind[j].w > 0)) continue;
        const QString &name = names[m_bones[j]];
        if (name.startsWith("upper") || name.startsWith("fore")) arm = true;
      }
    }
    m_armBlends.append(arm);
    cursor += size;
  }
  // Local palm and body binds in one rest space, so a wrist can blend
  // between two rigid rotations.
  cursor = 0;
  m_armRest.reserve(m_spans.size());
  for (quint8 size : m_spans) {
    Vec3 point;
    for (int k = 0; k < size; ++k, ++cursor) {
      const Vec4 b = m_bind[cursor];
      const int index = m_bones[cursor];
      point += m_restFrames[index].act(b.xyz()) + m_restOrigins[index] * b.w;
    }
    m_armRest.append(point);
  }
  m_rigid = QList<Rigid>(count);
  const QStringList propJoints = asset.strings("propJoints");
  if (!propJoints.isEmpty()) {
    if (!asset.header.contains("prop") || propJoints.size() > 2) throw AssetError("bad propJoints");
    for (const QString &n : propJoints) {
      const int index = int(names.indexOf(n));
      if (index < 0 || m_propIndices.contains(index)) throw AssetError("bad propJoints");
      m_propIndices.append(index);
    }
  }
  m_parts = asset.floatRows("parts");
  int moving = 0;
  for (const auto &part : m_parts) {
    if (part.size() != 4 && part.size() != 10) throw AssetError("bad part");
    if (part.size() == 4) ++moving;
  }
  m_endpoints = QList<Vec3>(moving * 2);
  m_places = QList<float>(7 * asset.strings("rigid").size());

  for (quint16 w : map16) weld.append(w);

  // A clip stores only the highlighted triangle numbers: put the rest of the
  // body first, then the muscle groups in order.
  const QList<quint16> source = rig.array<quint16>("indices");
  const QList<quint16> faces = asset.array<quint16>("faces");
  QSet<int> used;
  for (quint16 f : faces) used.insert(f);
  counts = asset.counts;
  colors = asset.colors;
  qsizetype total = 0, muscles = 0;
  for (int i = 0; i < counts.size(); ++i) {
    total += counts[i];
    if (i) muscles += counts[i];
  }
  const qsizetype triangleCount = source.size() / 3;
  if (total != source.size() || muscles != faces.size() * 3 || used.size() != faces.size())
    throw AssetError("bad faces");
  indices.reserve(source.size());
  auto addTriangle = [&](qsizetype t) {
    if (t >= triangleCount) throw AssetError("bad face");
    indices.append(source[3 * t]);
    indices.append(source[3 * t + 1]);
    indices.append(source[3 * t + 2]);
  };
  for (qsizetype t = 0; t < triangleCount; ++t)
    if (!used.contains(int(t))) addTriangle(t);
  for (quint16 f : faces) addTriangle(f);
  for (quint16 i : indices)
    if (i >= weld.size()) throw AssetError("bad index");

  const QList<quint16> uv16 = rig.array<quint16>("uv");
  if (uv16.size() != weld.size() * 2) throw AssetError("bad uv");
  uv.reserve(uv16.size());
  for (qsizetype i = 0; i < weld.size(); ++i) {
    uv.append(float(uv16[2 * i]) / 65535.0f);
    uv.append(1.0f - float(uv16[2 * i + 1]) / 65535.0f);
  }
  triangles.reserve(indices.size());
  for (quint16 i : indices) triangles.append(weld[i]);

  m_overheadSwitch = asset.string("overheadSwitch");
  depth = asset.array<float>("depth");
  const int frames = frameCount();
  fps = asset.header.value("fps").toInt();
  for (const auto &row : asset.header.value("steps").toArray()) {
    QList<int> phase;
    for (const auto &v : row.toArray()) phase.append(v.toInt());
    steps.append(phase);
  }
  const QJsonObject keys = asset.header.value("paths").toObject();
  if (fps <= 0 || steps.isEmpty() || steps[0].isEmpty() || !keys.contains("good")) throw AssetError("bad clip");
  for (const auto &phase : steps)
    for (int f : phase)
      if (f < 0 || f >= frames) throw AssetError("bad steps");
  for (float d : depth)
    if (!(d >= 0 && d <= 1)) throw AssetError("bad depth");
  const QJsonObject timings = asset.header.value("timings").toObject();
  for (auto it = timings.begin(); it != timings.end(); ++it) {
    QList<float> track = asset.array<float>(it.value().toString());
    if (track.size() != frames) throw AssetError("bad timing");
    m_timings.insert(it.key(), track);
  }
  m_primary = readPath(asset, keys.value("good").toString(), count);
  for (auto it = keys.begin(); it != keys.end(); ++it)
    if (it.key() != "good") m_paths.insert(it.key(), readPath(asset, it.value().toString(), count));
  for (const QString &key : asset.strings("offsets")) {
    QList<Joint> offset = asset.array<Joint>(key);
    if (offset.size() != count) throw AssetError("bad offset");
    QList<Joint> samples(count, Joint{});
    const QString ramp = key + "Ramp";
    if (asset.has(ramp)) {
      QList<Joint> intermediate = asset.array<Joint>(ramp);
      if (intermediate.size() % count) throw AssetError("bad ramp");
      samples.append(intermediate);
    }
    samples.append(offset);
    m_offsets.insert(key, samples);
  }
  m_joints = m_primary.samples.mid(0, count);
  m_points = QList<Vec3>(m_spans.size());
  m_normals = QList<Vec3>(m_spans.size());
  for (const QString &key : asset.layoutKeys()) {
    if (!(key.endsWith('L') || key.endsWith('R'))) continue;
    QList<quint16> ids = asset.array<quint16>(key);
    for (quint16 id : ids)
      if (id >= m_spans.size()) throw AssetError("bad patch");
    m_patches.insert(key, ids);
  }
}

float ExerciseClip::sampleDepth(const QString &mode, int frame, const FormWeights &weights) const {
  auto it = m_timings.constFind(mode);
  const float value = (it != m_timings.cend() ? *it : depth)[frame];
  if (m_overheadSwitch.isEmpty()) return value;
  float amount = 0;
  for (const auto &[k, w] : weights)
    if (k == m_overheadSwitch) amount = w;
  if (!(amount > 0 && amount < 1)) return value;
  const float t = std::min(1.0f, std::min(amount, 1 - amount) / 0.29f);
  return value * (1 - t * t * (3 - 2 * t));
}

Vec3 ExerciseClip::pose(int frame, const FormWeights &weights) {
  const int n = int(m_joints.size());
  for (Joint &j : m_joints) j = Joint{};
  Vec3 position;
  for (Vec3 &e : m_endpoints) e = Vec3();
  for (float &p : m_places) p = 0;
  float total = 0;
  for (const auto &[mode, weight] : weights) {
    if (!(weight > 0)) continue;
    const auto found = m_paths.constFind(mode);
    const Path &path = found != m_paths.cend() ? *found : m_primary;
    const float t = sampleDepth(mode, frame, weights) * float(path.poses() - 1);
    const int index = std::min(int(t), path.poses() - 2);
    const float delta = t - float(index);
    const Vec3 start = path.positions[index];
    position += (start + (path.positions[index + 1] - start) * delta) * weight;
    for (int i = 0; i < n; ++i) {
      const qsizetype k = qsizetype(n) * index + i;
      const Vec3 pivot = m_pivots[i];
      if (pivot != Vec3() || m_handBones.contains(i) || m_propIndices.contains(i)) {
        const Joint sample = Joint::interpolate(path.samples[k], path.samples[k + n], delta, pivot);
        m_joints[i] = total == 0 ? sample : Joint::interpolate(m_joints[i], sample, weight / (total + weight), pivot);
      } else {
        m_joints[i].accumulate(path.samples[k], path.samples[k + n], delta, weight);
      }
    }
    total += weight;
    const qsizetype ends = m_endpoints.size();
    for (qsizetype i = 0; i < ends; ++i) {
      const qsizetype k = ends * index + i;
      const Vec3 a = path.endpoints[k], b = path.endpoints[k + ends];
      m_endpoints[i] += (a + (b - a) * delta) * weight;
    }
    const qsizetype places = m_places.size();
    for (qsizetype i = 0; i < places; ++i) {
      const qsizetype k = places * index + i;
      m_places[i] += (path.places[k] + (path.places[k + places] - path.places[k]) * delta) * weight;
    }
    const auto ramp = m_offsets.constFind(mode);
    if (ramp != m_offsets.cend()) {
      const int segments = int(ramp->size() / n) - 1;
      const float progress = weight * float(segments);
      const int segment = std::min(int(progress), segments - 1);
      for (int i = 0; i < n; ++i) {
        const qsizetype k = qsizetype(n) * segment + i;
        // The ramp already holds the offset at this weight.
        m_joints[i].accumulate((*ramp)[k], (*ramp)[k + n], progress - float(segment), 1);
      }
    }
  }
  for (int j = 0; j < n; ++j) m_rigid[j] = Rigid(m_joints[j], m_restOrigins[j], m_restFrames[j]);
  qsizetype cursor = 0;
  for (qsizetype i = 0; i < m_spans.size(); ++i) {
    const qsizetype end = cursor + m_spans[i];
    if (m_armBlends[i]) {
      Rigid blend;
      for (; cursor < end; ++cursor) blend.add(m_rigid[m_bones[cursor]], m_bind[cursor].w);
      m_points[i] = blend.transform(m_armRest[i]);
      continue;
    }
    Vec3 p;
    for (; cursor < end; ++cursor) p += m_joints[m_bones[cursor]].apply(m_bind[cursor]);
    m_points[i] = p;
  }
  for (Vec3 &v : m_normals) v = Vec3();
  for (qsizetype i = 0; i + 2 < triangles.size(); i += 3) {
    const int a = triangles[i], b = triangles[i + 1], c = triangles[i + 2];
    const Vec3 normal = cross(m_points[b] - m_points[a], m_points[c] - m_points[a]);
    m_normals[a] += normal;
    m_normals[b] += normal;
    m_normals[c] += normal;
  }
  for (Vec3 &v : m_normals)
    if (lengthSquared(v) > 0) v = normalize(v);
  return position;
}

bool ExerciseClip::isIntact() const {
  for (const Vec3 &p : m_points)
    if (!(lengthSquared(p) < 100)) return false;
  for (const Vec3 &p : m_endpoints)
    if (!(lengthSquared(p) < 100)) return false;
  for (float p : m_places)
    if (!(std::fabs(p) < 6)) return false;
  return true;
}

// Distances travel along the skin, so a wrist touching the chest cannot
// tint the chest.
QList<float> ExerciseClip::guideWeights(const QString &region, float radius) const {
  const qsizetype count = m_points.size();
  QList<float> dist(count, std::numeric_limits<float>::infinity());
  QList<int> frontier;
  for (const QString &side : {QStringLiteral("L"), QStringLiteral("R")})
    for (quint16 id : m_patches.value(region + side)) frontier.append(id);
  if (frontier.isEmpty() || !(radius > 0)) return {};
  for (int i : frontier) dist[i] = 0;
  QList<QList<int>> edges(count);
  for (qsizetype i = 0; i + 2 < triangles.size(); i += 3) {
    const int a = triangles[i], b = triangles[i + 1], c = triangles[i + 2];
    edges[a].append(b);
    edges[b].append(c);
    edges[c].append(a);
  }
  while (!frontier.isEmpty()) {
    QList<int> next;
    for (int a : frontier) {
      for (int b : edges[a]) {
        const float d = dist[a] + distance(m_points[a], m_points[b]);
        if (d < radius && d < dist[b]) {
          dist[b] = d;
          next.append(b);
        }
      }
    }
    frontier = next;
  }
  QList<float> weights(count);
  for (qsizetype i = 0; i < count; ++i) weights[i] = std::max(0.0f, 1 - dist[i] / radius);
  return weights;
}

// Average incident faces, then diffuse across mesh edges only. The inverse of
// the guide ramp at the plateau keeps smaller shares at their opacity.
QList<float> ExerciseClip::muscleWeights(const QList<float> &opacity, int selected) const {
  const qsizetype count = m_points.size();
  QList<float> weights(count, 0), degree(count, 0);
  qsizetype start = 0;
  for (int group = 0; group < counts.size(); ++group) {
    const int size = counts[group];
    const bool visible = group > 0 && (selected == 0 || group == selected);
    const float alpha = visible && group - 1 < opacity.size() ? opacity[group - 1] : 0;
    const float t = std::min(1.0f, std::max(0.0f, alpha / 0.8f));
    const float level = t == 0 ? 0 : 0.5f - std::sin(std::asin(1 - 2 * t) / 3);
    for (qsizetype i = start; i < start + size; ++i) {
      weights[triangles[i]] += level;
      degree[triangles[i]] += 1;
    }
    start += size;
  }
  for (qsizetype i = 0; i < count; ++i) {
    degree[i] = 1 / std::max(1.0f, degree[i]);
    weights[i] *= degree[i];
  }
  QList<float> next(count, 0);
  for (int pass = 0; pass < 6; ++pass) {
    for (qsizetype i = 0; i + 2 < triangles.size(); i += 3) {
      const int a = triangles[i], b = triangles[i + 1], c = triangles[i + 2];
      const float sum = (weights[a] + weights[b] + weights[c]) / 3;
      next[a] += sum;
      next[b] += sum;
      next[c] += sum;
    }
    for (qsizetype i = 0; i < count; ++i) {
      weights[i] = next[i] * degree[i];
      next[i] = 0;
    }
  }
  return weights;
}

int ExerciseClip::hit(Vec3 origin, Vec3 direction) const {
  float best = std::numeric_limits<float>::infinity();
  int group = 0;
  qsizetype start = 0;
  for (int index = 0; index < counts.size(); ++index) {
    for (qsizetype i = start; i < start + counts[index]; i += 3) {
      const Vec3 a = m_points[triangles[i]];
      const Vec3 ab = m_points[triangles[i + 1]] - a, ac = m_points[triangles[i + 2]] - a;
      const Vec3 p = cross(direction, ac);
      const float det = dot(ab, p);
      if (std::fabs(det) < 1e-10f) continue;
      const Vec3 s = origin - a;
      const float u = dot(s, p) / det;
      if (u < 0 || u > 1) continue;
      const Vec3 q = cross(s, ab);
      const float v = dot(direction, q) / det;
      if (v < 0 || u + v > 1) continue;
      const float d = dot(ac, q) / det;
      if (d > 0 && d < best) {
        best = d;
        group = index;
      }
    }
    start += counts[index];
  }
  return group;
}

void ExerciseClip::propTransform(int index, Vec3 &position, Quat &rotation) const {
  const Joint &joint = m_joints[index];
  // Remove the scale and shear of a linear blend between hand rotations.
  const Vec3 x(joint.x.x, joint.y.x, joint.z.x);
  const Vec3 y(joint.x.y, joint.y.y, joint.z.y);
  const Vec3 z = cross(x, y);
  position = Vec3(joint.x.w, joint.y.w, joint.z.w);
  rotation = Quat();
  if (lengthSquared(x) > 1e-8f && lengthSquared(z) > 1e-8f) {
    const Vec3 axis = normalize(x), normal = normalize(z);
    rotation = Quat::fromMatrix(Mat3::columns(axis, cross(normal, axis), normal)).normalized();
  }
}

void ExerciseClip::machineTransform(int index, Vec3 &position, Quat &rotation) const {
  const float *v = m_places.constData() + 7 * index;
  position = Vec3(v[0], v[1], v[2]);
  rotation = Quat(Vec3(v[3], v[4], v[5]), v[6]).normalized();
}
