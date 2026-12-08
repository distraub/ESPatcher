#if os(iOS)
import UIKit

@MainActor private final class HandoffTouch: UITouch {
    var point: CGPoint
    init(point: CGPoint) { self.point = point; super.init() }
    override func location(in view: UIView?) -> CGPoint { view?.convert(point, from: nil) ?? point }
}

// Standalone simulator-only diagnostic; compile with the production touch files.
// It drives actual UIControl callbacks, not a separate ownership model.
@_cdecl("ep_verify_native_handoffs")
@MainActor public func verifyNativeHandoffs() -> Int32 {
    guard Thread.isMainThread, let window = UIApplication.shared.connectedScenes.compactMap({ $0 as? UIWindowScene }).flatMap(\.windows).first(where: \.isKeyWindow) else { return -1 }
    let surface = UIView(frame: CGRect(x: -10_000, y: 0, width: 200, height: 200))
    window.addSubview(surface)
    defer { surface.removeFromSuperview() }
    let group = UUID()
    var held = Set<Int>(), invalidEdge = false
    let pads = (0..<16).map { index in
        let pad = DeviceTouchControl(frame: CGRect(x: index % 4 * 40, y: index / 4 * 40, width: 36, height: 36))
        pad.slideGroup = group
        pad.contact = { down in
            if down { if !held.insert(index).inserted { invalidEdge = true } }
            else if held.remove(index) == nil { invalidEdge = true }
        }
        surface.addSubview(pad)
        return pad
    }
    func finger(_ pad: Int) -> HandoffTouch { HandoffTouch(point: pads[pad].convert(CGPoint(x: 18, y: 18), to: window)) }
    var checks: Int32 = 0
    for a in 0..<16 { for b in 0..<16 where b != a { for c in 0..<16 where c != b {
        let first = finger(a), second = finger(b), third = finger(c), fourth = finger(a)
        pads[a].touchesBegan([first], with: nil)
        pads[b].touchesBegan([second], with: nil)
        pads[a].touchesEnded([first], with: nil)
        guard held == [b] else { return -2 }
        pads[c].touchesBegan([third], with: nil)
        guard held == [b,c] else { return -3 }
        pads[b].touchesEnded([second], with: nil)
        pads[a].touchesBegan([fourth], with: nil)
        pads[c].touchesEnded([third], with: nil)
        guard held == [a] else { return -4 }
        pads[a].touchesEnded([fourth], with: nil)
        guard held.isEmpty && !invalidEdge else { return -5 }
        checks += 1
    } } }
    // One finger slides into another held pad, then lifts; its owner stays down.
    for a in 0..<16 { for b in 0..<16 where b != a {
        let first = finger(a), second = finger(b)
        pads[a].touchesBegan([first], with: nil);pads[b].touchesBegan([second], with: nil)
        first.point = second.point;pads[a].touchesMoved([first], with: nil)
        guard held == [b] else { return -6 }
        pads[a].touchesEnded([first], with: nil)
        guard held == [b] else { return -7 }
        pads[b].touchesEnded([second], with: nil)
        guard held.isEmpty && !invalidEdge else { return -8 }
        checks += 1
    } }
    return checks
}
#endif
