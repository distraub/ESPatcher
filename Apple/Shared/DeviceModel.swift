import SwiftUI
import Observation

@MainActor @Observable
final class DeviceModel {
    let unit: EPDeviceAudioUnit
    let display = DeviceDisplayModel()
    let auxiliaryDisplay = DeviceDisplayModel()
    var palette: [UInt16] = []
    var selectedControls: UInt32 = 0
    var controls = Array(repeating: DeviceControl(), count: 8)
    var pads = Array(repeating: "", count: 16)
    var hints = Array(repeating: "", count: 128)
    var name = "ESPatcher"
    var error: String?
    var loading = false
    var modifiers: UInt32 = 0 { didSet { if modifiers != oldValue { event(7, modifiers) } } }
    @ObservationIgnored private var keys = [String: UInt32]()
    @ObservationIgnored private var counts = [UInt32: Int]()
    @ObservationIgnored private var heldPads = Set<Int>()
    @ObservationIgnored private var imageBytes = Data()
    @ObservationIgnored private var auxiliaryBytes = Data()
    init(unit: EPDeviceAudioUnit) { self.unit = unit }
    func event(_ type: UInt32, _ a: UInt32 = 0, _ b: UInt32 = 0, _ c: UInt32 = 0) {
        unit.sendDeviceEvent(type, a: a, b: b, c: c)
    }
    func key(_ code: UInt32, down: Bool, modifiers extra: UInt32 = 0, source: String? = nil) {
        guard code != 0 else { return }
        let source = source ?? "virtual:\(code)"
        if down {
            guard keys[source] == nil else { return }; keys[source] = code
            let n = counts[code, default: 0]; counts[code] = n + 1
            if n == 0 { event(1, code, 1, modifiers | extra) }
        } else {
            guard let prior = keys.removeValue(forKey: source) else { return }
            let n = counts[prior, default: 1] - 1
            if n > 0 { counts[prior] = n } else { counts.removeValue(forKey: prior); event(1, prior, 0, modifiers | extra) }
        }
    }
    func pad(_ index: Int, down: Bool) {
        if down { guard heldPads.insert(index).inserted else { return } }
        else { guard heldPads.remove(index) != nil else { return } }
        event(3, UInt32(index), down ? 100 : 0)
    }
    func release() {
        for code in counts.keys { event(1, code, 0, modifiers) }
        for index in heldPads { event(3, UInt32(index), 0) }
        keys.removeAll(); counts.removeAll(); heldPads.removeAll()
    }
    func poll() {
        let s = unit.deviceSnapshot()
        let nextPalette = (s["palette"] as? [NSNumber] ?? []).map { $0.uint16Value }
        if nextPalette != palette { palette = nextPalette }
        let selection = (s["selectedControls"] as? NSNumber)?.uint32Value ?? 0
        if selection != selectedControls { selectedControls = selection }
        if let title = s["title"] as? String, name != title { name = title }
        if let raw = s["controls"] as? [[String: Any]] {
            let next = raw.map { DeviceControl(label: $0["label"] as? String ?? "", value: $0["value"] as? String ?? "", position: ($0["position"] as? NSNumber)?.doubleValue ?? 0, enabled: ($0["enabled"] as? NSNumber)?.boolValue ?? false) }
            if next != controls { controls = next }
        }
        if let raw = s["pads"] as? [[String: Any]] {
            let next = raw.map { $0["label"] as? String ?? "" }; if pads != next { pads = next }
        }
        if let next = s["hints"] as? [String], next != hints { hints = next }
        if (s["faulted"] as? NSNumber)?.boolValue == true { error = "The module stopped after a runtime fault. Load it again to restart." }
        if let data = s["auxiliary"] as? Data, !data.isEmpty {
            auxiliaryBytes = data; auxiliaryDisplay.update(data, width: 240, height: 135, drawing: s["auxiliaryDrawing"] as? Data ?? Data())
        } else { auxiliaryBytes = Data(); if auxiliaryDisplay.hasContent { auxiliaryDisplay.image = nil; auxiliaryDisplay.drawing = nil } }
        if let pixels = s["pixels"] as? Data {
            imageBytes = pixels; display.update(pixels, width: (s["width"] as? NSNumber)?.intValue ?? 240, height: (s["height"] as? NSNumber)?.intValue ?? 135, drawing: s["drawing"] as? Data ?? Data())
        }
    }
    func exportState() async throws -> Data {
        let unit = unit
        return try await Task.detached(priority: .userInitiated) {
            let capture = unit.fullState
            guard let module = capture?["ep.device.v2"] as? Data else { throw CocoaError(.fileReadUnknown) }
            let saved = capture?["ep.state.v2"] as? Data ?? Data()
            return try DeviceStateFile(module: module, state: saved).encoded()
        }.value
    }

    func restoreState(_ url: URL) async {
        guard !loading else { return }
        loading = true
        release()
        defer { loading = false }
        do {
            let unit = unit
            try await Task.detached(priority: .userInitiated) {
                let access = url.startAccessingSecurityScopedResource()
                defer { if access { url.stopAccessingSecurityScopedResource() } }
                let file = try FileHandle(forReadingFrom: url)
                defer { try? file.close() }
                let data = try file.read(upToCount: DeviceStateFile.maximumFileBytes + 1) ?? Data()
                let saved = try DeviceStateFile.decode(data)
                try unit.loadDevice(Data(saved.module), state: Data(saved.state))
            }.value
            error = nil
        } catch { self.error = error.localizedDescription }
    }

    func load(_ url: URL) async {
        guard !loading else { return }; loading = true; release()
        defer { loading = false }
        do {
            let unit = unit
            try await Task.detached(priority: .userInitiated) {
                let access = url.startAccessingSecurityScopedResource()
                defer { if access { url.stopAccessingSecurityScopedResource() } }
                let file = try FileHandle(forReadingFrom: url); defer { try? file.close() }
                let data = try file.read(upToCount: 4 * 1024 * 1024 + 1) ?? Data()
                guard data.count <= 4 * 1024 * 1024 else { throw CocoaError(.fileReadTooLarge) }
                try unit.loadDevice(data, state: nil)
            }.value
            error = nil
        } catch { self.error = error.localizedDescription }
    }
}
