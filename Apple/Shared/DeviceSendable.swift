import Foundation

// Narrow bridge methods serialize producer calls; render state never crosses to Swift.
extension EPDeviceAudioUnit: @unchecked Sendable {}
