import SwiftUI
/// Momentary contacts release on gesture cancellation and view removal.
struct DeviceKey: View {
    let title: String
    let hint: String
    var active = false
    var height: CGFloat = 42
    var slideGroup: UUID? = nil
    let contact: (Bool) -> Void
    @Environment(\.synthTheme) private var theme
    @State private var pressing = false
    @GestureState private var mousePressing = false
    var body: some View {
        VStack(spacing: 4) {
            Text(title).font(.caption.monospaced().bold())
            Text(hint.isEmpty ? " " : hint).font(.system(size: 9, design: .monospaced)).foregroundStyle(theme.accent).lineLimit(1).minimumScaleFactor(0.5)
        }
        .frame(maxWidth: .infinity)
        .frame(height: height)
        .background(pressing || mousePressing || active ? theme.accent.opacity(0.2) : theme.surface, in: .rect(cornerRadius: 5))
        .contentShape(.rect)
        #if os(iOS)
        .overlay {
            DeviceTouchSurface(slideGroup: slideGroup) { down in
                pressing = down
                contact(down)
            }
        }
        #else
        .overlay {
            if let slideGroup {
                DeviceMouseSurface(slideGroup: slideGroup) { down in
                    pressing = down
                    contact(down)
                }
            }
        }
        .gesture(DragGesture(minimumDistance: 0).updating($mousePressing) { _, state, _ in state = true }, including: slideGroup == nil ? .all : .none)
        .onChange(of: mousePressing) { _, down in contact(down) }
        #endif
        .onDisappear { contact(false) }
        .accessibilityElement(children: .ignore)
        .accessibilityLabel(title + (hint.isEmpty ? "" : ", " + hint))
        .accessibilityAddTraits(.isButton)
        .accessibilityAction { contact(true); contact(false) }
    }
}
