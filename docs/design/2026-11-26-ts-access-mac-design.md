# Plan 8 design: speech, keys and the Mac

2026-11-26. Branch `plan8-access-mac`. Decisions A132-A136. Report: `docs/verification-plan8.md`.

## Goal

Four requests from the user:

1. Run on the Mac.
2. Speak the display through Prism.
3. Give every panel button a computer key, set in Settings.
4. A key help mode on Ctrl+F1: a key says what it does instead of doing it.

The user's choices (2026-11-26):

- Mac: Standalone, VST3 and AU, Apple Silicon only.
- Speech: the rows that changed, interrupting.
- Keys: every button starts with no key.
- Keys press buttons only, not notes.

## Parts

| Part | Where | Why there |
|---|---|---|
| What the display says: rows as text, the settle timing, the LED names | `src/app/display_speech.{h,cpp}` | Plain C++17, so the core suite tests it on every toolchain. |
| Prism | `app/source/Speech.{h,cpp}` | The only file that includes `prism.h`. The checks swap in a recorder, so nothing speaks during them. |
| The key map: entries, defaults, matching, save text | `app/source/KeyMap.{h,cpp}` | It needs JUCE's `KeyPress`. |
| Keys and speech on the panel | `PanelEditor` | It already owns the parts, the snapshot and the 30 Hz timer. |
| SPEECH and KEYS sections | `SettingsPage` | Beside the other settings. |
| Settings storage | `AppSettings` | Now re-reads the file before each write, because several objects hold it at once. |
| Mac build | top `CMakeLists.txt`, `app/CMakeLists.txt`, `AppSettings::folder`, `findRomFolder`, `tools/dist.sh` | |

## Flow

Every tick, the editor's timer does three things:

- Releases the buttons held by keys that are now up.
- Takes the snapshot.
- Hands the two rows to `DisplaySpeech`. When the rows have settled, `DisplaySpeech` returns the changed rows, and the editor gives them to `Speech`.

`Speech` picks Prism's best backend: the running screen reader, else a system voice.

The editor speaks automatically only when all three hold:

- its window has the keyboard focus;
- the speech mode allows it;
- Prism has finished looking for a screen reader.

Keys go first to the focused part, then to the editor (`panelKey`):

- **Key help on:** every key is said, not done. Tab is the exception and still moves the focus.
- **Otherwise:** a mapped key presses its button through the button's part, so a mapped key, the mouse, Space and the latch all share one state. A mapped command runs once per press.

Nothing here touches the audio path. Every change is a button event in the existing queue (A102).

## Not done

- **Notes from the computer keyboard:** the user chose buttons only.
- **Speaking the display's underline:** the OS uses it as a cursor, and its meaning is not yet mapped.
- **A Developer ID signature and notarization:** this needs the user's Apple account.
- **A universal (Intel) Mac build:** the user chose Apple Silicon only.

## Tasks

1. Prism in the app build (static, no Clipboard backend), plus `Speech`.
2. `DisplaySpeech` and its core tests.
3. `KeyMap` and `AppSettings` (key map, speech mode, re-read before writing, Mac folder).
4. Panel keys, commands, key help, spoken changes, and accessible values for the display and LEDs.
5. The settings page's SPEECH and KEYS sections.
6. Mac: CMake, the ROM search beside a package, the Mac mode of `tools/dist.sh`.
7. App checks (`key_map_rules`, `panel_keys`, the Mac case in `rom_folder_order`), docs, decisions, report.
