// Prints how wide Apple's system font sets some texts at each size and weight, to space out the font that stands
// in for it elsewhere: size, weight, width, text. Run with `swift script/fonts/Widths.swift`.
import AppKit

let texts = [
    "The quick brown fox jumps over the lazy dog", "December 2026 Settings Library Delete", "0123456789",
    "SUN MON TUE WED THU FRI SAT",
]
let weights: [NSFont.Weight] = [.ultraLight, .thin, .light, .regular, .medium, .semibold, .bold, .heavy, .black]
for size in Array(stride(from: 8.0, through: 40, by: 1)) + [48, 64, 96] {
    for (index, weight) in weights.enumerated() {
        let font = NSFont.systemFont(ofSize: size, weight: weight)
        for text in texts {
            let line = CTLineCreateWithAttributedString(NSAttributedString(string: text, attributes: [.font: font]))
            print(size, index, CTLineGetTypographicBounds(line, nil, nil, nil), text, separator: "\t")
        }
    }
}
