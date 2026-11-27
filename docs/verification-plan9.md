# Verification: presets (VST3, AU, Komplete Kontrol)

Design: `docs/design/2026-11-26-ts-presets-design.md`. On `main`, 2026-11-26. Decisions A142-A144.

## Toolchains and suites

| Toolchain | `ens_tests` | `ens_rt_tests` | App checks |
|---|---|---|---|
| MSVC x64 (`build-msvc`, `build-app`) | 426 passed, 0 failed | 7 passed, 0 failed | `app_tests: all passed` |
| MinGW-w64 i686, Linux GCC, macOS | not run | not run | not run |

- Only MSVC is on this machine (see `docs/verification-plan8.md`).
- New in the core suite (426 = 422 + 4):
  - `engine_select_now_changes_bank_at_same_program` failed before the A142 change (the display stayed on U0-2) and
    passes after;
  - `sound_catalog_slots`, `sound_catalog_types`, `sound_catalog_names_from_the_ts` (FANTASIA, TRANS-COMP, REMEMBER-ME,
    BOREALISPAD; a preview of 176 400 frames, peak 0.700).
- New app checks:
  - `preset_formats`;
  - `preset_state_selects`: U0-2 to "R3-2 6-STRING NYLON-GTR COUNTRY-GTR", Volume kept;
  - `preset_export`: three slots into temp folders, a reinstall, a cancel;
  - in the VST3 check, the preset state through JUCE's VST3 host: the plugin then saves `b000002003c00e`.
- A full run of `tsrpresets --roms roms --vst3 <temp> --nks <temp>`:
  - 540 presets per format and 540 previews in 119 s (8 engines; 24 hardware threads);
  - 60 files in each of 9 group folders, every slot named, no duplicate names;
  - `.vstpreset` 181 bytes, `.nksf` 808 bytes;
  - previews 22-61 KB of Ogg each (the smallest are basses; none silent).

## Hashes (unchanged)

| Hash | Value |
|---|---|
| Boot trace | `ba7e34a4cf23d1e0` |
| Render `player_smoke.mid` | `23b6485893beb761` |
| Render `full_chord.mid` | `0aa23b0ebbdeeec6` |
| Render `filtered_patch.mid` | `e9d27e034e29b527` |

## User to run

- **Settings > Presets:**
  - Install presets with a screen reader. The progress is read in the status box, and the result is read when it
    ends.
  - Cancel install stops it.
- **In a DAW:** load the VST3 and pick presets from the host's browser (REAPER, Cubase and others list
  `Documents\VST3 Presets\TS Reborn\TS Reborn`). The sound changes, and the instance keeps its memory and controls.
- **In Komplete Kontrol:**
  - the presets under User after a scan, with their banks (the groups) and sub-banks (R3-0 …);
  - the previews play in the browser, and the knob page shows Volume, Data Entry, the wheels, the CV pedal and Sound.
- **The user-memory presets:** with an edited U0 sound, its preset plays the edit (the name is the factory one).
- **The Mac:** the `.aupreset` files in Logic.
