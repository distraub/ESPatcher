import Foundation

@MainActor final class KeyboardTestNavigation {
    var page = 0
    var held: Set<Int> = []
    var downs = 0
    var lastFine = false
    var selected = -1
    func selectSlot(_ slot: Int, model: SynthModel) { selected = slot }
    func go(_ page: Int, model: SynthModel) { self.page = page }
    func key(_ code: Int, down: Bool, fine: Bool, model: SynthModel) {
        if down { held.insert(code); downs += 1; lastFine = fine } else { held.remove(code) }
    }
}
@MainActor final class SynthModel {
    static let keys = Array("awsedftgyhujk")
    let navigation = KeyboardTestNavigation()
    var packageInfo: Int?
    var notes: [String: Int] = [:]
    var chord: Int?
    var padTranspose = 0
    func shiftPads(_ amount: Int) { padTranspose += amount }
    var octave = 4
    var playToggles = 0
    var libraryOpened = false
    func down(_ note: Int, source: String) { notes[source] = note }
    func up(_ source: String) { notes.removeValue(forKey: source) }
    func selectChordMode(_ slot: Int?) { chord = slot }
    func openLibrary() { libraryOpened = true }
    func toggleArp() { playToggles += 1 }
    func shift(_ delta: Int) { octave += delta }
    func panic() { notes.removeAll() }
}
@main struct KeyboardInputTests {
    @MainActor static func main() {
        let model = SynthModel(), input = PerformanceKeyboardInput()
        input.down("a", source: "physical:a", model: model)
        input.down("s", source: "virtual:s", model: model)
        assert(model.notes.count == 2)
        input.up("physical:a", model: model); assert(model.notes.count == 1)
        input.down("s", source: "physical:s", model: model)
        input.up("virtual:s", model: model); assert(model.notes["physical:s"] == 2)
        input.cancel(prefix: "virtual:", model: model); assert(model.notes.count == 1)
        input.cancel(model: model); assert(model.notes.isEmpty)

        input.down("3", source: "virtual:3", model: model)
        input.up("virtual:3", model: model)
        assert(model.navigation.selected == 2)
        model.navigation.downs = 0
        input.down("left", source: "physical:left", model: model)
        input.down(",", source: "virtual:,", model: model)
        assert(model.navigation.downs == 1)
        input.up("physical:left", model: model); assert(model.navigation.held == [8])
        input.up("virtual:,", model: model); assert(model.navigation.held.isEmpty)

        input.down("opt", source: "virtual:opt", model: model)
        input.up("virtual:opt", model: model); assert(input.latched.contains("opt"))
        input.down("2", source: "virtual:2", model: model); assert(model.chord == 1)
        assert(!input.latched.contains("opt")); input.up("virtual:2", model: model)
        let normalized = PerformanceKeyboardInput.normalized("¡")
        input.down(normalized, source: "physical:" + normalized, option: true, model: model)
        assert(model.chord == 0)
        input.up("physical:1", model: model)
        assert(!input.up("physical:1", model: model))

        input.down("shift", source: "virtual:shift", model: model)
        input.up("virtual:shift", model: model)
        input.down(";", source: "virtual:;", model: model); assert(model.navigation.lastFine)
        input.cancel(model: model); assert(input.latched.isEmpty && model.navigation.held.isEmpty)
        input.down("fn", source: "virtual:fn", model: model); input.up("virtual:fn", model: model)
        input.down("4", source: "virtual:4", model: model); assert(model.navigation.page == 3)
        input.cancel(model: model)
        input.down("-", source: "virtual:-", model: model)
        input.down("-", source: "virtual:-", model: model); assert(model.playToggles == 1)
        input.up("virtual:-", model: model)
        input.down("x", source: "virtual:x", model: model); assert(model.octave == 5)
        input.cancel(model: model)
        input.down("fn", source: "virtual:fn", model: model); input.up("virtual:fn", model: model)
        input.down("z", source: "virtual:z", model: model)
        assert(model.padTranspose == -1 && model.octave == 5)
        input.up("virtual:z", model: model)
        input.down("x", source: "virtual:x", model: model)
        assert(model.padTranspose == 0 && model.octave == 5)
        input.cancel(model: model)
        for (index,key) in ["c","v","b","n","m"].enumerated() {
            input.down(key, source: "virtual:" + key, model: model); assert(model.navigation.page == index)
            input.up("virtual:" + key, model: model)
        }
        print("PASS: touch/physical note ownership, polyphonic holds, shared arrow releases, modifier order, Fn screens, Shift fine, one-shot transport and cancellation")
    }
}
