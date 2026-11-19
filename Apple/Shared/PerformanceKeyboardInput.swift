import Foundation
import Observation

/// Shared routing for physical keys and the touch Cardputer panel.
/// Note/nav ownership is captured at key-down, independent of modifier release order.
@MainActor @Observable
final class PerformanceKeyboardInput {
    enum Action: Equatable { case note(Int), navigation(Int), command }
    var latched: Set<String> = []
    @ObservationIgnored private var held: [String: Action] = [:]
    static let modifiers: Set<String> = ["fn", "shift", "opt"]
    var hasVirtualHeld: Bool { held.keys.contains { $0.hasPrefix("virtual:") } }

    static func normalized(_ raw: String) -> String {
        let key = raw.lowercased()
        return ["¡":"1", "™":"2", "£":"3", "¢":"4", "!":"1", "@":"2", "#":"3", "$":"4", "%":"5", "^":"6", "&":"7", "*":"8", "_":"-", "+":"=", ":":";", "<":",", ">":".", "?":"/", "~":"`", "\u{19}":"tab"][key] ?? key
    }
    @discardableResult
    func down(_ raw: String, source: String, fine: Bool = false, option: Bool = false, function: Bool = false, model: SynthModel) -> Bool {
        let key = Self.normalized(raw)
        guard held[source] == nil else { return true }
        if source.hasPrefix("virtual:"), Self.modifiers.contains(key) {
            if !latched.insert(key).inserted { latched.remove(key) }
            held[source] = .command
            return true
        }
        let touch = source.hasPrefix("virtual:")
        let fine = fine || (touch && latched.contains("shift"))
        let option = option || (touch && latched.contains("opt"))
        let function = function || (touch && latched.contains("fn"))
        if option, let number = Int(key), (1...4).contains(number) {
            held[source] = .command; model.selectChordMode(number - 1)
            if touch { latched.remove("opt") }
            return true
        }
        if function, let number = Int(key), (1...5).contains(number) {
            held[source] = .command; go(number - 1, model: model); return true
        }
        if let page = ["c", "v", "b", "n", "m"].firstIndex(of: key) {
            held[source] = .command; go(page, model: model); return true
        }
        if key == "l" { held[source] = .command; model.openLibrary(); return true }
        if key == "-" { held[source] = .command; model.toggleArp(); return true }
        if key == "=" { held[source] = .command; return true } // Record is reserved.
        let code = ["left":8, ",":8, "right":9, "/":9, "up":10, ";":10, "down":11, ".":11, "tab":12, "return":13, "escape":14, "delete":14, "`":14][key]
            ?? Int(key).flatMap { (1...8).contains($0) ? $0 - 1 : nil }
        if let code {
            let alreadyHeld = held.values.contains(.navigation(code))
            held[source] = .navigation(code)
            if touch && code < 8 { model.navigation.selectSlot(code, model: model) }
            if !alreadyHeld { model.navigation.key(code, down: true, fine: fine, model: model) }
            return true
        }
        if key.count == 1, let char = key.first, let note = SynthModel.keys.firstIndex(of: char) {
            held[source] = .note(note); model.down(note, source: source); return true
        }
        if key == "z" || key == "x" {
            held[source] = .command
            let delta = key == "z" ? -1 : 1
            if function { model.shiftPads(delta) } else { model.shift(delta) }
            return true
        }
        if key == " " { held[source] = .command; model.panic(); return true }
        return false
    }
    @discardableResult
    func up(_ source: String, model: SynthModel) -> Bool {
        guard let action = held.removeValue(forKey: source) else { return false }
        switch action {
        case .note: model.up(source)
        case .navigation(let code):
            if !held.values.contains(.navigation(code)) { model.navigation.key(code, down: false, fine: false, model: model) }
        case .command: break
        }
        return true
    }
    func cancel(prefix: String? = nil, model: SynthModel) {
        for source in Array(held.keys) {
            if let prefix, !source.hasPrefix(prefix) { continue }
            up(source, model: model)
        }
        if prefix == nil || prefix == "virtual:" { latched.removeAll() }
    }
    private func go(_ page: Int, model: SynthModel) {
        model.navigation.go(model.packageInfo == nil || page == 0 ? page : page + 1, model: model)
    }
}
