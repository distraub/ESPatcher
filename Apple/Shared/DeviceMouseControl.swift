#if os(macOS)
import AppKit

@MainActor final class DeviceMouseControl: NSView {
    var contact: (Bool) -> Void = { _ in }
    var slideGroup: UUID?
    private weak var destination: DeviceMouseControl?
    private var mousePressed = false
    private var previous: CGPoint?
    private static let surfaces = NSHashTable<DeviceMouseControl>.weakObjects()

    override init(frame: NSRect) {
        super.init(frame: frame)
        Self.surfaces.add(self)
        NotificationCenter.default.addObserver(self, selector: #selector(cancelContact), name: NSApplication.didResignActiveNotification, object: nil)
        NotificationCenter.default.addObserver(self, selector: #selector(windowResigned), name: NSWindow.didResignKeyNotification, object: nil)
        setAccessibilityElement(false)
    }

    required init?(coder: NSCoder) { fatalError("init(coder:) has not been implemented") }
    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }

    override func mouseDown(with event: NSEvent) {
        previous = event.locationInWindow
        route(to: self)
    }

    override func mouseDragged(with event: NSEvent) {
        guard let window, let slideGroup, let previous else { return }
        let controls = Self.surfaces.allObjects.filter { $0.slideGroup == slideGroup && $0.window === window && !$0.isHiddenOrHasHiddenAncestor }
        let regions = controls.map { DeviceContactRegion(id: ObjectIdentifier($0), bounds: $0.convert($0.bounds, to: nil)) }
        for id in DeviceContactPath.targets(from: previous, to: event.locationInWindow, regions: regions) {
            route(to: controls.first { ObjectIdentifier($0) == id })
        }
        self.previous = event.locationInWindow
    }

    override func mouseUp(with event: NSEvent) {
        mouseDragged(with: event)
        cancelContact()
    }

    override func viewWillMove(toWindow newWindow: NSWindow?) {
        if newWindow == nil { cancelContact() }
        super.viewWillMove(toWindow: newWindow)
    }

    @objc func cancelContact() {
        route(to: nil)
        previous = nil
        setPressed(false)
    }

    @objc private func windowResigned(_ notification: Notification) {
        if let resigned = notification.object as? NSWindow, resigned === window { cancelContact() }
    }

    private func setPressed(_ down: Bool) {
        guard mousePressed != down else { return }
        mousePressed = down
        contact(down)
    }

    private func route(to target: DeviceMouseControl?) {
        guard destination !== target else { return }
        destination?.setPressed(false)
        destination = target
        target?.setPressed(true)
    }
}
#endif
