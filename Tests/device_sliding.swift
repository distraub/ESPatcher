import Foundation
import CoreGraphics

@main struct SlidingTests {
    static func main() {
        let regions = (0..<16).map { DeviceContactRegion(id: $0, bounds: CGRect(x: ($0 % 4) * 12, y: ($0 / 4) * 12, width: 10, height: 10)) }
        func path(_ start: CGPoint, _ end: CGPoint) -> [Int?] { DeviceContactPath.targets(from: start, to: end, regions: regions) }
        precondition(path(CGPoint(x: 5, y: 5), CGPoint(x: 41, y: 5)) == [0, nil, 1, nil, 2, nil, 3])
        precondition(path(CGPoint(x: 41, y: 5), CGPoint(x: 5, y: 5)) == [3, nil, 2, nil, 1, nil, 0])
        precondition(path(CGPoint(x: 5, y: 5), CGPoint(x: 41, y: 41)) == [0, nil, 5, nil, 10, nil, 15])
        precondition(path(CGPoint(x: 5, y: 5), CGPoint(x: -5, y: 5)) == [0, nil])
        precondition(path(CGPoint(x: -5, y: 5), CGPoint(x: 5, y: 5)) == [nil, 0])
        precondition(path(CGPoint(x: 5, y: 11), CGPoint(x: 41, y: 11)) == [nil])
        precondition(path(CGPoint(x: 5, y: 5), CGPoint(x: 5, y: 5)) == [0])
        precondition(path(CGPoint(x: 11, y: 11), CGPoint(x: 11, y: 11)) == [nil])
        // Touch identity and last-owner release survive slide-ins, slide-outs and swaps.
        for anchor in 0..<16 {
            for start in 0..<16 {
                var pads = Array(repeating: DeviceContactState<Int>(), count: 16)
                var route: Int? = nil
                precondition(pads[anchor].begin([100]) == true)
                func move(_ target: Int?) {
                    guard target != route else { return }
                    if let old = route { _ = pads[old].end([200]) }
                    route = target
                    if let target { _ = pads[target].begin([200]) }
                    precondition(pads[anchor].isPressed)
                    precondition(pads.filter(\.isPressed).count == (target == nil || target == anchor ? 1 : 2))
                }
                let origin = CGPoint(x: (start % 4) * 12 + 5, y: (start / 4) * 12 + 5)
                move(start)
                for end in 0..<16 {
                    let destination = CGPoint(x: (end % 4) * 12 + 5, y: (end / 4) * 12 + 5)
                    for target in path(origin, destination) { move(target) }
                    move(nil)
                    precondition(pads[anchor].isPressed)
                }
                _ = pads[anchor].end([100]);precondition(pads.allSatisfy { !$0.isPressed })
            }
        }
        print("PASS: fast row/reverse/diagonal slides, gaps, exits/re-entry, 4,096 anchored routes and last-finger ownership")
    }
}
