#include "exercisegeometry.h"

#include <QPainter>
#include <QRadialGradient>

#include <cmath>

namespace {
struct Vertex {
  float position[3];
  float normal[3];
  float uv[2];
};
static_assert(sizeof(Vertex) == 32);

void describe(QQuick3DGeometry *g) {
  g->setStride(sizeof(Vertex));
  g->setPrimitiveType(QQuick3DGeometry::PrimitiveType::Triangles);
  g->addAttribute(QQuick3DGeometry::Attribute::PositionSemantic, 0, QQuick3DGeometry::Attribute::F32Type);
  g->addAttribute(QQuick3DGeometry::Attribute::NormalSemantic, 12, QQuick3DGeometry::Attribute::F32Type);
  g->addAttribute(QQuick3DGeometry::Attribute::TexCoord0Semantic, 24, QQuick3DGeometry::Attribute::F32Type);
  g->addAttribute(QQuick3DGeometry::Attribute::IndexSemantic, 0, QQuick3DGeometry::Attribute::U16Type);
  g->setBounds(QVector3D(-2, -1, -2), QVector3D(2, 2, 2));
}
}  // namespace

void BodyGeometry::setPlayer(ExercisePlayer *player) {
  if (player == m_player) return;
  if (m_player) disconnect(m_player, nullptr, this, nullptr);
  m_player = player;
  if (player) {
    connect(player, &ExercisePlayer::loaded, this, &BodyGeometry::rebuild);
    connect(player, &ExercisePlayer::posed, this, &BodyGeometry::follow);
  }
  rebuild();
  emit playerChanged();
}

void BodyGeometry::rebuild() {
  clear();
  m_vertices.clear();
  const ExerciseClip *clip = m_player ? m_player->clip() : nullptr;
  if (!clip) {
    update();
    return;
  }
  describe(this);
  setIndexData(QByteArray(reinterpret_cast<const char *>(clip->indices.constData()),
                          clip->indices.size() * qsizetype(sizeof(quint16))));
  m_vertices.resize(clip->weld.size() * qsizetype(sizeof(Vertex)));
  follow();
}

// UVs never change; positions and normals come from the welded skin.
void BodyGeometry::follow() {
  const ExerciseClip *clip = m_player ? m_player->clip() : nullptr;
  if (!clip || m_vertices.isEmpty()) return;
  auto *out = reinterpret_cast<Vertex *>(m_vertices.data());
  const auto &points = clip->points();
  const auto &normals = clip->normals();
  for (qsizetype i = 0; i < clip->weld.size(); ++i) {
    const int j = clip->weld[i];
    const Vec3 p = points[j], n = normals[j];
    out[i] = {{p.x, p.y, p.z}, {n.x, n.y, n.z}, {clip->uv[2 * i], clip->uv[2 * i + 1]}};
  }
  setVertexData(m_vertices);
  update();
}

void OverlayGeometry::setPlayer(ExercisePlayer *player) {
  if (player == m_player) return;
  if (m_player) disconnect(m_player, nullptr, this, nullptr);
  m_player = player;
  if (player) {
    connect(player, &ExercisePlayer::loaded, this, &OverlayGeometry::rebuild);
    connect(player, &ExercisePlayer::guideChanged, this, &OverlayGeometry::rebuild);
    connect(player, &ExercisePlayer::muscleSurfaceChanged, this, &OverlayGeometry::rebuild);
    connect(player, &ExercisePlayer::posed, this, &OverlayGeometry::follow);
  }
  rebuild();
  emit playerChanged();
}

void OverlayGeometry::setKind(Kind kind) {
  if (kind == m_kind) return;
  m_kind = kind;
  rebuild();
  emit playerChanged();
}

const SurfaceData &OverlayGeometry::surface() const {
  return m_kind == Muscles ? m_player->muscleSurface() : m_player->guideSurface();
}

void OverlayGeometry::rebuild() {
  clear();
  m_vertices.clear();
  if (!m_player || !m_player->clip() || surface().isEmpty()) {
    update();
    return;
  }
  const SurfaceData &s = surface();
  describe(this);
  setIndexData(QByteArray(reinterpret_cast<const char *>(s.indices.constData()), s.indices.size() * qsizetype(sizeof(quint16))));
  m_vertices.resize(s.ids.size() * qsizetype(sizeof(Vertex)));
  follow();
}

