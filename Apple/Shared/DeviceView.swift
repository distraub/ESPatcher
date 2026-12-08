import SwiftUI
import UniformTypeIdentifiers

struct DeviceView: View {
    @State private var model: DeviceModel
    @State private var padTouchGroup = UUID()
    @State private var importing = false
    @State private var restoringState = false
    @State private var exportingState = false
    @State private var stateDocument = DeviceStateDocument()
    @AppStorage("ep.deviceKeyboard") private var showKeyboard = true
    @AppStorage("ep.deviceGuide") private var showGuide = false
    @FocusState private var focused: Bool
    @Environment(\.scenePhase) private var scenePhase
    // Modules without palette metadata use neutral graphite chrome.
    private static let chrome = SynthTheme(id: -1, name: "ESPatcher", colors: [0x07ff, 0xc618, 0x2125, 0xdedb, 0x0000, 0x0842, 0x73ae])
    private var theme: SynthTheme { model.palette.count == 7 ? SynthTheme(id: -2, name: "Firmware", colors: model.palette) : Self.chrome }
    private static let rows = [
        ["esc","1","2","3","4","5","6","7","8","9","0","-","=","del"],
        ["tab","q","w","e","r","t","y","u","i","o","p","[","]","\\"],
        ["fn","shift","a","s","d","f","g","h","j","k","l",";","'","enter"],
        ["ctrl","opt","alt","z","x","c","v","b","n","m",",",".","/"," "]]
    init(unit: EPDeviceAudioUnit) { _model = State(initialValue: DeviceModel(unit: unit)) }
    var body: some View {
        @Bindable var model = model
        GeometryReader { geometry in
            let guideHeight: CGFloat = showGuide && model.auxiliaryDisplay.hasContent ? 143 : 0
            let reservedHeight: CGFloat = (showKeyboard ? 480 : 280) + guideHeight
            let displayWidth = min(geometry.size.width * 0.66, max(190, geometry.size.height - reservedHeight) * model.display.aspectRatio)
            let displayHeight = displayWidth / model.display.aspectRatio
            let padHeight = max(42, (displayHeight - 18) / 4)
            VStack(spacing: 12) {
                HStack {
                    Text("ESPatcher").font(.headline)
                    Text(model.name).font(.caption.monospaced()).foregroundStyle(.secondary)
                    Text(model.display.profileName).font(.caption).foregroundStyle(.secondary)
                    Spacer()
                    Menu("Firmware…") {
                        ForEach(bundled, id: \.self) { url in Button(url.deletingPathExtension().lastPathComponent) { Task { await model.load(url) } } }
                        Divider()
                        Button("Load module…") { restoringState = false; importing = true }
                    }.disabled(model.loading)
                    if model.auxiliaryDisplay.hasContent { Toggle("Device guide", isOn: $showGuide).toggleStyle(.button) }
                    Toggle("Keyboard", isOn: $showKeyboard).toggleStyle(.button)
                    Button("Panic") { model.release(); model.unit.panic() }
                }
                HStack {
                    Button("Save state", action: exportState).disabled(model.loading)
                    Button("Restore state…") { restoringState = true; importing = true }.disabled(model.loading)
                    Text("Save state includes the virtual device and its preset slots.").font(.caption).foregroundStyle(.secondary)
                }
                if let error = model.error { Text(error).font(.caption).foregroundStyle(.orange).textSelection(.enabled) }
                HStack(alignment: .top, spacing: 12) {
                    VStack(alignment: .leading, spacing: 8) {
                        DeviceDisplay(model: model.display).frame(width: displayWidth, height: displayHeight)
                        if showGuide, model.auxiliaryDisplay.hasContent {
                            DeviceDisplay(model: model.auxiliaryDisplay).frame(width: min(240, displayWidth), height: min(240, displayWidth) * 135 / 240)
                        }
                    }
                    LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 6), count: 4), spacing: 6) {
                        ForEach(0..<16) { cell in
                            // Physical pad 0 is bottom-left; rows ascend upward.
                            let pad = (3 - cell / 4) * 4 + cell % 4
                            DeviceKey(title: model.pads[pad], hint: "", height: padHeight, slideGroup: padTouchGroup, contact: { down in
                                    if down { focused = true }
                                    model.pad(pad, down: down)
                                })
                        }
                    }.frame(maxWidth: .infinity)
                }
                HStack(spacing: 8) { ForEach(0..<8) { i in DeviceKnob(index: i, control: model.controls[i], model: model).frame(maxWidth: .infinity) } }
                    .padding(12).background(.white.opacity(0.035), in: .rect(cornerRadius: 10))
                if showKeyboard {
                    VStack(spacing: 6) {
                        HStack { Text("CARDPUTER ADV"); Spacer(); Text("Fn+Z/X: pad octave · modifiers: tap to latch") }.font(.caption2.monospaced()).foregroundStyle(.secondary)
                        ForEach(Self.rows.indices, id: \.self) { row in
                            HStack(spacing: 5) { ForEach(Self.rows[row], id: \.self) { key in
                                DeviceKey(title: keyTitle(key), hint: hint(key), active: modifier(key).map { model.modifiers & $0 != 0 } ?? (Int(key).map { (1...8).contains($0) && model.selectedControls & (1 << ($0 - 1)) != 0 } ?? false)) { down in
                                    if down { focused = true }
                                    if let bit = modifier(key) { if down { model.modifiers ^= bit } }
                                    else { model.key(code(key), down: down) }
                                }
                            } }
                        }
                    }
                }
            }.padding(12)
            .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .top)
        }
        .environment(\.synthTheme, theme)
        .background(theme.background).foregroundStyle(theme.text).tint(theme.accent).preferredColorScheme(theme.isLight ? .light : .dark)
        .focusable().focusEffectDisabled().focused($focused)
        .onKeyPress(phases: [.down, .up, .repeat]) { press in
            if press.modifiers.contains(.command) { return .ignored }
            let raw: String = switch press.key {
            case .leftArrow: "left"
            case .rightArrow: "right"
            case .upArrow: "up"
            case .downArrow: "down"
            case .escape: "esc"
            case .delete: "del"
            case .tab: "tab"
            case .return: "enter"
            default: press.characters.lowercased()
            }
            if press.phase == .repeat { return .handled }
            var mods: UInt32 = 0
            if press.modifiers.contains(.shift) { mods |= 2 }
            if press.modifiers.contains(.option) { mods |= 4 }
            if press.modifiers.contains(.control) { mods |= 8 }
            model.key(code(raw), down: press.phase == .down, modifiers: mods, source: "physical:\(code(raw))")
            return .handled
        }
        .task { focused = true; while !Task.isCancelled { model.poll(); do { try await Task.sleep(for: .milliseconds(33)) } catch { return } } }
        .onChange(of: focused) { _, value in if !value { model.release() } }
        .onChange(of: scenePhase) { _, value in if value != .active { model.release() } }
        .onDisappear { model.release() }
        .fileExporter(isPresented: $exportingState, document: stateDocument, contentType: DeviceStateDocument.stateType, defaultFilename: "ESPatcher.epstate") { result in
            if case .failure(let error) = result { model.error = error.localizedDescription }
        }
        .fileImporter(isPresented: $importing, allowedContentTypes: [restoringState ? DeviceStateDocument.stateType : (UTType(filenameExtension: "epwasm") ?? .data)]) { result in
            switch result { case .success(let url): Task { if restoringState { await model.restoreState(url) } else { await model.load(url) } }; case .failure(let error): model.error = error.localizedDescription }
        }
    }
    private func exportState() {
        Task {
            do {
                stateDocument = DeviceStateDocument(data: try await model.exportState())
                exportingState = true
            } catch { model.error = error.localizedDescription }
        }
    }

    private var bundled: [URL] { (Bundle(for: EPDeviceAudioUnit.self).urls(forResourcesWithExtension: "epwasm", subdirectory: "Modules") ?? []).sorted { $0.lastPathComponent < $1.lastPathComponent } }
    private func keyTitle(_ key: String) -> String {
        [";": "↑ ;", ",": "← ,", ".": "↓ .", "/": "→ /", " ": "space"][key] ?? key
    }
    private func modifier(_ key: String) -> UInt32? { ["fn": 1, "shift": 2, "opt": 4, "ctrl": 8, "alt": 16][key] }
    private func code(_ key: String) -> UInt32 {
        if let special = ["esc": 256, "tab": 257, "enter": 258, "del": 259, "left": 260, "right": 261, "up": 262, "down": 263][key] { return UInt32(special) }
        return key.count == 1 ? (key.unicodeScalars.first.map(\.value) ?? 0) : 0
    }
    private func hint(_ key: String) -> String { let c = Int(code(key)); return c < model.hints.count ? model.hints[c] : "" }
}
