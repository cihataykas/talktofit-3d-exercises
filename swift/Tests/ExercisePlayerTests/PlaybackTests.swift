import RealityKit
import Testing
import UIKit
@testable import ExercisePlayer

private let library = ExerciseLibrary(folder: URL(filePath: #filePath)
  .deletingLastPathComponent().appending(path: "../../../data").standardizedFileURL)

@Suite @MainActor struct PlaybackTests {
  @Test(arguments: ExerciseSex.allCases)
  func playsEveryExerciseAndMistake(_ sex: ExerciseSex) async throws {
    let texture = try await TextureResource(contentsOf: library.skin(sex), options: .init(semantic: .color))
    let exercises = try library.exercises()
    #expect(exercises.count == 680)
    for exercise in exercises {
      let assets = try library.assets(for: "\(exercise.id)-\(sex.rawValue)")
      let clip = try ExerciseClip(assets.clip, rig: assets.rig, shading: texture)
      #expect(clip.depth.count == exercise.frames, "\(exercise.id)")
      #expect(clip.body.counts.count == exercise.muscles.count + 1, "\(exercise.id)")
      for mode in ["good"] + exercise.mistakes.map(\.id) {
        _ = clip.pose(exercise.frames / 2, weights: [mode: 1])
        #expect(clip.isIntact, "\(exercise.id) \(mode)")
      }
    }
  }

  @Test func refusesDamagedClips() {
    #expect(throws: (any Error).self) { try ExerciseAsset(clip: Data("TTF1 but not really a clip".utf8)) }
    #expect(throws: (any Error).self) { try ExerciseAsset(clip: Data()) }
  }
}
