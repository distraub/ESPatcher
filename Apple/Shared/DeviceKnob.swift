import SwiftUI
struct DeviceKnob: View {
    let index: Int
    let control: DeviceControl
    let model: DeviceModel
    @Environment(\.synthTheme) private var theme
    @State private var ticks = 0
    var body: some View {
        VStack(spacing: 3) {
            Text("\(index + 1) \(control.label)").font(.caption2.monospaced()).lineLimit(1).minimumScaleFactor(0.6)
            ZStack {
                StudioKnobFace(tint: theme.accent)
                StudioKnobIndicator(fraction: control.position, tint: theme.accent)
            }.frame(width: 76, height: 76)
            .contentShape(.rect)
            .gesture(DragGesture(minimumDistance: 0).onChanged { value in
                let next = Int(-value.translation.height / 3)
                let delta = max(-127, min(127, next - ticks))
                if delta != 0 { model.event(2, UInt32(index), UInt32(bitPattern: Int32(delta))); ticks = next }
            }.onEnded { _ in ticks = 0 })
            Text(control.value.isEmpty ? "—" : control.value).font(.caption.monospaced()).foregroundStyle(theme.accent).lineLimit(1).minimumScaleFactor(0.7)
        }
        .opacity(control.enabled ? 1 : 0.35).allowsHitTesting(control.enabled)
        .accessibilityElement(children: .ignore)
        .accessibilityLabel("Control \(index + 1), \(control.label)")
        .accessibilityValue(control.value)
        .accessibilityAdjustableAction { direction in model.event(2, UInt32(index), direction == .increment ? 1 : UInt32.max) }
    }
}
