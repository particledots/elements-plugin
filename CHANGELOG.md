# Changelog

## 0.3.0 (2 Dec 2026) - renamed Chladni, new panel
- Renamed from Unofficial Elements to **Chladni**. Plug-in codes unchanged (`aumf Elem Ptdt`, manufacturer "particledots"),
  so old projects find it under the new name.
- New "gold sections" panel (black, gold hairline frames, cream knob caps, blue lamps, Marcellus title) with a Zoom menu
  (75 / 100 / 125 / 150 / 200%, stored in the saved state).
- Cosmetic only: all 25 controls keep their names, order and ranges; a 0.2.0 saved state loads with all 25 values; sound untouched.
- Added the panel check program `ElementsCheck` (211 checks) and a Linux CI job that publishes the panel pictures to the
  `panel-pictures` branch. Golden files were written from the unchanged 0.2.0 code.
- Installer removes the old "Unofficial Elements.component". Old "Unofficial Elements.vst3" must be deleted by hand.
- Built: GitHub Actions run 46902745810, both jobs green (universal arm64 + x86_64, minimum macOS 11).
- Confirmed by the owner 2 Dec 2026 on the Intel Mac test list: works and looks good (Mac not named in the reply; M4 not reported).

## 0.2.0
- Pitch Snap (Transpose + Fine as one offset). Confirmed in Logic on both Macs, 29 Nov 2026.

## 0.1.0
- First port of the Elements DSP as AU / VST3. Loads and works in Logic on both Macs (Oct 2026).
