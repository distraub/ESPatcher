import SwiftUI
import UniformTypeIdentifiers

/// A compact performance header; management details appear only on demand.
struct FirmwarePicker: View {
    @Bindable var model: SynthModel
    @Environment(\.synthTheme) private var theme
    @AppStorage("espatcher.showCardputerKeyboard") private var showCardputerKeyboard = true
    @AppStorage("espatcher.showPiano") private var showPiano = false
    @State private var importing = false
    @State private var managing = false
    @State private var importAfterDismiss = false
    @State private var importAfterLibrary = false

    var body: some View {
        ViewThatFits(in: .horizontal) {
            HStack(spacing: 12) {
                Text("ESPatcher").font(.title3.bold()).fixedSize()
                instrumentPicker.frame(maxWidth: 300)
                Button("Library") { model.openLibrary() }.keyboardShortcut("l", modifiers: .command)
                Spacer(minLength: 0)
                loadingIndicator
                panicButton
                managementButton
            }
            VStack(spacing: 8) {
                HStack {
                    Text("ESPatcher").font(.title3.bold())
                    Spacer()
                    loadingIndicator
                    panicButton
                    managementButton
                }
                HStack {
                    instrumentPicker.frame(maxWidth: .infinity)
                    Button("Library") { model.openLibrary() }.keyboardShortcut("l", modifiers: .command)
                }
            }
        }
        .frame(minHeight: 36)
        .sheet(isPresented: $model.libraryPresented, onDismiss: {
            if importAfterLibrary { importAfterLibrary = false; importing = true }
        }) {
            ScrollView {
                InstrumentLibraryView(model: model, openFile: {
                    importAfterLibrary = true; model.libraryPresented = false
                }, done: { model.libraryPresented = false })
            }.frame(idealWidth: 480, idealHeight: 520)
        }
        .sheet(isPresented: $managing, onDismiss: {
            // Present the file picker only after the management sheet has closed.
            if importAfterDismiss {
                importAfterDismiss = false
                importing = true
            }
        }) {
            ScrollView { management }
                .frame(idealWidth: 480, idealHeight: 620)
                .foregroundStyle(theme.text).tint(theme.accent)
                .preferredColorScheme(theme.isLight ? .light : .dark)
        }
        .onChange(of: model.firmwareChoice) { _, choice in
            guard model.packageInfo == nil, !model.firmwareLoading, model.unit.firmwareID != choice else { return }
            Task { await model.loadBundled(choice) }
        }
        .onChange(of: model.packageEngineChoice) { _, choice in
            guard !model.firmwareLoading, let info = model.packageInfo, info.selectedEngine != choice else { return }
            Task { await model.selectPackageEngine(choice) }
        }
        .task {
            if model.unit.firmwareID == "native" { await model.loadBundled("pocket_analog") }
        }
        .task {
            while !Task.isCancelled {
                do { try await Task.sleep(for: .milliseconds(250)) } catch { return }
                model.refreshFirmwareStatus()
            }
        }
        .fileImporter(isPresented: $importing, allowedContentTypes: [.data]) { result in
            switch result {
            case .success(let url): Task { await model.loadFile(url) }
            case .failure(let error): model.firmwareError = error.localizedDescription
            }
        }
    }

    @ViewBuilder private var loadingIndicator: some View {
        if model.firmwareLoading { ProgressView().controlSize(.small).accessibilityLabel("Preparing instrument") }
    }
    private var panicButton: some View {
        Button("Panic") {
            model.keyboard.cancel(model: model)
            model.navigation.releaseKeys(model)
            model.panic()
        }.accessibilityLabel("Panic: stop all notes")
    }
    private var managementButton: some View {
        Button {
            model.keyboard.cancel(model: model)
            model.panic(); managing = true
        } label: {
            Label(model.firmwareError == nil ? "Firmware…" : "Firmware error…",
                systemImage: model.firmwareError == nil ? "slider.horizontal.3" : "exclamationmark.triangle")
        }
    }

