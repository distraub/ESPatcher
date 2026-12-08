import SwiftUI
import Observation

@MainActor @Observable
final class DeviceDisplayModel {
    var image: CGImage?
    var drawing: [DeviceDrawingCommand]?
    var hasContent: Bool { drawing != nil || image != nil }
    @ObservationIgnored private var lastDrawing = Data()
    @ObservationIgnored private var lastPixels = Data()
    var width = 240
    var height = 135
    var profileName: String { width == 320 ? "Sector ES-1" : "Cardputer ADV" }
    var aspectRatio: Double { Double(width) / Double(height) }
    func update(_ data: Data, width: Int, height: Int, drawing vector: Data = Data()) {
        guard [(240,135),(320,240)].contains(where: { $0.0 == width && $0.1 == height }), data.count == width * height * 2 else { return }
        if self.width != width { self.width = width }
        if self.height != height { self.height = height }
        if !vector.isEmpty {
            if lastDrawing == vector, drawing != nil { return }
            if let commands = DeviceDrawingCommand.decode(vector, width: width, height: height) {
                lastDrawing = vector; drawing = commands; image = nil; return
            }
        }
        if drawing != nil { drawing = nil }
        lastDrawing = Data()
        if lastPixels == data, image != nil { return }
        lastPixels = data
        var rgba = [UInt8](repeating: 255, count: width * height * 4)
        data.withUnsafeBytes { raw in
            let bytes = raw.bindMemory(to: UInt8.self)
            for i in 0..<(width * height) {
                let p = UInt16(bytes[i * 2]) | UInt16(bytes[i * 2 + 1]) << 8
                rgba[i * 4] = UInt8((p >> 11) * 255 / 31)
                rgba[i * 4 + 1] = UInt8(((p >> 5) & 63) * 255 / 63)
                rgba[i * 4 + 2] = UInt8((p & 31) * 255 / 31)
            }
        }
        guard let provider = CGDataProvider(data: Data(rgba) as CFData) else { return }
        image = CGImage(width: width, height: height, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: width * 4, space: CGColorSpaceCreateDeviceRGB(), bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.last.rawValue), provider: provider, decode: nil, shouldInterpolate: false, intent: .defaultIntent)
    }
}
