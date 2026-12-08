import Foundation

/// Bounded EDV1 stream supplied by the guest, independent of instrument identity.
struct DeviceDrawingCommand: Equatable {
    let operation: UInt32
    let color: UInt32
    let x: Double, y: Double, width: Double, height: Double, radius: Double
    let text: String

    static func decode(_ data: Data, width: Int, height: Int) -> [Self]? {
        guard data.count >= 16, data.count <= 32768 else { return nil }
        return data.withUnsafeBytes { bytes in
            func u32(_ at: Int) -> UInt32 { UInt32(littleEndian: bytes.loadUnaligned(fromByteOffset: at, as: UInt32.self)) }
            func number(_ at: Int) -> Double { Double(Float(bitPattern: u32(at))) }
            guard u32(0) == 0x31564445, u32(4) == width, u32(8) == height, u32(12) <= 1024 else { return nil }
            var result: [Self] = [], at = 16
            for _ in 0..<Int(u32(12)) {
                guard data.count - at >= 32 else { return nil }
                let operation = u32(at), color = u32(at + 4), length = Int(u32(at + 28))
                let x = number(at + 8), y = number(at + 12), w = number(at + 16), h = number(at + 20), radius = number(at + 24)
                at += 32
                guard (1...4).contains(operation), color <= 65535, length <= 159, length <= data.count - at,
                      operation == 4 || length == 0,
                      [x, y, w, h, radius].allSatisfy({ $0.isFinite && abs($0) <= 4096 }),
                      operation == 2 || (w >= 0 && h >= 0 && radius >= 0) else { return nil }
                let textBytes = bytes[at..<(at + length)]
                guard textBytes.allSatisfy({ (32...126).contains($0) }) else { return nil }
                result.append(Self(operation: operation, color: color, x: x, y: y, width: w, height: h, radius: radius, text: String(decoding: textBytes, as: UTF8.self)))
                at += length
            }
            return at == data.count ? result : nil
        }
    }
}
