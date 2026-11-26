# Verification: Plan 8 (speech, keys and the Mac)

Design: `docs/design/2026-11-26-ts-access-mac-design.md`. Branch `plan8-access-mac`, 2026-11-26. Decisions A132-A141;
A125's search gained a step (A134).

## Toolchains and suites

| Toolchain | `ens_tests` | `ens_rt_tests` | App checks |
|---|---|---|---|
| MSVC x64 (`build-msvc`, `build-app`, VS 2022 Build Tools 14.44) | 422 passed, 0 failed | 7 passed, 0 failed | `app_tests: all passed` |
| MinGW-w64 i686 (`build`) | not run | not run | n/a |
| Linux GCC x64 (`build-linux`, `build-linux-app`) | not run | not run | not run |
| macOS arm64 (`build-mac-app`) | not run | not run | not run |
| Windows 7 Ultimate SP1 x64 VM (the `build-dist` app checks, static runtime) | n/a | n/a | `app_tests: all passed` |

- The machine this plan was built on has no MinGW (`C:\winlibs` is absent), no WSL and no Mac, so only MSVC ran.
  The core change is one new file (`src/app/display_speech.cpp`), plain C++17 without I/O. The first person to
  build on the other three toolchains records the results here.
- New in the core suite: seven `display_speech_*` tests (422 = 415 + 7), the last for the selection (A138). The test count before Plan 8 was 415.
- New app checks:
  - `key_map_rules`: the entries, the defaults, the rules for moving and refusing a key, the save text,
    and two `AppSettings` on one file.
  - `panel_keys`: keys on the real ROMs, key help, the speech commands, the display's spoken changes,
    and the settings page's list and key assignment.
  - In `rom_folder_order`: a Mac `.app` case.
  - `panel_chord`: BankSet held by its key (Shift+Z) while Bank 2's key is pressed, then Bank 9 and Soft 6, ends on
    "R2-9" with REMEMBER-ME selected, as `tsemu --press 5600:BANKSET+BANK2 --press 6600:BANK9 --press 7600:SOFT6`.
    With the held-modifier rule switched off it failed (the 2 was not found; the TS landed on U1-9).
  - In `panel_keys` (A137, A138): every control of the settings page and of the audio and MIDI page that takes the
    keyboard focus has a title; the ROM box says "All six ROM files found."; after Presets, Bank 3 and Soft 4 the
    read key says "PSET, BOREALISPAD selected, SITAR-PAD VELO-ORIENT".
  - In `panel_keys` (A139, after the plan): in a 500-pixel view, Tab from the settings page's first control reaches
    the key list in 12 steps, each control in view as the traverser hands it over. With the scroll switched off, 4
    were out of view and the check failed.
- All app checks pass. The built VST3, with Prism linked in, loads through JUCE's host: VST3 note peak
  0.1384 / 0.1320, editor 1546 x 552.
- What the checks heard (through the recorder, not a voice):
  - Read the display: "U0-3 SPACEBELLS ECHO-HARPS SLUMBER. PSET BOREALISPAD SITAR-PAD VELO-ORIENT".
  - Read the LEDs: "Presets, Bank 3".
  - After Sounds was pressed by its key: "U0-0 BABY-GRAND FULL-BODY BRITE-PNO. STEREO-PNO WARM-GRAND ALL-PURPOSE".
- `ENS_DISK_DIR` was empty, so the disk and CD tests printed `skip: disk images not found`. They are unchanged by
  this plan.
- `tools\dist.ps1` wrote `dist\TS Reborn-1.0.0`: `TS Reborn.exe` (9 652 736 bytes) and `TS Reborn.vst3`
  (10 177 536 bytes), each with Prism linked in, plus the six ROMs beside the exe and inside the VST3.
  `dumpbin /dependents` on both lists only Windows' own DLLs: no Visual C++ runtime and no Prism DLL.
- ASIO (A140): `TS Reborn: ASIO enabled (C:/programs/asiosdk/ASIOSDK)` at configure; the release exe holds JUCE's
  `ASIOAudioIODevice` and lists no ASIO or runtime DLL.
- Windows 7 (A141): `tools\check_win7.ps1` reports all imports present on Windows 7 for the Standalone (469), the VST3
  (479) and the app checks (473), in `build-app` and `build-dist`. The `build-dist` app checks, the VST3 package and the
  six ROMs were copied into the user's Windows 7 VM (libvirt `win7` on the Galaxybook) through the QEMU guest agent, at
  the paths they were compiled with, and run there as SYSTEM without a desktop: `app_tests: all passed`, VST3 note peak
  0.1384 / 0.1320, VST3 editor 1546 x 552.
