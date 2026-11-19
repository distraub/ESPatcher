import Foundation

/// Same opaque module/state container as the browser; no instrument semantics.
struct DeviceStateFile: Codable, Sendable {
    static let maximumFileBytes = 18_000_000
    var format = "ep-state-2"
    let module: [UInt8]
    let state: [UInt8]

    init(module: Data, state: Data) throws {
        self.module = Array(module)
        self.state = Array(state)
        try validate()
    }

    private func validate() throws {
        guard format == "ep-state-2", !module.isEmpty, module.count <= 4 * 1024 * 1024,
              state.count <= 16_384 else { throw CocoaError(.fileReadCorruptFile) }
    }

    static func decode(_ data: Data) throws -> Self {
        guard data.count <= maximumFileBytes else { throw CocoaError(.fileReadTooLarge) }
        let file = try JSONDecoder().decode(Self.self, from: data)
        try file.validate()
        return file
    }

    func encoded() throws -> Data {
        try validate()
        let data = try JSONEncoder().encode(self)
        guard data.count <= Self.maximumFileBytes else { throw CocoaError(.fileWriteOutOfSpace) }
        return data
    }
}
