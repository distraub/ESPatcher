#if os(iOS)
import SwiftUI

struct DeviceTouchSurface: UIViewRepresentable {
    var slideGroup: UUID? = nil
    let contact: (Bool) -> Void

    func makeUIView(context: Context) -> DeviceTouchControl {
        let control = DeviceTouchControl()
        control.contact = contact
        control.slideGroup = slideGroup
        return control
    }

    func updateUIView(_ control: DeviceTouchControl, context: Context) {
        control.contact = contact
        control.slideGroup = slideGroup
    }

    static func dismantleUIView(_ control: DeviceTouchControl, coordinator: ()) {
        control.cancelContacts()
    }
}
#endif
