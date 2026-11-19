import SwiftUI
import UniformTypeIdentifiers

struct DeviceStateDocument: FileDocument {
    static var stateType: UTType { UTType(filenameExtension: "epstate") ?? .data }
    static var readableContentTypes: [UTType] { [stateType] }
    var data: Data

    init(data: Data = Data()) { self.data = data }

    init(configuration: ReadConfiguration) throws {
        guard let data = configuration.file.regularFileContents else { throw CocoaError(.fileReadCorruptFile) }
        _ = try DeviceStateFile.decode(data)
        self.data = data
    }

    func fileWrapper(configuration: WriteConfiguration) throws -> FileWrapper {
        FileWrapper(regularFileWithContents: data)
    }
}
