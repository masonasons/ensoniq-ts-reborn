# Presets design: the TS's sounds as VST3, AU and Komplete Kontrol presets

2026-11-26, on `main` (the user's choice: no separate branch). Decisions A142-A144. Report: `docs/verification-plan9.md`.

## Goal

The user asked for VST3 and Komplete Kontrol presets, done the way the user's HS2 Port does them. The user's choices:

- **Sounds:** all 540: the ROM sounds and the factory U0/U1 sounds and presets.
- **Previews:** Komplete Kontrol previews rendered.
- **Where:** a Settings button and a command-line tool.

## How the TS's sounds map

Every sound is a MIDI selection, `B0 00 00 20 ll C0 pp` (A105). The bank select LSB `ll` is the BankSet:

- **U0, U1:** user memory.
- **R2-R7:** ROM.
- **S8, S9:** sampled; these are left out because they hold only what the user loads.

The program `pp` picks the sound:

- **0-59:** the sounds, bank = pp / 6 and position = pp % 6 + 1.
- **60-119:** the 60 presets. They live in user memory and are selected with `ll` 0 whatever the current BankSet.

That gives 8 × 60 + 60 = 540 slots.

## Parts

| Part | Where | What it does |
|---|---|---|
| `Engine::selectNow` | `src/app/engine` | A preset's selection goes out even on the current program number (A142). |
| `SoundCatalog` | `src/app/sound_catalog` | One engine per catalogue, booted cold. Selects a slot and reads the underlined name; renders the preview. Plain C++17, tested in the core suite (A143). |
| `exportPresets` | `app/source/PresetExport` | The HS2 Port's writers, receipts and staged transaction, for the TS's identity and folders. Names in parallel, then the files, then the previews in parallel (A144). |
| Settings > Presets | `app/source/SettingsPage` | Folders, previews, Install presets…, Cancel install and progress, on a thread of its own. |
| `tsrpresets` | `app/tools/tsrpresets.cpp` | The same from the command line; shipped in the release folder. |

A preset's state is `<TSState version="1" preset="1" select="…"/>`. The processor already treats a state with no RAM as "keep the memory". With A142 it also always selects.

## Not done

- **S8 and S9 sampled sounds:** they depend on what the user loads.
- **Sound types:** the TS has none, so the types come from words in the names.
- **AU presets:** written on the Mac only. Built and checked on the Mac afterwards (2026-11-26): the app checks load one into the built AU through AudioToolbox (`au_preset`, A144); Logic itself is for the user.
