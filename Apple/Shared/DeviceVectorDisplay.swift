import SwiftUI

/// SwiftUI rasterizes these paths and fonts at the destination's Retina scale.
struct DeviceVectorDisplay: View {
    let commands: [DeviceDrawingCommand]
    let width: Int
    let height: Int

    var body: some View {
        Canvas { context, size in
            context.scaleBy(x: size.width / Double(width), y: size.height / Double(height))
            for command in commands {
                let c = command.color
                let color = Color(red: Double(c >> 11) / 31, green: Double((c >> 5) & 63) / 63, blue: Double(c & 31) / 31)
                let rect = CGRect(x: command.x, y: command.y, width: command.width, height: command.height)
                switch command.operation {
                case 1: context.fill(Path(rect), with: .color(color))
                case 2:
                    var line = Path()
                    line.move(to: CGPoint(x: command.x, y: command.y))
                    line.addLine(to: CGPoint(x: command.width, y: command.height))
                    context.stroke(line, with: .color(color), lineWidth: 1)
                case 3:
                    let radius = min(command.radius, min(command.width, command.height) / 2)
                    context.fill(Path(roundedRect: rect, cornerRadius: radius), with: .color(color))
                case 4:
                    guard !command.text.isEmpty, command.width > 0, command.height > 0 else { continue }
                    let text = context.resolve(Text(command.text).font(.system(size: command.height * 0.875)).foregroundStyle(color))
                    let measured = text.measure(in: CGSize(width: CGFloat.greatestFiniteMagnitude, height: CGFloat.greatestFiniteMagnitude))
                    guard measured.width > 0 else { continue }
                    var local = context
                    local.translateBy(x: command.x, y: command.y)
                    local.scaleBy(x: command.width / measured.width, y: 1)
                    local.draw(text, at: .zero, anchor: .topLeading)
                default: break
                }
            }
        }
        .aspectRatio(Double(width) / Double(height), contentMode: .fit)
    }
}