// The overlay lies 1.2 mm above the skin. Its opacity is looked up in the
// fade texture with u, as in the Swift player.
void OverlayGeometry::follow() {
  if (!m_player || !m_player->clip() || m_vertices.isEmpty()) return;
  const SurfaceData &s = surface();
  if (m_vertices.size() != s.ids.size() * qsizetype(sizeof(Vertex))) return;
  const auto &points = m_player->clip()->points();
  const auto &normals = m_player->clip()->normals();
  const float pulse = m_player->pulse();
  auto *out = reinterpret_cast<Vertex *>(m_vertices.data());
  for (qsizetype i = 0; i < s.ids.size(); ++i) {
    const int id = s.ids[i];
    const Vec3 n = normals[id];
    const Vec3 p = points[id] + n * 0.0012f;
    const float alpha = m_kind == Guide ? std::min(0.97f, 0.02f + s.strength[i] * (0.82f + 0.42f * pulse))
                                        : (5.5f + 114 * s.strength[i]) / 128;
    out[i] = {{p.x, p.y, p.z}, {n.x, n.y, n.z}, {alpha, 0.5f}};
  }
  setVertexData(m_vertices);
  update();
}

void StudioTexture::setPlayer(ExercisePlayer *player) {
  if (player == m_player) return;
  if (m_player) disconnect(m_player, nullptr, this, nullptr);
  m_player = player;
  if (player) {
    connect(player, &ExercisePlayer::loaded, this, &StudioTexture::paint);
    connect(player, &ExercisePlayer::themeChanged, this, &StudioTexture::paint);
  }
  paint();
  emit playerChanged();
}

void StudioTexture::setKind(Kind kind) {
  if (kind == m_kind) return;
  m_kind = kind;
  paint();
  emit playerChanged();
}

void StudioTexture::paint() {
  setFormat(Format::RGBA8);
  setHasTransparency(true);
  if (m_kind == Fade) {
    // A single alpha ramp softens the edge of every overlay.
    const int w = 128, h = 4;
    QByteArray data(w * h * 4, 0);
    for (int x = 0; x < w; ++x) {
      const float t = std::max(0.0f, std::min(1.0f, (x - 5) / 114.0f));
      const auto a = char(std::lround(255 * t * t * (3 - 2 * t)));
      for (int y = 0; y < h; ++y) {
        char *p = data.data() + 4 * (y * w + x);
        p[0] = p[1] = p[2] = char(255);
        p[3] = a;
      }
    }
    setSize(QSize(w, h));
    setTextureData(data);
    return;
  }
  if (m_kind == Backdrop) {
    // 512 x 768 like the Swift panel. Row 0 is the top.
    QImage image(512, 768, QImage::Format_RGBA8888);
    const QColor edge = m_player ? m_player->backdropEdge() : QColor(Qt::white);
    image.fill(edge);
    if (m_player) {
      QPainter p(&image);
      p.setRenderHint(QPainter::Antialiasing);
      p.scale(1.24, 1);
      QRadialGradient g(QPointF(256 / 1.24, 368), 365);
      g.setColorAt(0, m_player->backdropHalo());
      g.setColorAt(0.62, m_player->backdropMiddle());
      g.setColorAt(1, edge);
      p.fillRect(QRectF(0, 0, 512 / 1.24, 768), g);
    }
    setHasTransparency(false);
    setSize(image.size());
    setTextureData(QByteArray(reinterpret_cast<const char *>(image.constBits()), image.sizeInBytes()));
    return;
  }
  // Black spots on a 2.5 m square, drawn one over the other.
  const int size = 512;
  QList<float> clear(size * size, 1.0f);
  if (m_player) {
    for (const auto &spot : m_player->shadows()) {
      if (spot.size() != 4) continue;
      const float cx = (spot[0] + 1.25f) * 204.8f, cy = (spot[1] + 1.25f) * 204.8f, r = spot[2] * 204.8f;
      for (int y = std::max(0, int(cy - r)); y < std::min(size, int(cy + r) + 1); ++y)
        for (int x = std::max(0, int(cx - r)); x < std::min(size, int(cx + r) + 1); ++x) {
          const float d = std::hypot(x + 0.5f - cx, y + 0.5f - cy);
          if (d < r) clear[y * size + x] *= 1 - spot[3] * (1 - d / r);
        }
    }
  }
  QByteArray data(size * size * 4, 0);
  for (int i = 0; i < size * size; ++i) data[4 * i + 3] = char(std::lround(255 * (1 - clear[i])));
  setSize(QSize(size, size));
  setTextureData(data);
}

void EquipmentGeometry::setPlayer(ExercisePlayer *player) {
  if (player == m_player) return;
  if (m_player) disconnect(m_player, nullptr, this, nullptr);
  m_player = player;
  if (player) connect(player, &ExercisePlayer::loaded, this, &EquipmentGeometry::rebuild);
  rebuild();
}

void EquipmentGeometry::setName(const QString &name) {
  if (name == m_name) return;
  m_name = name;
  rebuild();
}