    @ViewBuilder private var instrumentPicker: some View {
        if let info = model.packageInfo {
            Picker("Engine", selection: $model.packageEngineChoice) {
                ForEach(info.engines.indices, id: \.self) { index in
                    Text(info.name + " · " + info.engines[index].name).tag(index)
                }
            }
            .labelsHidden().disabled(model.firmwareLoading).accessibilityLabel("Engine")
        } else {
            Picker("Instrument", selection: $model.firmwareChoice) {
                Text("AMSynth · Analog").tag("pocket_analog")
                Text("AMSynth · FM").tag("fm_bell")
                if !["pocket_analog", "fm_bell"].contains(model.firmwareChoice) {
                    Text(model.firmwareName).tag(model.firmwareChoice)
                }
            }
            .labelsHidden().disabled(model.firmwareLoading).accessibilityLabel("Instrument")
        }
    }

    private var management: some View {
        VStack(alignment: .leading, spacing: 18) {
            HStack {
                Text("Firmware").font(.title2.bold())
                Spacer()
                Button("Done") { managing = false }.keyboardShortcut(.cancelAction)
            }
            VStack(alignment: .leading, spacing: 12) {
                Text(model.firmwareName).font(.headline)
                Text(model.packageInfo == nil ? "Switch instrument" : "Switch engine").font(.caption).foregroundStyle(.secondary)
                instrumentPicker
                Button("Load custom firmware…", systemImage: "folder") {
                    model.panic()
                    importAfterDismiss = true
                    managing = false
                }
                .disabled(model.firmwareLoading)
                if model.firmwareLoading { ProgressView("Preparing instrument…") }
                if let error = model.firmwareError {
                    Text(error).font(.callout).foregroundStyle(theme.alternate)
                        .textSelection(.enabled)
                }
            }
            .padding(16).frame(maxWidth: .infinity, alignment: .leading)
            .background(theme.surface).clipShape(.rect(cornerRadius: 12))
            VStack(alignment: .leading, spacing: 12) {
                Text("Playing & controls").font(.headline)
                #if os(iOS)
                Toggle("Show on-screen Cardputer keyboard", isOn: $showCardputerKeyboard)
                Text("Turn off when using a physical keyboard. Your choice is saved.").font(.caption).foregroundStyle(.secondary)
                Text("The docked touch keyboard matches the ADV layout. Fn, Shift and Opt latch on tap; Opt clears after selecting a chord. Tap 1–8 to select a knob, then use the arrow keys. Drag the keyboard sideways in narrow windows. = is reserved for recording.")
                    .font(.caption).foregroundStyle(.secondary)
                #endif
                Toggle("Show piano keyboard", isOn: $showPiano)
                Text("Computer keys play notes even when the piano is hidden. Click the instrument background to focus the keyboard.")
                Text("A W S E D F T G Y H U J K · Notes\nZ / X · Octave down / up\nSpace · Panic\nOption + 1–4 · Chord modes\nL · Instrument library")
                    .font(.caption.monospaced())
                Text("\(model.voiceLimit) voices. When full, the oldest held note is stolen.")
            }
            .font(.callout)
            .padding(16).frame(maxWidth: .infinity, alignment: .leading)
            .background(theme.surface).clipShape(.rect(cornerRadius: 12))
            MIDILearnView(model: model)
            Text("ESPatcher runs portable .gsm5 instrument modules on this computer or device.")
                .font(.callout)
            Text(".gsm5 modules · .espkg instrument packages · isolated WASM engines")
                .font(.caption.monospaced()).foregroundStyle(.secondary)
            Text("Cardputer ADV hardware testing pending")
                .font(.caption).foregroundStyle(.secondary)
            Text("ESPatcher · Alex Matheu / Instrument Lab")
                .font(.caption).foregroundStyle(.secondary)
        }
        .padding(24).frame(minWidth: 340, idealWidth: 460, maxWidth: 500)
        .background(theme.background)
    }
}
