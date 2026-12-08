import Foundation
import CoreGraphics

/// A playable region in the coordinate space of its shared touch surface.
struct DeviceContactRegion<ID: Hashable> {
    let id: ID
    let bounds: CGRect
}
