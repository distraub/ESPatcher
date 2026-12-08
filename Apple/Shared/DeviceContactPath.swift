import Foundation
import CoreGraphics

/// Visit every region crossed by a sampled movement, including fast swipes
/// which skip whole pads between UIKit events. Nil releases a finger in a gap.
enum DeviceContactPath {
    static func targets<ID: Hashable>(from start: CGPoint, to end: CGPoint, regions: [DeviceContactRegion<ID>]) -> [ID?] {
        let dx = end.x - start.x, dy = end.y - start.y
        guard dx != 0 || dy != 0 else {
            return [regions.first { $0.bounds.contains(end) }?.id]
        }
        var hits: [(id: ID, enter: CGFloat, leave: CGFloat)] = []
        for region in regions {
            var enter: CGFloat = 0, leave: CGFloat = 1
            var intersects = true
            for (origin, delta, low, high) in [
                (start.x, dx, region.bounds.minX, region.bounds.maxX),
                (start.y, dy, region.bounds.minY, region.bounds.maxY)
            ] {
                if delta == 0 {
                    if origin < low || origin >= high { intersects = false; break }
                } else {
                    let a = (low - origin) / delta, b = (high - origin) / delta
                    enter = max(enter, min(a, b)); leave = min(leave, max(a, b))
                    if leave <= enter { intersects = false; break }
                }
            }
            if intersects && leave > enter { hits.append((region.id, enter, leave)) }
        }
        hits.sort { $0.enter < $1.enter }
        var result: [ID?] = [], previousLeave: CGFloat = 0
        for hit in hits {
            if hit.enter > previousLeave { result.append(nil) }
            result.append(hit.id)
            previousLeave = hit.leave
        }
        let destination = regions.first { $0.bounds.contains(end) }?.id
        if result.isEmpty || result.last! != destination { result.append(destination) }
        return result
    }
}
