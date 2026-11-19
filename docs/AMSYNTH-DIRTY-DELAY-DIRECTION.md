# Next effects direction: dirty delay and resonant filter

User preference: drop reverb. Aim for the noisy, grimy, playable character of a
Korg Monotron Delay, including self-oscillating filter behavior. This document
records the original direction. The implemented controls and validation are in
[AMSYNTH-DIRTY-DELAY.md](AMSYNTH-DIRTY-DELAY.md); this remains a character model, not a circuit-emulation claim.

Korg describes its instrument's analog-style echo and an analog VCF derived from
MS-10/MS-20. Its manual shows VCO/AUX into VCF, then delay; the feedback knob also
controls the wet/dry balance. Primary references:

- https://www.korg.com/us/products/dj/monotron_delay/
- https://www.korg.com/us/support/download/manual/0/116/1925/

Proposed AMSynth character: time changes that bend pitch, darkening/dirty repeats,
controllable noise/grime and drive, a resonant filter that can tip into a tone,
and delay feedback that can sustain/oscillate into a bounded output stage.
Filter resonance and regenerating delay are distinct controls. The current
voice ladder already self-oscillates while a voice sounds; a separate shared
filter/delay stage could ring independently of held notes. Preserve existing
sounds with the new stage bypassed by default.

Implementation should be instrument-owned shared DSP, with no filesystem,
allocation, or locks in rendering. Start with one mono effect after the voice
mix. Evaluate a deliberately lower-bandwidth delay buffer for character and RAM
cost, then measure the actual four-voice PWM/fold + effect budget. A future
8 kHz mono int16 buffer would cost 16 KB per second, but its anti-aliasing,
interpolation, noise, feedback stability and quality are not implemented or
validated. An MS-20-inspired character is the design target, not a promised
component-accurate replica or claim to use Korg's circuit implementation.

See AMSYNTH-WAVES-AND-SHAPING.md for current physical timing and memory.
