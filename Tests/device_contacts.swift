@main struct ContactTests {
    static func main() {
        // Every ordered pair: keep one pad held while repeatedly striking another.
        for anchor in 0..<16 {
            for other in 0..<16 where other != anchor {
                var pads = Array(repeating: DeviceContactState<Int>(), count: 16)
                precondition(pads[anchor].begin([100]) == true)
                for strike in 0..<100 {
                    let finger = strike + 200
                    precondition(pads[other].begin([finger]) == true)
                    precondition(pads[other].begin([finger]) == nil)
                    precondition(pads[other].end([finger]) == false)
                    precondition(pads[other].end([finger]) == nil)
                    precondition(pads[anchor].isPressed)
                }
                precondition(pads[anchor].end([100]) == false)
                precondition(pads.allSatisfy { !$0.isPressed })
            }
        }
        // First-finger handoff: A down, B down, A up, C down, B up, A down.
        // Cover every ordered triple, including C re-entering the original pad.
        for a in 0..<16 {
            for b in 0..<16 where b != a {
                for c in 0..<16 where c != b {
                    var pads = Array(repeating: DeviceContactState<Int>(), count: 16)
                    precondition(pads[a].begin([1]) == true)
                    precondition(pads[b].begin([2]) == true)
                    precondition(pads[a].end([1]) == false)
                    precondition(pads[b].isPressed)
                    precondition(pads[c].begin([3]) == true)
                    precondition(pads[b].end([2]) == false)
                    precondition(pads[c].isPressed)
                    if a != c { precondition(pads[a].begin([4]) == true) }
                    else { precondition(pads[a].begin([4]) == nil) }
                    _ = pads[c].end([3])
                    precondition(pads[a].isPressed)
                    precondition(pads[a].end([4]) == false)
                    precondition(pads.allSatisfy { !$0.isPressed })
                }
            }
        }
        // Sustain a rolling chord: alternate which finger is the remaining anchor.
        var rolling = Array(repeating: DeviceContactState<Int>(), count: 16)
        var anchorPad = 0, anchorFinger = 10
        precondition(rolling[anchorPad].begin([anchorFinger]) == true)
        for strike in 1...10_000 {
            let nextPad = (anchorPad + 1 + strike % 15) % 16
            let nextFinger = anchorFinger + 1
            precondition(rolling[nextPad].begin([nextFinger]) == true)
            precondition(rolling[anchorPad].end([anchorFinger]) == false)
            precondition(rolling[nextPad].isPressed)
            anchorPad = nextPad; anchorFinger = nextFinger
        }
        precondition(rolling[anchorPad].end([anchorFinger]) == false)
        precondition(rolling.allSatisfy { !$0.isPressed })
        // Several fingers on one pad sustain it until the last finger leaves.
        var pad = DeviceContactState<Int>()
        precondition(pad.begin([1, 2]) == true)
        precondition(pad.end([2]) == nil)
        precondition(pad.begin([3]) == nil)
        precondition(pad.end([1]) == nil)
        precondition(pad.end([3]) == false)
        precondition(pad.begin([4]) == true)
        precondition(pad.cancel() == false)
        precondition(pad.cancel() == nil)
        precondition(pad.end([4]) == nil)
        precondition(pad.begin([5]) == true)
        precondition(pad.end([5]) == false)
        // Removal/cancellation of one pad must not release another pad's contacts.
        var anchor = DeviceContactState<Int>()
        precondition(anchor.begin([1]) == true)
        precondition(pad.begin([2]) == true)
        precondition(pad.cancel() == false)
        precondition(anchor.isPressed)
        precondition(pad.begin([3]) == true)
        precondition(pad.end([3]) == false)
        precondition(anchor.cancel() == false)
        print("PASS: 3,600 ordered finger handoffs, 10,000 rolling anchors, 24,000 retriggers across all ordered pad pairs, independent holds, multiple fingers per pad, cancellation, duplicate/late releases and rearming")
    }
}
