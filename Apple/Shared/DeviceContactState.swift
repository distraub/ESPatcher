/// Each surface owns its contacts independently, including repeated strikes
/// while fingers remain on other surfaces. Emit only the first down / last up.
struct DeviceContactState<ID: Hashable> {
    private var touches: Set<ID> = []
    var isPressed: Bool { !touches.isEmpty }

    mutating func begin(_ ids: Set<ID>) -> Bool? {
        let wasPressed = isPressed
        touches.formUnion(ids)
        return wasPressed == isPressed ? nil : isPressed
    }

    mutating func end(_ ids: Set<ID>) -> Bool? {
        let wasPressed = isPressed
        touches.subtract(ids)
        return wasPressed == isPressed ? nil : isPressed
    }

    mutating func cancel() -> Bool? {
        guard isPressed else { return nil }
        touches.removeAll()
        return false
    }
}
