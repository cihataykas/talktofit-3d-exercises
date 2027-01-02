// The body of one clip and how it moves. A port of ExerciseClip and
// ExerciseSurface in swift/Sources/ExercisePlayer/ExerciseMesh.swift.
#pragma once

#include "exerciseasset.h"

#include <QHash>
#include <QList>
#include <QPair>
#include <QSet>
#include <QString>

// Three rows that transform a preweighted homogeneous rest point.
struct Joint {
  Vec4 x, y, z;
  Quat rotation() const;
  Vec3 apply(Vec4 p) const { return {dot(x, p), dot(y, p), dot(z, p)}; }
  // Blend around the joint centre: a plain lerp of two rotations shrinks a limb.
  static Joint interpolate(const Joint &a, const Joint &b, float t, Vec3 pivot);
  void accumulate(const Joint &a, const Joint &b, float fraction, float weight) {
    x += (a.x + (b.x - a.x) * fraction) * weight;
    y += (a.y + (b.y - a.y) * fraction) * weight;
    z += (a.z + (b.z - a.z) * fraction) * weight;
  }
};
static_assert(sizeof(Joint) == 48);

/// Form name and its weight, e.g. {"good", 1}.
using FormWeights = QList<QPair<QString, float>>;

/// A patch of the skin drawn over the body: which welded vertices, how strong.
struct SurfaceData {
  QList<int> ids;          // welded skin vertex per overlay vertex
  QList<float> strength;   // 0...1 per overlay vertex
  QList<quint16> indices;  // triangles of the overlay
  bool isEmpty() const { return indices.isEmpty(); }
  /// Keep the faces that touch a vertex with weight > 0.
  static SurfaceData build(const QList<float> &weights, const QList<int> &triangles);
};

class ExerciseClip {
public:
  ExerciseClip(const ExerciseAsset &clip, const ExerciseAsset &rig);

  // The drawn body: grouped triangles (rest of body first, then one group per muscle).
  QList<quint16> indices;
  QList<int> counts, colors;
  QList<float> uv;         // two per drawn vertex, v from the bottom
  QList<int> weld;         // drawn vertex -> welded skin vertex
  QList<int> triangles;    // the indices, as welded skin vertices

  int fps = 30;
  QList<QList<int>> steps;
  QList<float> depth;
  int frameCount() const { return int(depth.size()); }
  bool acceleratesTempo() const { return !m_timings.contains("tempo") && m_paths.contains("tempo"); }

  /// Skins the body for one frame of the blended forms. Returns the bar position.
  Vec3 pose(int frame, const FormWeights &weights);
  const QList<Vec3> &points() const { return m_points; }
  const QList<Vec3> &normals() const { return m_normals; }
  bool isIntact() const;

  /// Seeds of a region (`knees`, `feet`…) spread over the skin up to `radius`.
  QList<float> guideWeights(const QString &region, float radius) const;
  /// Per-vertex strength of the muscle paint; `selected` 0 is all muscles.
  QList<float> muscleWeights(const QList<float> &opacity, int selected) const;
  /// The muscle group under a ray, 0 for the rest of the body.
  int hit(Vec3 origin, Vec3 direction) const;

  // Equipment, after `pose`.
  const QList<int> &propIndices() const { return m_propIndices; }
  /// [shape, width, depth, colour] moving, or with both ends fixed.
  const QList<QList<float>> &parts() const { return m_parts; }
  /// Both ends of every moving part.
  const QList<Vec3> &endpoints() const { return m_endpoints; }
  /// Where the hand holding a prop is, without the scale of a blend.
  void propTransform(int joint, Vec3 &position, Quat &rotation) const;
  /// Position and turn of a moving machine part.
  void machineTransform(int index, Vec3 &position, Quat &rotation) const;

private:
  struct Path {
    QList<Vec3> positions;
    QList<Joint> samples;
    QList<Vec3> endpoints;
    QList<float> places;
    int poses() const { return int(positions.size()); }
  };
  struct Rigid {
    Vec4 real, dual;
    Rigid() = default;
    Rigid(const Joint &joint, Vec3 origin, Quat frame);
    void add(const Rigid &value, float weight);
    Vec3 transform(Vec3 rest) const;
  };

  Path readPath(const ExerciseAsset &asset, const QString &key, int count) const;
  float sampleDepth(const QString &mode, int frame, const FormWeights &weights) const;

  QList<quint8> m_spans, m_bones;
  QList<Vec4> m_bind;
  QList<Joint> m_joints;
  QList<Vec3> m_pivots, m_restOrigins, m_armRest;
  QList<Quat> m_restFrames;
  QList<bool> m_armBlends;
  QSet<int> m_handBones;
  QList<int> m_propIndices;
  QList<Rigid> m_rigid;
  QList<QList<float>> m_parts;
  QList<Vec3> m_endpoints;
  QList<float> m_places;
  Path m_primary;
  QHash<QString, Path> m_paths;
  QHash<QString, QList<Joint>> m_offsets;
  QHash<QString, QList<float>> m_timings;
  QString m_overheadSwitch;
  QHash<QString, QList<quint16>> m_patches;
  QList<Vec3> m_points, m_normals;
};
