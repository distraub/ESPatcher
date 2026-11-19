import SwiftUI
/// Momentary contacts release on gesture cancellation and view removal.
struct DeviceKey: View {
    let title: String
    let hint: String
    var active = false
    var height: CGFloat = 42
    let contact: (Bool) -> Void
    @GestureState private var pressing = false
    var body: some View {
        VStack(spacing: 4) {
            Text(title).font(.caption.monospaced().bold())
            Text(hint.isEmpty ? " " : hint).font(.system(size: 9, design: .monospaced)).foregroundStyle(.cyan).lineLimit(1).minimumScaleFactor(0.5)
        }
        .frame(maxWidth: .infinity)
        .frame(height: height)
        .background(pressing || active ? Color.cyan.opacity(0.2) : Color.white.opacity(0.055), in: .rect(cornerRadius: 5))
        .contentShape(.rect)
        .gesture(DragGesture(minimumDistance: 0).updating($pressing) { _, state, _ in state = true })
        .onChange(of: pressing) { _, down in contact(down) }
        .onDisappear { contact(false) }
        .accessibilityElement(children: .ignore)
        .accessibilityLabel(title + (hint.isEmpty ? "" : ", " + hint))
        .accessibilityAddTraits(.isButton)
        .accessibilityAction { contact(true); contact(false) }
    }
}
