# Cardputer optimization overlay

GPL-3.0-only files from GlitchDrums FM-1 0.17.20, revision `277f9b42`.
Only files changed since the existing 0.17.16 browser baseline are included.
UPSTREAM.json records their exact hashes; LICENSE retains the upstream license.
The active FM-1 checkout is never modified by the Cardputer build.

This carries ECO synth paths, exact sign-only hat oscillators, guarded balanced
lane-render partitioning, and signature-only punch dispatch. FM-1-specific
second-core startup is not included: the Cardputer supplies its own ESP32 task
implementation. Device preparation applies explicit, checked RAM/UI/compiler
adaptations without mutating this source overlay or the browser baseline.
