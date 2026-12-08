# AMSynth device-order factory bank

The app/web firmware bank matches the established hardware order: Liquid Motion
in slot 1, Neon Fifth through Satellite Dust in slots 2–8, and Velvet Sub in slot 9.

Liquid Motion is decoded from the read-only, CRC-verified hardware slot-1 backup
of 2026-11-19, preserved as `Liquid Motion.es1p` (v6, 204 bytes).
SHA-256: `1b04dd885bd80f0ee3347a416f9c5d1947ff8f9ad963e0630938a6d9b5daff3a`.
All 41 original float32 parameters and all six performance settings are retained.
Swing, absent from v6, defaults to zero. The Sector Afterhours download remains
its original eight-patch bank; this is the emulator's device-order bank.

Regenerate with `python3 Tools/generate_factory_presets.py`; verify with `--check`.
