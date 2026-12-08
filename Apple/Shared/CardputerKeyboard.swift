#if os(iOS)
import SwiftUI

/// The ADV's 56-key, four-row physical arrangement. Narrow windows pan the
/// keyboard rather than shrinking playable keys below 44 points.
struct CardputerKeyboard: View {
    let model: SynthModel
    @Environment(\.synthTheme) private var theme
    @Environment(\.scenePhase) private var scenePhase
    private static let rows = [
        ["escape","1","2","3","4","5","6","7","8","9","0","-","=","delete"],
        ["tab","q","w","e","r","t","y","u","i","o","p","[","]","\\"],
        ["fn","shift","a","s","d","f","g","h","j","k","l",";","'","return"],
        ["ctrl","opt","alt","z","x","c","v","b","n","m",",",".","/"," "]
    ]
    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            HStack {
                Text("CARDPUTER ADV").font(.caption2.monospaced().bold())
                Spacer()
                Text("Fn / Shift / Opt · tap to latch").font(.caption2)
            }.foregroundStyle(theme.text.opacity(0.7))
            CardputerKeyboardSurface(rows: Self.rows, model: model, theme: theme, title: title, detail: detail)
                .frame(height: 188)
        }
        .padding(.horizontal, 12).padding(.vertical, 8)
        .background(theme.surface)
        .onDisappear { model.keyboard.cancel(prefix: "virtual:", model: model) }
        .onChange(of: scenePhase) { _, phase in if phase != .active { model.keyboard.cancel(prefix: "virtual:", model: model) } }
        .onChange(of: model.editorGeneration) { _, _ in model.keyboard.cancel(prefix: "virtual:", model: model) }
    }
    private func title(_ key: String) -> String {
        ["escape":"esc", "delete":"del", "shift":"Aa", "return":"ok", " ":"space", ";":"↑", ",":"←", ".":"↓", "/":"→"][key] ?? key.uppercased()
    }
    private func detail(_ key: String) -> String {
        if [";", ",", ".", "/"].contains(key) { return key }
        if key.count == 1, let char = key.first, let note = SynthModel.keys.firstIndex(of: char) {
            return ["C","C♯","D","D♯","E","F","F♯","G","G♯","A","A♯","B","C"][note]
        }
        if let number = Int(key), (1...8).contains(number) { return "K\(number)" }
        return ["escape":"BACK", "delete":"BACK", "tab":"NEXT", "return":"OK", "shift":"FINE", "fn":"SCREENS", "opt":"CHORD", "z":"OCT−", "x":"OCT+", "c":"HOME", "v":"GLOBAL", "b":"OSC", "n":"LFO", "m":"ARP", "l":"LIBRARY", ";":"↑", ",":"←", ".":"↓", "/":"→", "-":"PLAY", "=":"REC*", " ":"PANIC"][key] ?? ""
    }
}
#endif
