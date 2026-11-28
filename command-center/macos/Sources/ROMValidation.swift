import Foundation
import CryptoKit

enum ROMValidation {
    static func sha1(_ url: URL) throws -> String {
        let file = try FileHandle(forReadingFrom: url)
        defer { try? file.close() }
        var digest = Insecure.SHA1()
        while let data = try file.read(upToCount: 1024 * 1024), !data.isEmpty { digest.update(data: data) }
        return digest.finalize().map { String(format: "%02x", $0) }.joined()
    }
    static func expectedHash(workspace: URL, game: Game) throws -> String {
        let path = workspace.appendingPathComponent("profile/\(game.folder)/profile.json")
        let json = try JSONSerialization.jsonObject(with: Data(contentsOf: path))
        guard let profile = json as? [String: Any], profile["id"] as? String == game.id,
              let hash = profile["sha1"] as? String, hash.range(of: "^[a-fA-F0-9]{40}$", options: .regularExpression) != nil else {
            throw NSError(domain: "RetroCanvas", code: 1, userInfo: [NSLocalizedDescriptionKey: "The selected game's profile has no valid SHA-1 hash."])
        }
        return hash.lowercased()
    }
}
