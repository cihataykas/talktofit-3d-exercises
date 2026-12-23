import Foundation

public enum ExerciseSex: String, CaseIterable, Sendable { case male, female }

/// One entry of `catalog.json`.
public struct Exercise: Decodable, Identifiable, Hashable, Sendable {
  public struct Muscle: Decodable, Hashable, Sendable {
    public let name: String
    /// The hardest working muscle has 1.
    public let share: Float
  }
  public struct Mistake: Decodable, Identifiable, Hashable, Sendable {
    public let id: String
    public let region: String
    public let label: String
  }

  public let id: String
  public let name: String
  public let frames: Int
  public let fps: Int
  public let muscles: [Muscle]
  public let mistakes: [Mistake]
}

/// The `data` folder of this repository, or a copy with only the exercises you need.
public struct ExerciseLibrary: Sendable {
  public let folder: URL

  public init(folder: URL) {
    self.folder = folder
  }

  public func exercises() throws -> [Exercise] {
    try JSONDecoder().decode([Exercise].self, from: Data(contentsOf: folder.appending(path: "catalog.json")))
  }

  func skin(_ sex: ExerciseSex) -> URL {
    folder.appending(path: "skins/\(sex.rawValue).jpg")
  }

  func assets(for model: String) throws -> (clip: ExerciseAsset, rig: ExerciseAsset, fixed: ExerciseAsset?, moving: ExerciseAsset?) {
    let file = folder.appending(path: "clips/\(model).bin")
    let clip = try ExerciseAsset(clip: Data(contentsOf: file, options: .mappedIfSafe))
    guard let name = clip.header.rig else { throw ExerciseAsset.Failure.invalidAsset }
    let rig = try ExerciseAsset(shared: folder.appending(path: "rigs/\(name)"))
    try rig.verifyRig(clip.header.rigHash)
    let equipment = folder.appending(path: "equipment")
    return (clip, rig,
            try clip.header.stationary.map { try ExerciseAsset(shared: equipment.appending(path: $0)) },
            try clip.header.prop.map { try ExerciseAsset(shared: equipment.appending(path: $0)) })
  }
}
