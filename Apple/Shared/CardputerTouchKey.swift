#if os(iOS)
import SwiftUI
import UIKit

/// A fast-touch horizontal keyboard with explicit scroll cancellation.
struct CardputerKeyboardSurface: UIViewRepresentable {
    let rows: [[String]]
    let model: SynthModel
    let theme: SynthTheme
    let title: (String) -> String
    let detail: (String) -> String
    func makeUIView(context: Context) -> CardputerKeyboardScroll { CardputerKeyboardScroll(rows: rows) }
    func updateUIView(_ view: CardputerKeyboardScroll, context: Context) {
        for (key, control) in view.controls {
            control.down = { model.keyboard.down(key, source: "virtual:" + key, model: model) }
            control.up = { model.keyboard.up("virtual:" + key, model: model) }
            control.titleLabel.text = title(key); control.detailLabel.text = detail(key)
            control.accessibilityLabel = title(key) + (detail(key).isEmpty ? ", unassigned" : ", " + detail(key))
            control.accessibilityValue = PerformanceKeyboardInput.modifiers.contains(key) ? (model.keyboard.latched.contains(key) ? "Latched" : "Off") : nil
            let selectedKnob = Int(key).map { (1...8).contains($0) && model.navigation.editing && model.navigation.selected == $0 - 1 } ?? false
            control.latched = model.keyboard.latched.contains(key) || selectedKnob; control.palette = theme; control.refresh()
        }
    }
    static func dismantleUIView(_ view: CardputerKeyboardScroll, coordinator: ()) {
        for control in view.controls.values { control.cancelPress() }
    }
}

@MainActor final class CardputerKeyboardScroll: UIScrollView {
    private(set) var controls: [String: CardputerKeyControl] = [:]
    init(rows: [[String]]) {
        super.init(frame: .zero)
        delaysContentTouches = false; canCancelContentTouches = true
        showsHorizontalScrollIndicator = false; isDirectionalLockEnabled = true
        let grid = UIStackView(); grid.axis = .vertical; grid.spacing = 4
        grid.translatesAutoresizingMaskIntoConstraints = false; addSubview(grid)
        for keys in rows {
            let row = UIStackView(); row.axis = .horizontal; row.spacing = 4; row.distribution = .fillEqually
            row.heightAnchor.constraint(equalToConstant: 44).isActive = true
            for key in keys { let control = CardputerKeyControl(); controls[key] = control; row.addArrangedSubview(control) }
            grid.addArrangedSubview(row)
        }
        let fitting = grid.widthAnchor.constraint(equalTo: frameLayoutGuide.widthAnchor); fitting.priority = .defaultHigh
        NSLayoutConstraint.activate([
            grid.leadingAnchor.constraint(equalTo: contentLayoutGuide.leadingAnchor),
            grid.trailingAnchor.constraint(equalTo: contentLayoutGuide.trailingAnchor),
            grid.topAnchor.constraint(equalTo: contentLayoutGuide.topAnchor),
            grid.bottomAnchor.constraint(equalTo: contentLayoutGuide.bottomAnchor),
            grid.widthAnchor.constraint(greaterThanOrEqualToConstant: 668), fitting
        ])
    }
    required init?(coder: NSCoder) { fatalError("init(coder:) has not been implemented") }
    override func touchesShouldCancel(in view: UIView) -> Bool { true }
}

@MainActor final class CardputerKeyControl: UIControl {
    let titleLabel = UILabel()
    let detailLabel = UILabel()
    var down: (() -> Void)?
    var up: (() -> Void)?
    var latched = false
    var palette = SynthTheme.all[SynthTheme.defaultIndex]
    private var pressed = false
    private var accessibleRelease: Task<Void, Never>?
    override init(frame: CGRect) {
        super.init(frame: frame)
        isAccessibilityElement = true; accessibilityTraits = .button
        layer.cornerRadius = 5; layer.borderWidth = 1
        titleLabel.font = .monospacedSystemFont(ofSize: 14, weight: .semibold)
        detailLabel.font = .monospacedSystemFont(ofSize: 8, weight: .medium)
        for label in [titleLabel, detailLabel] {
            label.textAlignment = .center; label.adjustsFontSizeToFitWidth = true
            label.minimumScaleFactor = 0.6; label.isUserInteractionEnabled = false
            addSubview(label)
        }
    }
    required init?(coder: NSCoder) { fatalError("init(coder:) has not been implemented") }
    override func layoutSubviews() {
        super.layoutSubviews()
        titleLabel.frame = CGRect(x: 2, y: 4, width: bounds.width - 4, height: 21)
        detailLabel.frame = CGRect(x: 2, y: 27, width: bounds.width - 4, height: 12)
    }
    func refresh() {
        let active = pressed || latched
        backgroundColor = UIColor(active ? palette.accent : palette.background)
        layer.borderColor = UIColor(palette.accent.opacity(active ? 1 : 0.22)).cgColor
        titleLabel.textColor = UIColor(active ? palette.inverse : palette.text)
        detailLabel.textColor = UIColor(active ? palette.inverse : palette.accent)
    }
    override func beginTracking(_ touch: UITouch, with event: UIEvent?) -> Bool {
        accessibleRelease?.cancel(); accessibleRelease = nil
        guard !pressed else { return false }
        pressed = true; refresh(); down?(); return true
    }
    override func endTracking(_ touch: UITouch?, with event: UIEvent?) { cancelPress() }
    override func cancelTracking(with event: UIEvent?) { cancelPress() }
    override func didMoveToWindow() { super.didMoveToWindow(); if window == nil { cancelPress() } }
    func cancelPress() {
        accessibleRelease?.cancel(); accessibleRelease = nil
        guard pressed else { return }
        pressed = false; refresh(); up?()
    }
    override func accessibilityActivate() -> Bool {
        cancelPress(); pressed = true; refresh(); down?()
        accessibleRelease = Task { @MainActor [weak self] in
            do { try await Task.sleep(for: .milliseconds(150)) } catch { return }
            self?.cancelPress()
        }
        return true
    }
}
#endif
