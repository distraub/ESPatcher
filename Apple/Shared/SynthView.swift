import SwiftUI

struct SynthView: View {
    @AppStorage("glitchSynth.themeIndex") private var themeIndex = SynthTheme.defaultIndex
    @AppStorage("espatcher.showPiano") private var showPiano = false
    @AppStorage("espatcher.showCardputerKeyboard") private var showCardputerKeyboard = true
    @State private var headerHeight: CGFloat = 96
    @State private var controlsHeight: CGFloat = 240
    @State private var model: SynthModel
    @Environment(\.scenePhase) private var scenePhase
    @FocusState private var keyboardFocused: Bool

    init(unit: GSSynthAudioUnit) { _model = State(initialValue: SynthModel(unit: unit)) }
    private var palette: SynthTheme { SynthTheme.all[min(SynthTheme.all.count - 1, max(0, model.navigation.theme))] }
    var body: some View {
        @Bindable var model = model
        GeometryReader { geometry in
            let width = max(360, geometry.size.width)
            let compact = width < 720
            let contentWidth = width - 24
            // Measure the surrounding controls so the remaining height is used
            // by the instrument row, with the same 12-point gap throughout.
            let widthBound = (contentWidth + 23) / (240.0 / 135.0 + 1)
            let heightBound = max(180, geometry.size.height - headerHeight - controlsHeight - 48)
            let displayHeight = compact ? min(210, contentWidth * 135 / 240) : min(widthBound, heightBound)
            let displayWidth = compact ? contentWidth : displayHeight * 240 / 135
            // The pads consume the remaining row width and follow window resizing.
            let padWidth = compact ? contentWidth : contentWidth - displayWidth - 16
            let performanceLayout = compact ? AnyLayout(VStackLayout(spacing: 12)) : AnyLayout(HStackLayout(alignment: .top, spacing: 16))
            ScrollView(.vertical) {
                VStack(alignment: .leading, spacing: 12) {
                    VStack(spacing: 12) {
                        FirmwarePicker(model: model)
                        NavigationStrip(model: model)
                    }
                    .onGeometryChange(for: CGFloat.self) { $0.size.height } action: { headerHeight = $0 }
                    performanceLayout {
                        Group {
                            if model.packageInfo != nil { PackageInstrumentScreen(model: model) }
                            else { InstrumentScreen(model: model) }
                        }
                            .frame(width: displayWidth, height: displayHeight)
                        PerformancePads(model: model, height: compact ? min(320, contentWidth) : displayHeight, width: padWidth)
                    }
                    .frame(maxWidth: .infinity)
                    VStack(spacing: 12) {
                        SynthKnobPanel(model: model, compact: compact)
                        ChordLaunchers(model: model)
                        if showPiano {
                            HStack(spacing: 3) { ForEach(0..<13) { index in NoteKey(index: index, model: model) } }
                        }
                    }
                    .onGeometryChange(for: CGFloat.self) { $0.size.height } action: { controlsHeight = $0 }
                }.padding(12).frame(width: width)
            }
            .clipped()
        }
        .background {
            palette.background.contentShape(.rect)
                .onTapGesture { keyboardFocused = true }
        }
        #if os(iOS)
        .safeAreaInset(edge: .bottom, spacing: 0) {
            if showCardputerKeyboard { CardputerKeyboard(model: model) }
        }
        #endif
        .foregroundStyle(palette.text).tint(palette.accent)
        .preferredColorScheme(palette.isLight ? .light : .dark)
        .environment(\.synthTheme, palette)
        .focusable().focusEffectDisabled().focused($keyboardFocused)
        .onKeyPress(phases: [.down, .repeat, .up]) { press in
            if press.modifiers.contains(.command) { return .ignored }
            let raw: String = switch press.key {
            case .leftArrow: "left"
            case .rightArrow: "right"
            case .upArrow: "up"
            case .downArrow: "down"
            case .tab: "tab"
            case .return: "return"
            case .escape: "escape"
            case .delete: "delete"
            default: press.characters
            }
            let key = PerformanceKeyboardInput.normalized(raw)
            let source = "physical:" + key
            if press.phase == .up { return model.keyboard.up(source, model: model) ? .handled : .ignored }
            if press.phase == .repeat { return .handled }
            return model.keyboard.down(key, source: source, fine: press.modifiers.contains(.shift),
                option: press.modifiers.contains(.option), function: press.modifiers.contains(.control), model: model) ? .handled : .ignored
        }
        .task {
            model.navigation.configure(theme: themeIndex, model: model)
            while !Task.isCancelled {
                do { try await Task.sleep(for: .milliseconds(25)) } catch { return }
                model.navigation.tick(model)
            }
        }
        .onChange(of: model.navigation.saveRevision) { _, _ in themeIndex = model.navigation.theme }
        .onChange(of: scenePhase) { _, phase in if phase != .active { model.keyboard.cancel(model: model); model.navigation.releaseKeys(model); model.panic() } }
        .onChange(of: keyboardFocused) { _, focused in if !focused { model.keyboard.cancel(prefix: "physical:", model: model); if !model.testChordHeld && !model.keyboard.hasVirtualHeld { model.panic() } } }
        .onDisappear { model.keyboard.cancel(model: model); model.detach() }
    }
}
