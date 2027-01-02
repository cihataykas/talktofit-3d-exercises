// What the QML scene draws for an ExercisePlayer: the skinned body, the
// muscle and guide overlays, and the textures the Swift player paints with
// UIKit (Studio.swift, ExercisePlayerView.floorShadow).
#pragma once

#include "exerciseplayer.h"

#include <QImage>
#include <QPointer>
#include <QtQuick3D/QQuick3DGeometry>
#include <QtQuick3D/QQuick3DTextureData>

class BodyGeometry : public QQuick3DGeometry {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(ExercisePlayer *player READ player WRITE setPlayer NOTIFY playerChanged)
public:
  ExercisePlayer *player() const { return m_player; }
  void setPlayer(ExercisePlayer *player);
signals:
  void playerChanged();
private:
  void rebuild();
  void follow();
  QPointer<ExercisePlayer> m_player;
  QByteArray m_vertices;
};

/// The paint over the working muscles, or the mark of a mistake.
class OverlayGeometry : public QQuick3DGeometry {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(ExercisePlayer *player READ player WRITE setPlayer NOTIFY playerChanged)
  Q_PROPERTY(Kind kind READ kind WRITE setKind NOTIFY playerChanged)
public:
  enum Kind { Muscles, Guide };
  Q_ENUM(Kind)
  ExercisePlayer *player() const { return m_player; }
  void setPlayer(ExercisePlayer *player);
  Kind kind() const { return m_kind; }
  void setKind(Kind kind);
signals:
  void playerChanged();
private:
  const SurfaceData &surface() const;
  void rebuild();
  void follow();
  QPointer<ExercisePlayer> m_player;
  Kind m_kind = Muscles;
  QByteArray m_vertices;
};

/// One piece of equipment by name, with one subset per colour.
class EquipmentGeometry : public QQuick3DGeometry {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(ExercisePlayer *player READ player WRITE setPlayer NOTIFY changed)
  Q_PROPERTY(QString name READ name WRITE setName NOTIFY changed)
  /// The colour of each subset, for the materials of the model.
  Q_PROPERTY(QVariantList colors READ colors NOTIFY changed)
public:
  ExercisePlayer *player() const { return m_player; }
  void setPlayer(ExercisePlayer *player);
  QString name() const { return m_name; }
  void setName(const QString &name);
  QVariantList colors() const { return m_colors; }
signals:
  void changed();
private:
  void rebuild();
  QPointer<ExercisePlayer> m_player;
  QString m_name;
  QVariantList m_colors;
};

/// A box of size 1 with rounded edges, like RealityKit's generateBox(size:cornerRadius:).
class RoundedBoxGeometry : public QQuick3DGeometry {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(float radius READ radius WRITE setRadius NOTIFY radiusChanged)
public:
  RoundedBoxGeometry();
  float radius() const { return m_radius; }
  void setRadius(float r);
signals:
  void radiusChanged();
private:
  void rebuild();
  float m_radius = 0.06f;
};

class StudioTexture : public QQuick3DTextureData {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(ExercisePlayer *player READ player WRITE setPlayer NOTIFY playerChanged)
  Q_PROPERTY(Kind kind READ kind WRITE setKind NOTIFY playerChanged)
public:
  /// Soft spots on the floor, the alpha ramp the overlays look up, or the
  /// radial backdrop (Studio.backdrop in Swift).
  enum Kind { Shadow, Fade, Backdrop };
  Q_ENUM(Kind)
  ExercisePlayer *player() const { return m_player; }
  void setPlayer(ExercisePlayer *player);
  Kind kind() const { return m_kind; }
  void setKind(Kind kind);
signals:
  void playerChanged();
private:
  void paint();
  QPointer<ExercisePlayer> m_player;
  Kind m_kind = Shadow;
};
