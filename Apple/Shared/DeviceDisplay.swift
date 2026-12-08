import SwiftUI
struct DeviceDisplay: View {
    let model: DeviceDisplayModel
    var body: some View {
        Group {
            if let commands = model.drawing { DeviceVectorDisplay(commands: commands, width: model.width, height: model.height) }
            else if let image = model.image { Image(decorative: image, scale: 1).resizable().interpolation(.none).aspectRatio(model.aspectRatio, contentMode: .fit) }
            else { Color.black.aspectRatio(model.aspectRatio, contentMode: .fit) }
        }.accessibilityLabel("Instrument display")
    }
}
