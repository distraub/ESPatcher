import AppKit

@main struct MouseRoutingTests {
    @MainActor static func main() {
        _ = NSApplication.shared
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 100, height: 100), styleMask: .borderless, backing: .buffered, defer: false)
        let group = UUID()
        var edges: [String] = []
        let pads = (0..<4).map { i in
            let pad = DeviceMouseControl(frame: NSRect(x: i * 12, y: 0, width: 10, height: 10))
            pad.slideGroup = group
            pad.contact = { down in edges.append("\(i):\(down)") }
            window.contentView!.addSubview(pad)
            return pad
        }
        func event(_ type: NSEvent.EventType, _ x: Double) -> NSEvent {
            NSEvent.mouseEvent(with: type, location: CGPoint(x: x, y: 5), modifierFlags: [], timestamp: 0, windowNumber: window.windowNumber, context: nil, eventNumber: 0, clickCount: 1, pressure: 1)!
        }
        pads[0].mouseDown(with: event(.leftMouseDown, 5))
        pads[0].mouseDragged(with: event(.leftMouseDragged, 41))
        pads[0].mouseUp(with: event(.leftMouseUp, 41))
        precondition(edges == ["0:true", "0:false", "1:true", "1:false", "2:true", "2:false", "3:true", "3:false"])
        edges.removeAll()
        pads[0].mouseDown(with: event(.leftMouseDown, 5))
        pads[0].mouseDragged(with: event(.leftMouseDragged, 41))
        pads[3].removeFromSuperview()
        precondition(edges.last == "3:false")
        pads[0].cancelContact()
        edges.removeAll()
        pads[0].mouseDown(with: event(.leftMouseDown, 5))
        NotificationCenter.default.post(name: NSApplication.didResignActiveNotification, object: nil)
        precondition(edges == ["0:true", "0:false"])
        pads[0].mouseDown(with: event(.leftMouseDown, 5))
        pads[0].mouseUp(with: event(.leftMouseUp, 5))
        precondition(edges.suffix(2) == ["0:true", "0:false"])
        print("PASS: native AppKit control routing across four pads and target-removal release, focus cancellation and rearming")
    }
}
