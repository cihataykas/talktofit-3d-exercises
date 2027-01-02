#include "exerciseasset.h"

#include <QCryptographicHash>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QtEndian>

static QByteArray readFile(const QString &path) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) throw AssetError(("cannot open " + path).toStdString());
  return f.readAll();
}

static CameraSpec cameraFrom(const QJsonObject &o) {
  auto v3 = [&](const char *key) {
    QJsonArray a = o.value(QLatin1String(key)).toArray();
    if (a.size() != 3) throw AssetError("bad camera");
    return Vec3(float(a[0].toDouble()), float(a[1].toDouble()), float(a[2].toDouble()));
  };
  CameraSpec c;
  c.center = v3("center");
  c.from = v3("from");
  c.height = float(o.value("height").toDouble());
  c.width = float(o.value("width").toDouble());
  if (o.contains("radius")) c.radius = float(o.value("radius").toDouble());
  return c;
}

void ExerciseAsset::readHeader(const QByteArray &json) {
  QJsonParseError error;
  QJsonDocument doc = QJsonDocument::fromJson(json, &error);
  if (!doc.isObject()) throw AssetError("bad header");
  header = doc.object();
  const QJsonObject layout = header.value("layout").toObject();
  for (auto it = layout.begin(); it != layout.end(); ++it) {
    QJsonArray span = it.value().toArray();
    if (span.size() != 2) throw AssetError("bad layout");
    m_layout.insert(it.key(), {qint64(span[0].toDouble()), qint64(span[1].toDouble())});
  }
  for (const auto &v : header.value("counts").toArray()) counts.append(v.toInt());
  for (const auto &v : header.value("colors").toArray()) colors.append(v.toInt());
  if (counts.size() != colors.size()) throw AssetError("counts and colors differ");
}

ExerciseAsset ExerciseAsset::clip(const QString &file) {
  ExerciseAsset asset;
  QByteArray data = readFile(file);
  if (data.size() < 16 || !data.startsWith("TTF1")) throw AssetError("not a clip");
  const qint64 start = qFromLittleEndian<quint32>(data.constData() + 4);
  if (start < 16 || start % 16 != 0 || start >= data.size()) throw AssetError("bad payload offset");
  asset.readHeader(data.mid(8, start - 8));
  asset.m_bytes = data.mid(start);
  if (asset.string("rig").isEmpty() || asset.string("rigHash").isEmpty() || asset.counts.isEmpty())
    throw AssetError("bad clip header");
  QStringList names = {asset.string("rig")};
  for (const char *k : {"prop", "stationary"})
    if (asset.header.contains(k)) names << asset.string(k);
  for (const Piece &p : asset.pieces()) names << p.name;
  names << asset.strings("rigid");
  for (const QString &n : names)
    if (n.isEmpty() || n.contains('/')) throw AssetError("bad asset name");
  for (auto it = asset.m_layout.cbegin(); it != asset.m_layout.cend(); ++it)
    if (it->first < 0 || it->second < 0 || it->first > asset.m_bytes.size() - it->second)
      throw AssetError("layout outside the file");
  for (int c : asset.counts)
    if (c < 0 || c > 2'000'000 || c % 3) throw AssetError("bad counts");
  return asset;
}

ExerciseAsset ExerciseAsset::shared(const QString &file) {
  ExerciseAsset asset;
  asset.readHeader(readFile(file + ".json"));
  asset.m_bytes = readFile(file + ".bin");
  int total = 0;
  for (int c : asset.counts) total += c;
  auto indices = asset.m_layout.value("indices", {-1, -1});
  if (indices.second != qint64(total) * 2) throw AssetError("bad shared asset");
  return asset;
}

void ExerciseAsset::verifyRig(const QString &hash) const {
  QByteArray digest = QCryptographicHash::hash(m_bytes, QCryptographicHash::Sha256).toHex();
  if (QString::fromLatin1(digest) != hash) throw AssetError("rig does not match the clip");
}

QList<Vec3> ExerciseAsset::points(const QString &key) const {
  QList<float> v = array<float>(key);
  if (v.size() % 3) throw AssetError("bad points");
  QList<Vec3> out(v.size() / 3);
  for (qsizetype i = 0; i < out.size(); ++i) out[i] = {v[3 * i], v[3 * i + 1], v[3 * i + 2]};
  return out;
}

QStringList ExerciseAsset::strings(const QString &key) const {
  QStringList out;
  for (const auto &v : header.value(key).toArray()) out << v.toString();
  return out;
}

std::optional<CameraSpec> ExerciseAsset::camera() const {
  if (!header.value("camera").isObject()) return std::nullopt;
  return cameraFrom(header.value("camera").toObject());
}

QHash<QString, CameraSpec> ExerciseAsset::guides() const {
  QHash<QString, CameraSpec> out;
  const QJsonObject g = header.value("guides").toObject();
  for (auto it = g.begin(); it != g.end(); ++it) out.insert(it.key(), cameraFrom(it.value().toObject()));
  return out;
}

QList<QList<float>> ExerciseAsset::floatRows(const QString &key) const {
  QList<QList<float>> out;
  for (const auto &row : header.value(key).toArray()) {
    QList<float> values;
    for (const auto &v : row.toArray()) values << float(v.toDouble());
    out << values;
  }
  return out;
}

QList<Piece> ExerciseAsset::pieces() const {
  QList<Piece> out;
  for (const auto &row : header.value("pieces").toArray()) {
    QJsonArray a = row.toArray();
    if (a.size() != 8) throw AssetError("bad piece");
    Piece p;
    p.name = a[0].toString();
    for (int i = 0; i < 7; ++i) p.place[i] = float(a[i + 1].toDouble());
    out << p;
  }
  return out;
}

EquipmentMesh EquipmentMesh::from(const ExerciseAsset &asset) {
  EquipmentMesh m;
  m.positions = asset.points("positions");
  m.normals = asset.points("normals");
  m.indices = asset.array<quint16>("indices");
  m.counts = asset.counts;
  m.colors = asset.colors;
  if (m.positions.size() != m.normals.size()) throw AssetError("bad equipment");
  for (quint16 i : m.indices)
    if (i >= m.positions.size()) throw AssetError("bad equipment index");
  return m;
}
