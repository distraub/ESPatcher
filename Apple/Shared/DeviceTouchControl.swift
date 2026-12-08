#if os(iOS)
import UIKit

/// Each finger keeps its identity while crossing controls in the same group.
/// Contacts started on other pads remain independent of this finger's route.
@MainActor final class DeviceTouchControl: UIControl {
    var contact: (Bool) -> Void = { _ in }
    var slideGroup: UUID?
    private var contacts = DeviceContactState<ObjectIdentifier>()
    private var positions: [ObjectIdentifier: CGPoint] = [:]
    private let routes = NSMapTable<UITouch, DeviceTouchControl>(keyOptions: .weakMemory, valueOptions: .weakMemory)
    private static let surfaces = NSHashTable<DeviceTouchControl>.weakObjects()

    override init(frame: CGRect) {
        super.init(frame: frame)
        isMultipleTouchEnabled = true
        isExclusiveTouch = false
        isAccessibilityElement = false
        accessibilityElementsHidden = true
        backgroundColor = .clear
        Self.surfaces.add(self)
        NotificationCenter.default.addObserver(self, selector: #selector(cancelContacts), name: UIApplication.willResignActiveNotification, object: nil)
    }

    required init?(coder: NSCoder) { fatalError("init(coder:) has not been implemented") }

    override func touchesBegan(_ touches: Set<UITouch>, with event: UIEvent?) {
        guard let window else { return }
        for touch in touches {
            positions[ObjectIdentifier(touch)] = touch.location(in: window)
            route(touch, to: self)
        }
    }

    override func touchesMoved(_ touches: Set<UITouch>, with event: UIEvent?) {
        guard let window, let slideGroup else { return }
        let controls = Self.surfaces.allObjects.filter {
            $0.slideGroup == slideGroup && $0.window === window && !$0.isHidden && $0.isUserInteractionEnabled
        }
        let regions = controls.map { DeviceContactRegion(id: ObjectIdentifier($0), bounds: $0.convert($0.bounds, to: window)) }
        for touch in touches {
            let id = ObjectIdentifier(touch)
            guard var previous = positions[id] else { continue }
            for sample in event?.coalescedTouches(for: touch) ?? [touch] {
                let location = sample.location(in: window)
                for destination in DeviceContactPath.targets(from: previous, to: location, regions: regions) {
                    route(touch, to: controls.first { ObjectIdentifier($0) == destination })
                }
                previous = location
            }
            positions[id] = previous
        }
    }

    override func touchesEnded(_ touches: Set<UITouch>, with event: UIEvent?) {
        touchesMoved(touches, with: event)
        finishContacts(touches)
    }

    override func touchesCancelled(_ touches: Set<UITouch>, with event: UIEvent?) {
        finishContacts(touches)
    }

    override func didMoveToSuperview() {
        super.didMoveToSuperview()
        configureAncestorScrolling()
    }

    override func didMoveToWindow() {
        super.didMoveToWindow()
        configureAncestorScrolling()
    }

    private func configureAncestorScrolling() {
        var ancestor = superview
        while let view = ancestor {
            // Performance surfaces deliver quick taps immediately, rather than
            // UIScrollView's default wait to decide whether a touch is a scroll.
            if let scroll = view as? UIScrollView { scroll.delaysContentTouches = false }
            ancestor = view.superview
        }
    }

    override func willMove(toWindow newWindow: UIWindow?) {
        if newWindow == nil { cancelContacts() }
        super.willMove(toWindow: newWindow)
    }

    func cancelOwnedContacts() {
        for case let touch as UITouch in routes.keyEnumerator().allObjects { route(touch, to: nil) }
        positions.removeAll()
    }

    @objc func cancelContacts() {
        cancelOwnedContacts()
        if let edge = contacts.cancel() { contact(edge) }
    }

    private func route(_ touch: UITouch, to target: DeviceTouchControl?) {
        let old = routes.object(forKey: touch)
        guard old !== target else { return }
        let id = ObjectIdentifier(touch)
        if let old, let edge = old.contacts.end([id]) { old.contact(edge) }
        routes.removeObject(forKey: touch)
        if let target {
            routes.setObject(target, forKey: touch)
            if let edge = target.contacts.begin([id]) { target.contact(edge) }
        }
    }

    func finishContacts(_ touches: Set<UITouch>) {
        for touch in touches {
            route(touch, to: nil)
            positions.removeValue(forKey: ObjectIdentifier(touch))
        }
    }
}
#endif
