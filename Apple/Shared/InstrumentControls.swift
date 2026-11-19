import SwiftUI

/// Compact octave and transport controls shared with the chord strip.
struct InstrumentControls: View {
    let model: SynthModel
    var body: some View {
        HStack(spacing: 8) {
            Button("Oct −") { model.shift(-1) }.accessibilityLabel("Octave down")
            Text("\(model.octave)").monospacedDigit()
            Button("Oct +") { model.shift(1) }.accessibilityLabel("Octave up")
            Button(model.arpRunning >= 0.5 ? "− Stop" : "− Play") { model.toggleArp() }
                .disabled(!model.arpAvailable)
        }.fixedSize(horizontal: true, vertical: false)
    }
}
