#if os(macOS)
import SwiftUI

struct DeviceMouseSurface: NSViewRepresentable {
    let slideGroup: UUID
    let contact: (Bool) -> Void

    func makeNSView(context: Context) -> DeviceMouseControl {
        let view = DeviceMouseControl()
        view.slideGroup = slideGroup
        view.contact = contact
        return view
    }

    func updateNSView(_ view: DeviceMouseControl, context: Context) {
        view.slideGroup = slideGroup
        view.contact = contact
    }

    static func dismantleNSView(_ view: DeviceMouseControl, coordinator: ()) { view.cancelContact() }
}
#endif
