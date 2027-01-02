// Reads the files described in docs/FORMAT.md: a clip (TTF1) or a shared
// rig or piece of equipment (<name>.json and <name>.bin).
#pragma once

#include "vmath.h"

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

#include <cstring>
#include <optional>
#include <stdexcept>
#include <type_traits>

struct AssetError : std::runtime_error {
  using std::runtime_error::runtime_error;
};

struct CameraSpec {
  Vec3 center, from;
  float height = 0, width = 0;
  std::optional<float> radius;
};

struct Piece {
  QString name;
  float place[7];
};

class ExerciseAsset;

/// A piece of equipment: a mesh with a colour per group of triangles.
struct EquipmentMesh {
  QList<Vec3> positions, normals;
  QList<quint16> indices;
  QList<int> counts, colors;
  static EquipmentMesh from(const ExerciseAsset &asset);
};

class ExerciseAsset {
public:
  static ExerciseAsset clip(const QString &file);
  /// `file` without extension: reads file.json and file.bin.
  static ExerciseAsset shared(const QString &file);

  void verifyRig(const QString &hash) const;

  bool has(const QString &key) const { return m_layout.contains(key); }
  QStringList layoutKeys() const { return m_layout.keys(); }

  template <class T> QList<T> array(const QString &key) const {
    static_assert(std::is_trivially_copyable_v<T>);
    auto it = m_layout.constFind(key);
    if (it == m_layout.cend()) throw AssetError(("missing array " + key).toStdString());
    const qint64 offset = it->first, size = it->second;
    if (offset < 0 || size < 0 || offset > m_bytes.size() - size || size % qint64(sizeof(T)) != 0)
      throw AssetError(("bad array " + key).toStdString());
    QList<T> out(size / qint64(sizeof(T)));
    if (size) std::memcpy(out.data(), m_bytes.constData() + offset, size_t(size));
    return out;
  }
  QList<Vec3> points(const QString &key) const;

  // Header values.
  QJsonObject header;
  QList<int> counts, colors;
  QString string(const QString &key) const { return header.value(key).toString(); }
  QStringList strings(const QString &key) const;
  std::optional<CameraSpec> camera() const;
  QHash<QString, CameraSpec> guides() const;
  QList<QList<float>> floatRows(const QString &key) const;
  QList<Piece> pieces() const;

private:
  QByteArray m_bytes;
  QHash<QString, QPair<qint64, qint64>> m_layout;
  void readHeader(const QByteArray &json);
};