- `TSR_RELEASE_VST3` on that package: `app_tests: all passed`, on its own ROMs, VST3 note peak 0.1384 / 0.1320.
- The MSVC build of Prism needed Visual Studio's ATL component (`atlbase.h`). It was installed into the VS 2022 Build
  Tools on 2026-11-26 with the user's agreement (AGENTS.md "Building").

## Hashes (unchanged)

| Hash | Value |
|---|---|
| Boot trace | `ba7e34a4cf23d1e0` |
| Render `player_smoke.mid` | `23b6485893beb761` |
| Render `full_chord.mid` | `0aa23b0ebbdeeec6` |
| Render `filtered_patch.mid` | `e9d27e034e29b527` |

MSVC only (see above).

## User to run

- **Speech, Windows.** Open the Standalone with NVDA running, then with JAWS running.
  - The display is said after the boot.
  - Presets, a bank and a soft button: each change is said, cutting off the last.
  - Moving Data Entry says the value about twice a second.
  - With NVDA's braille display connected, the text reaches it too.
  - Settings, SPEECH names the screen reader.
  - With no screen reader and Automatic, nothing is said; with Always, a SAPI or OneCore voice speaks.
- **Speech, Mac.** The same with VoiceOver, and with AVSpeech under Always.
- **Speech, Linux.** The same with Orca, and with Speech Dispatcher under Always.
- **Settings with a screen reader** (A137). Open Settings with Ctrl+comma in the Standalone with NVDA and with JAWS:
  - Tab through every group; each control is named, choices change with the arrow keys, MIDI inputs read as check
    boxes with their state, and the text boxes read line by line.
  - Change the output device, sample rate and buffer size; turn a MIDI input on and play.
  - A ROM folder without the ROMs: the focus lands in the ROM files box, which says what is wrong.
  - Erase memory asks in a system dialog; Escape closes the window.
  - The Standalone window has the system title bar and no Options button.
- **Settings with VoiceOver** (A139). In the Standalone on the Mac, Command+comma, then Tab down to the Keys group:
  VoiceOver reads the key list, its rows, Assign key, Clear key, Reset all keys and the keys status box. The user
  ran it (2026-11-26): no difference, Keys is still not reached. Open.
- **ASIO** (A140). In the release Standalone, choose ASIO as the audio driver, an ASIO device, and play; Driver control
  panel opens the driver's window.
- **Windows 7** (A141). On a Windows 7 desktop: the release Standalone opens, plays and draws the panel; the VST3 in a
  host; speech through NVDA or JAWS there.
- **Selection** (A138). Presets, a bank, then each soft button: the speech says "<name> selected" for each pick.
- **Keys.**
  - Assign keys in Settings, KEYS with the keyboard alone. The screen reader reads each row's name and key, and
    "Press the key for ..." when assigning.
  - Two keys held together play a two-button chord.
  - Foot switch right: a held key sustains.
  - The speech keys: Ctrl+Shift+D, T, B, L, S; Ctrl+comma; on the Mac, Command for Ctrl.
- **Key help.**
  - Ctrl+F1 (Mac: Command+F1) turns it on.
  - A mapped key says its entry and nothing is pressed; an unmapped key says "not set".
  - Space on a focused button says "presses" and the button's name; Tab still moves the focus.
  - Escape turns it off.
- **In a host.** The VST3 in a DAW (and the AU in Logic):
  - Which keys reach the panel. Hosts keep some for themselves.
  - Of two open instances, only the one whose window is in front speaks.
- **Mac build.** On an Apple Silicon Mac:
  - The build commands in `AGENTS.md`; the app checks.
  - `tools/dist.sh`, then `auval -v aumu Tsrb Tsre`.
  - The release folder opened after `xattr -dr com.apple.quarantine`: the app and both plugins find the ROMs inside
    their bundles.
  - The settings land in `~/Library/Application Support/TS Reborn`.
  - The panel's labels (the system font stands in for Segoe UI) look right.

## Open

- MinGW, Linux and Mac runs above.
- The display's underline is not spoken (A133).
- The Mac release is ad hoc signed only (A134).