void EquipmentGeometry::rebuild() {
  clear();
  m_colors.clear();
  const EquipmentMesh *mesh = m_player ? m_player->equipmentMesh(m_name) : nullptr;
  if (mesh) {
    setStride(24);
    setPrimitiveType(PrimitiveType::Triangles);
    addAttribute(Attribute::PositionSemantic, 0, Attribute::F32Type);
    addAttribute(Attribute::NormalSemantic, 12, Attribute::F32Type);
    addAttribute(Attribute::IndexSemantic, 0, Attribute::U16Type);
    QByteArray vertices(mesh->positions.size() * 24, Qt::Uninitialized);
    auto *out = reinterpret_cast<float *>(vertices.data());
    Vec3 lo(1e9f, 1e9f, 1e9f), hi(-1e9f, -1e9f, -1e9f);
    for (qsizetype i = 0; i < mesh->positions.size(); ++i) {
      const Vec3 p = mesh->positions[i], n = mesh->normals[i];
      out[6 * i] = p.x; out[6 * i + 1] = p.y; out[6 * i + 2] = p.z;
      out[6 * i + 3] = n.x; out[6 * i + 4] = n.y; out[6 * i + 5] = n.z;
      lo = Vec3(std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z));
      hi = Vec3(std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z));
    }
    setVertexData(vertices);
    setIndexData(QByteArray(reinterpret_cast<const char *>(mesh->indices.constData()),
                            mesh->indices.size() * qsizetype(sizeof(quint16))));
    const QVector3D bmin(lo.x, lo.y, lo.z), bmax(hi.x, hi.y, hi.z);
    setBounds(bmin, bmax);
    quint32 offset = 0;
    for (int g = 0; g < mesh->counts.size(); ++g) {
      addSubset(offset, quint32(mesh->counts[g]), bmin, bmax);
      offset += quint32(mesh->counts[g]);
      m_colors.append(QColor::fromRgb(mesh->colors[g]));
    }
  }
  update();
  emit changed();
}

RoundedBoxGeometry::RoundedBoxGeometry() { rebuild(); }

void RoundedBoxGeometry::setRadius(float r) {
  if (r == m_radius) return;
  m_radius = r;
  rebuild();
  emit radiusChanged();
}

// A grid on each face, denser near the edges, pushed out to a box with
// round edges of radius r.
void RoundedBoxGeometry::rebuild() {
  clear();
  const float r = std::clamp(m_radius, 0.0f, 0.5f);
  const int band = 4;
  QList<float> coords;
  for (int k = 0; k <= band; ++k) coords.append(-0.5f + r - r * std::cos(k * 1.5707963f / band));
  for (int k = band; k >= 0; --k) coords.append(0.5f - r + r * std::cos(k * 1.5707963f / band));
  const int n = int(coords.size());
  QByteArray vertices;
  QByteArray indices;
  auto push = [&](const Vertex &v) { vertices.append(reinterpret_cast<const char *>(&v), sizeof(v)); };
  const Vec3 axes[6][3] = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {{-1, 0, 0}, {0, 1, 0}, {0, 0, -1}},
                           {{0, 1, 0}, {0, 0, 1}, {1, 0, 0}},  {{0, -1, 0}, {0, 0, 1}, {-1, 0, 0}},
                           {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},  {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}}};
  quint32 base = 0;
  for (const auto &face : axes) {
    const Vec3 normal = face[0], u = face[1], v = face[2];
    for (int j = 0; j < n; ++j)
      for (int i = 0; i < n; ++i) {
        const Vec3 p = normal * 0.5f + u * coords[i] + v * coords[j];
        const Vec3 inner(std::clamp(p.x, -0.5f + r, 0.5f - r), std::clamp(p.y, -0.5f + r, 0.5f - r),
                         std::clamp(p.z, -0.5f + r, 0.5f - r));
        const Vec3 d = p - inner;
        const Vec3 nrm = lengthSquared(d) > 1e-12f ? normalize(d) : normal;
        const Vec3 q = r > 0 ? inner + nrm * r : p;
        push({{q.x, q.y, q.z}, {nrm.x, nrm.y, nrm.z}, {float(i) / (n - 1), float(j) / (n - 1)}});
      }
    for (int j = 0; j + 1 < n; ++j)
      for (int i = 0; i + 1 < n; ++i) {
        const quint32 a = base + j * n + i, b = a + 1, c = a + n, d = c + 1;
        for (quint32 idx : {a, b, d, a, d, c}) indices.append(reinterpret_cast<const char *>(&idx), 4);
      }
    base += n * n;
  }
  setStride(sizeof(Vertex));
  setPrimitiveType(PrimitiveType::Triangles);
  addAttribute(Attribute::PositionSemantic, 0, Attribute::F32Type);
  addAttribute(Attribute::NormalSemantic, 12, Attribute::F32Type);
  addAttribute(Attribute::TexCoord0Semantic, 24, Attribute::F32Type);
  addAttribute(Attribute::IndexSemantic, 0, Attribute::U32Type);
  setVertexData(vertices);
  setIndexData(indices);
  setBounds(QVector3D(-0.5f, -0.5f, -0.5f), QVector3D(0.5f, 0.5f, 0.5f));
  update();
}
