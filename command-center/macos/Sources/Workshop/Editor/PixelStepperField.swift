import SwiftUI

/// Integer field with up/down arrows. Arrow keys in the field also step the value,
/// and typed values are clamped to `range`.
struct PixelStepperField: View {
    let title: String
    let value: Int
    let range: ClosedRange<Int>
    var isEnabled = true
    let onChange: (Int) -> Void

    var body: some View {
        HStack(spacing: 6) {
            Text(title).frame(width: 14, alignment: .leading).foregroundStyle(.secondary)
            TextField(
                title, value: Binding(get: { value }, set: { set($0) }),
                format: .number.grouping(.never)
            )
            .labelsHidden()
            .multilineTextAlignment(.trailing)
            .frame(width: 56)
            .onKeyPress(.upArrow) {
                set(value + 1)
                return .handled
            }
            .onKeyPress(.downArrow) {
                set(value - 1)
                return .handled
            }
            Stepper(title, value: Binding(get: { value }, set: { set($0) }), in: range)
                .labelsHidden()
        }
        .disabled(!isEnabled)
        .accessibilityElement(children: .contain)
        .accessibilityLabel(Text(verbatim: title))
    }

    private func set(_ newValue: Int) {
        let clamped = min(max(newValue, range.lowerBound), range.upperBound)
        if clamped != value { onChange(clamped) }
    }
}
