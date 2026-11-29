# TS Reborn app: the emulated TS-10 with its front panel

TS Reborn runs the user's TS-10 OS ROM (v3.10) on the emulated machine of Plan 3 (`docs/ts-hardware-interface.md`) and draws the instrument's front panel around it: the 2 x 40 display, the LEDs, every button, the Volume and Data Entry sliders, the two wheels, the two patch buttons and the 61 keys. The firmware drives the display and the LEDs and reads the controls, so every screen is the firmware's own. The app plays from a MIDI keyboard and from the on-screen keys.

It is built from the same code as a Standalone program (`TS Reborn.exe`) and a VST3 instrument (`TS Reborn.vst3`), and on the Mac also an Audio Unit (`TS Reborn.component`). Windows x64 (MSVC; Windows 7 SP1 or later, A141), Linux x64 (GCC) and macOS on Apple Silicon (Apple Clang, macOS 11 or later).

The display can be spoken through the running screen reader (NVDA, JAWS, VoiceOver, Orca and others) or a system voice, by the Prism library, and every panel button can be given a computer key (Plan 8: "Speech and the computer keyboard" below).

The design is `docs/design/2026-11-13-ts-emulator-design.md` (Plan 8: `docs/design/2026-11-26-ts-access-mac-design.md`), the decisions are `A100` to `A144` in `docs/decisions.md` (`# App`), and the verification report is `docs/verification-plan8.md`.

## Building

The app is behind the CMake option `ENS_BUILD_APP` (default OFF), so the default builds (`build/`, `build-msvc/`) never need JUCE.

```powershell
cmake -S . -B build-app -G "Visual Studio 17 2022" -A x64 -DENS_BUILD_APP=ON
cmake --build build-app --config Release --target TSReborn_Standalone TSReborn_VST3 TSReborn_AppTests
```

On Linux (JUCE needs the usual X11, ALSA, freetype and fontconfig development packages):

```bash
cmake -S . -B build-linux-app -G Ninja -DCMAKE_BUILD_TYPE=Release -DENS_BUILD_APP=ON
cmake --build build-linux-app --target TSReborn_Standalone TSReborn_VST3 TSReborn_AppTests
```

On the Mac (Xcode's command-line tools and CMake; Ninja is optional). The build is Apple Silicon only (A134):

```bash
cmake -S . -B build-mac-app -G Ninja -DCMAKE_BUILD_TYPE=Release -DENS_BUILD_APP=ON
cmake --build build-mac-app --target TSReborn_Standalone TSReborn_VST3 TSReborn_AU TSReborn_AppTests
```

- **Prism** (A132), the speech library, is fetched at the first configure too (v0.18.4, from GitHub) and built as a static library into the app and each plugin. On Windows it needs the Visual Studio component **C++ ATL for latest build tools** (`Microsoft.VisualStudio.Component.VC.ATL`); without it the build stops at `atlbase.h`. On Linux it needs glibc 2.34 or later, GCC 12 or later and the D-Bus and GLib development packages (`libdbus-1-dev`, `libglib2.0-dev`). `-DENS_PRISM=OFF` builds without speech: the speech keys then say nothing, and the rest of Plan 8 (the keys, key help) works.
- **ASIO** (A140, Windows): the Standalone offers ASIO drivers when Steinberg's ASIO SDK is found at `TSR_ASIO_SDK_DIR` (default `C:/programs/asiosdk/ASIOSDK`, the folder with `common/asio.h`); without it the configure downloads ASIO SDK 2.3.4 from Steinberg. `-DTSR_ASIO=OFF` leaves ASIO out; `tools\dist.ps1` requires it. The SDK is used under its GPLv3 option.
- **Windows 7** (A141): the Windows binaries link YY-Thunks (downloaded at configure) and `app/source/Win7Compat.cpp`, which stand in for the Windows 8 and 10 functions JUCE 8, Prism and the runtime call, so the same program and VST3 run on Windows 7 SP1. `-DTSR_WIN7=OFF` leaves them out. `powershell -ExecutionPolicy Bypass -File tools\check_win7.ps1 <exe or VST3 module> [-BuildDir <build folder>]` checks a built binary asks Windows only for what Windows 7 has. On Windows 7 speech goes through NVDA, JAWS or SAPI (Windows 10's OneCore voices are not there).
- The first configure fetches JUCE 8.0.16-security (git, about 150 MB) into `build-app/_deps`, so git and a network connection are needed once per build folder. To use a JUCE checkout you already have, add `-DFETCHCONTENT_SOURCE_DIR_JUCE=<path to juce-src>`; nothing is fetched then.
- A build folder configured with a JUCE checkout that has since been deleted stops at configure ("Manually specified source directory is missing"). Configure it again with `-U FETCHCONTENT_SOURCE_DIR_JUCE` after deleting its `_deps/juce-build`, `_deps/juce-subbuild` and `vst3_helpers` folders (build outputs only); CMake then fetches JUCE itself.
- `ENS_ROM_DIR` (default: the repository's `roms` folder) is used only by the checks in `TSReborn_AppTests`. The app has no compiled-in ROM path.
- Outputs, Windows: `build-app\app\TSReborn_artefacts\Release\Standalone\TS Reborn.exe` and `...\VST3\TS Reborn.vst3`. Linux: `build-linux-app/app/TSReborn_artefacts/Release/Standalone/TS Reborn` and `.../VST3/TS Reborn.vst3`. Mac: `.../Standalone/TS Reborn.app`, `.../VST3/TS Reborn.vst3` and `.../AU/TS Reborn.component`. The build does not install the plugins. Copy the `TS Reborn.vst3` folder to `C:\Program Files\Common Files\VST3` (Linux: `~/.vst3`; Mac: `~/Library/Audio/Plug-Ins/VST3`, and `TS Reborn.component` to `~/Library/Audio/Plug-Ins/Components`).
- **A Mac release folder** (`tools/dist.sh` on a Mac) is signed ad hoc only, not with a Developer ID, and not notarized. A copy downloaded from the internet is quarantined, and macOS refuses to open it. Remove the quarantine once: `xattr -dr com.apple.quarantine "TS Reborn.app" "TS Reborn.vst3" "TS Reborn.component"`. Logic and GarageBand list the AU after the next scan; `auval -v aumu Tsrb Tsre` checks it.
- Checks: `build-app\app\TSReborn_AppTests_artefacts\Release\TSReborn_AppTests.exe` (Linux: `build-linux-app/app/TSReborn_AppTests_artefacts/Release/TSReborn_AppTests`). They run without a window. They cover the ROM folder and the memory file, the engine's two buses, the host parameters, the state and the memory rules, the disk drive (open, save, write protect, through temp files), and the editor painted offscreen, and they load the built VST3 through JUCE's VST3 host. Without the ROMs the firmware parts skip.

**The release folder** (Plan 6, A126). `powershell -ExecutionPolicy Bypass -File tools\dist.ps1` (Linux, in WSL: `tools/dist.sh`) builds the Standalone and the VST3 in Release in `build-dist` (`build-dist-linux`), with the C++ runtime linked in, and writes `dist\TS Reborn-1.0.0` (`dist/TS Reborn-1.0.0-linux`):

- `TS Reborn.exe` (Linux: `TS Reborn`) and `roms\` with the six files above, so the Standalone starts on them.
- `TS Reborn.vst3`, the VST3 package, with the same six files in `Contents\Resources\roms`. Copy the whole package to `C:\Program Files\Common Files\VST3` (Linux: `~/.vst3`): it finds those ROMs there (A125) without any setup.
- `README.md` with its picture `panel.png`, `LICENSE`, and this guide as `APP-GUIDE.md`.

The scripts check the six ROMs (presence and size) before building anything, and replace an older folder of the same version. `-RomFolder` / `--rom-folder` takes them from another folder; `-JuceSource` / `--juce-source` uses a JUCE checkout instead of downloading it. The Windows folder needs nothing installed to run. The Linux folder has libstdc++ linked in but uses the system's glibc (2.38 or later, since it is built on Ubuntu 24.04: Ubuntu 24.04, Debian 13, Fedora 39 and newer) and its ALSA, fontconfig, freetype, libpng, zlib, bzip2, brotli and expat libraries, which a desktop system has. The settings page names the ROM folder in use; the VST3's own ROMs show as `... (inside the VST3 package)`.

**JUCE licence.** JUCE is dual-licensed: AGPLv3, or a commercial JUCE licence. A build of this app links JUCE, so giving the app to anyone else is under the AGPLv3's terms unless you hold a commercial JUCE licence. Building and using it yourself needs neither.

## First start and the ROMs

The app needs six files in one folder, laid out as the repository's `roms` folder is:

| File | What it is |
|---|---|
| `os/ts10_310h.bin` (256 KB), `os/ts10_310l.bin` (512 KB; 256 KB is accepted) | OS v3.10 |
| `waves/901401_u41.bin`, `waves/901402_u45.bin` (2 MB each), `waves/901301_u43.bin`, `waves/901302_u46.bin` (1 MB each) | The wave ROMs |

At start the app takes the first of these that holds the six files (A125):

1. The folder stored in the settings (chosen in Settings, or stored by 2).
2. A folder named `roms` beside the program. It is stored in the settings, so the other format finds it too.
3. In a package only (the VST3; on the Mac also the `.app` and the AU's `.component`): the ROMs inside it, `Contents/Resources/roms` (the release folder puts them there). They are used but not stored, since the package can be moved or removed.
4. In a package only: a folder named `roms` beside the package, stored (A134). On the Mac this is the `roms` folder beside `TS Reborn.app`, since the program itself is inside the `.app`.

So a stored folder that has been moved or deleted no longer stops the app when a `roms` folder sits beside it. A folder chosen in Settings still wins.

Otherwise the first start shows a message in place of the display. Click the gear at the top right of the panel, then **Choose folder...** in ROMS. The list marks each file found, missing or the wrong size. When all six are good the machine starts. The firmware boots in real time, as the instrument does (next section). If a file is missing or the wrong size, the display area names it (for example `ROM missing:` / `os/ts10_310h.bin`). With the ROMs good but no audio device open, it reads `No audio device`. Choosing another good folder later restarts the machine and keeps its memory.

## Where the settings and the memory live

The paths are Windows'. On Linux, `%APPDATA%\TS Reborn` is `~/.config/TS Reborn`; on the Mac it is `~/Library/Application Support/TS Reborn` (A134).

- **`%APPDATA%\TS Reborn\settings.xml`**: the ROM folder, the memory file, the speech mode and the keys. Each change is saved at once. The Standalone and the plugins share it; each re-reads the file before it writes, so two open instances do not undo each other's changes, and an open panel picks up a change made in another instance within a second.
- **`%APPDATA%\TS Reborn\ts-memory.bin`** (the default; **Change...** on the settings page picks another file): the battery memory, 512 KB (the OS RAM and the sequencer expansion RAM, `Machine::ramImage`, T13), so the firmware's settings, edited sounds and sequences survive a restart. It is loaded at start. A file of the wrong size is reported on the settings page and ignored, the machine starts cold, and the first save (on close or after 60 s, once booted) replaces it with the running memory. It is saved on close and every 60 s, but only once the machine has booted (A116). Each save writes `<file>.tmp` and then replaces the file, so a crash in the middle of a save keeps the old image. **Change...** refuses a file in the ROM folder (`ts10_310l.bin` is 512 KB too) and one that cannot be written. A save that fails is reported on the settings page.
- **Erase memory...** asks first, then writes 512 KB of zeros to the memory file and restarts the machine from it. If the file cannot be written, nothing is erased and the settings page says so.
- **The Standalone's own audio-device file** is JUCE's, not ours: `%APPDATA%\TS Reborn\TS Reborn.settings` on Windows (Linux `~/.config/TS Reborn.settings`), with the audio device, buffer size and MIDI inputs. JUCE also writes the wrapper's plugin state there (the sound and the controls); the Standalone ignores it (A121). The wrapper's Options button, whose menu had "Load a saved state...", is hidden (A137). `TSR_SETTINGS_DIR` does not move it.
- **The VST3 does not write the shared memory file by itself.** A VST3 instance keeps its memory in the host's project (below) and never saves to the file on close or on a timer, so many instances cannot overwrite each other. A new instance starts from the file. **Copy to shared memory...** is the one way a VST3 writes it.

## Audio and MIDI

- **Standalone.** The settings page's AUDIO AND MIDI group (A137): the audio driver (Windows Audio, DirectSound, and ASIO on Windows, A140), output device, sample rate and buffer size (the arrow keys change each), **Refresh devices**, **Driver control panel...** (ASIO), a check box for each MIDI input, and a status box with the device in use, its latency, the TS's own rate and any error. The window has the system's title bar; JUCE's Options button and its audio dialog are gone. The Standalone's default layout has the Aux bus off, so Main and Aux play together on one stereo pair.
- **VST3.** The host owns the devices. MIDI comes from the host's track, every byte as the MIDI IN jack would receive it, sysex and real-time included (A108). The firmware itself takes Poly-Key and channel pressure from MIDI. One host block carries at most 1024 bytes into the machine (A101): a sysex message over about 1 KB arriving in one block is cut, and the excess is counted (`Snapshot::midiDropped`) but not shown.
- **Outputs (A109).** Two stereo buses: Main and Aux. If the host turns Aux off, Aux is added into Main. When the host bypasses the plugin the machine keeps running and takes MIDI (so a note-off sent while bypassed is not lost), and the output is silent. The Aux outputs carry a track only when its Effects Bus Routing (Track Effects page) is `-AUX-`; the default routing sends everything to Main.
- **MIDI out** from the firmware is counted and not sent anywhere. The app reads it only to know which sound is selected.

## The VST3: the state in the project

The VST3 saves its state with the host's project, so a saved project brings each TS Reborn back as it was (A117). What is saved: the six parameters below, the sound to select again, the instance's whole 512 KB RAM (about 700 KB in the project) and the disk and CD blocks its sampled sounds were loaded from (see "What a project keeps" below). It is the running RAM once the machine has booted. Before the boot ends, it is the RAM the machine started from, so a project saved in the first seconds does not lose its memory.

When a project loads, the instance restarts from the project's RAM. Once the boot has ended, the app selects the saved sound and sets the analogs. A new instance, one not loaded from a project, starts from the shared memory file.

| | Standalone | VST3 |
|---|---|---|
| Start | from the memory file | from the project's RAM if the project has one, else from the memory file |
| Saves to the memory file on close and every 60 s | yes (A116) | **no** |
| "AUTO-LOAD ALL SAMPLED-SOUNDS" at power-on (memory that remembers a loaded sampled sound) | asked, as on the TS | answered by the app during the boot: *YES* when the project holds the disks and CDs the sounds came from (A129, A130), else *NO* (A124); the question after loading a SAMPLE-BANKS file is still asked |
| Disk and CD blocks the OS read | not kept (A121) | kept in the project (A129, "What a project keeps") |
| Sound and the controls | not brought back (A121): the controls start at their defaults, and the sound is the one the memory boots on | from the project |
| **Erase memory...** | zeros to the file, then a cold boot (Sound goes to 0) | this instance only; the file is left alone |
| **Copy to shared memory...** | not shown | asks first, then writes this instance's RAM to the shared file (once booted) |

**Panel parameters** (A111): Volume, Data Entry, Pitch Wheel, Mod Wheel and CV Pedal (0 to 1, the position of the control as drawn) and Sound (a whole number, 0 to 127). A drag on a slider or wheel is one host gesture, so the host records automation. The pitch wheel springs back to centre. The Sound parameter follows the sound picked on the panel or by MIDI. With a Sound lane in read mode, the lane overrides panel picks, as automation does in any host.

- **Patch Select** holds the corresponding virtual front-panel buttons. Choose **Panel or MIDI** to use the existing controls, **Original** to release both buttons, or **Right**, **Left** or **Both** to hold them. The firmware's Live, Held and track settings decide how the sound changes.
- **Effects Mix** blends the normal Main output with the signals before the ESP effects processor. At **100%** you hear the native output, including the sound's own dry signal. At **0%** you hear the three Main input paths before the ESP. The ESP keeps running and the Aux output is separate.
- **Track Level** and **Pan** adjust the active MIDI channel's track. Pan displays a signed value with 0 at the centre. **Attack**, **Release**, **Brightness**, **Timbre** and **Mod Rate** use the firmware's MIDI track controls. A program's modulation assignments determine how strongly each responds.
- **FX1 Input**, **FX2 Input** and **Dry Input** set the level of each corresponding route into the ESP. **Aux Output** adjusts the separate Aux bus when the host has it enabled. A route has an audible effect where the sound uses it. Each effects algorithm's own edit page is available on the emulated panel.
- The project keeps the host settings. Older project states get the original sound by default. Track controls at their initial values do not send MIDI overrides when a preset loads. Selection-only presets keep any active host settings and reapply active track overrides once the new sound has loaded.


**Data Entry never reaches raw 0** (A110). The slider's bottom is raw 1, because at raw 0 the OS rewrites the selected value and shows SYSTEM ERROR 144. A host lane at 0 is mapped the same way.

**What a project keeps** (A129). A VST3 instance also keeps, in its state, what the OS read from floppies and CDs
since the instance started or its project was last loaded: for each disk or CD volume, its kind (DD or HD floppy,
CD), its name as the OS asks for it, and the blocks read, with their bytes as first read. So a sampled sound loaded
from disk or CD comes back with the project even where the image files are not: when the project loads, the app
answers the power-on AUTO-LOAD question *YES*, puts stand-in media built from those blocks in the drives, and
answers each "INSERT DISK WITH NAME ..." prompt with the right one (A130, A131). This takes as long as the first
load did, up to about half a minute for a large CD sound; the display shows the OS loading. A disk or CD that is in
a drive when the project loads goes back in once that is done. A project saved meanwhile keeps the media it was
loaded with. Afterwards the project keeps only what this load read, so blocks of sounds no longer in memory, or of
files only browsed, drop out. If a sound could not be brought back (a prompt skipped, a read error), the project
keeps everything it was loaded with, so saving it again loses nothing (A129). There is no size limit: the project grows by about 1.35 times the bytes read (a
546-block CD sound, read as 143 CD sectors, adds about 400 KB). The Standalone keeps none of this (A121).

**Which sounds come back** (A105). The app replays the last selection it saw (bank select and program change) once the boot has ended. The firmware always powers on to U0-0, so the display shows U0-0 for the boot and then changes. The rest of the memory (edited sounds, sequences, the system settings) is kept.

## Using the panel

- **Buttons.** A press is sent on mouse-down and its release on mouse-up, wherever the mouse is (A114). Space presses the focused button while held. Every control has a tooltip.
- **The chord latch** (A114). Right-click or Shift-click latches a button down, drawn pressed, until it is clicked again. That is how two buttons are held with one mouse. When the app stops being the foreground program (Alt-Tab), every button held by the mouse is released. Latched buttons stay down.
- **Sliders and wheels** drag vertically. The pitch wheel springs back to centre on mouse-up. The mod wheel stays where it is left.
- **Patch buttons.** The two buttons beside the wheels are the TS's patch selects (sent to the machine as the IEXP lines).
- **Keys.** Click near the front of a key for loud and near the back for soft (A115: strike 1 to 127 along the key, which the OS reads through its own TOUCH table). Dragging across the keys plays each key entered and releases the one left. Notes arriving on MIDI light their keys the same way.
- **Display.** Codes 0x20 to 0x7E are drawn as ASCII, others blank (A113). Underlined cells get a bar. Flashing cells and LEDs blink at 2 Hz. Right-click the display for **Show display codes**, a hex overlay of every cell.
- **The disk drive** (A119, A120). Click the drive on the panel for its menu: **Open Disk Image...**, **New Blank Disk (DD)**, **New Blank Disk (HD)**, **Save Disk Image**, **Save Disk Image As...**, **Eject** and a **Write Protected** tick. A disk image dropped on the panel opens too. The slot shows the file's name, with "(modified)" once the OS has written to the disk since it was opened or saved; a new disk is "Untitled (blank)" until saved. Images: raw `.img` (819 200 bytes DD, 1 638 400 HD; the size decides the density, other sizes are refused), `.gkh`, and Giebler `.ede`/`.eda`. Opening puts the disk in without resetting the TS; the OS sees a disk change, as with a real drive.
  - **Save** writes the file the disk came from, in its format, through `<file>.tmp` and then a replace, so a failed save keeps the old file. A new disk or a read-only file can only be saved with **Save As...**, whose extension picks the format (`.img`, `.gkh`, `.ede`/`.eda`; anything else is raw). Saving takes a moment: the disk is copied between audio blocks and written by the 30 Hz timer, so **a save needs the audio running**. With no audio device open it is refused; if the audio stops while a save waits, the save finishes when the audio starts again. Open, New, Eject or closing the Standalone while a save waits: the first one waits for the save while the audio runs; otherwise, or for a second one, the prompt below asks, and Don't Save gives the save up (the old file is kept).
  - **Write Protected** (off at start) applies to the disk in the drive and to each disk put in: the OS then cannot write, as with the tab on a real disk.
  - Open, New, Eject, a dropped file and closing the Standalone ask first (Save, Don't Save, Cancel) when the disk has unsaved writes. The VST3 cannot ask when a project closes or the plugin is removed: unsaved writes are lost, and "(modified)" is the warning.
  - The drive starts empty: the disk is not remembered across a restart of the app, and the VST3's project state does not carry it (only the sounds loaded from it). A ROM-folder change or Erase keeps the disk in the drive.
- **The CD-ROM drive** (A127, A128). The emulated TS has the SP-4 SCSI board with a CD-ROM drive at SCSI ID 4 (the TS's own ID is 3). The panel has no CD drive, as the real TS-10 has only the rear connector: the disk drive's menu ends with the submenu **CD-ROM (SCSI ID 4)**, showing the CD's file name (greyed), **Insert CD Image...** and **Eject CD**. An `.iso` or `.cue` dropped on the panel goes in the CD drive.
  - Images: `.iso` (2048-byte sectors) and `.cue` with one `TRACK 01 MODE1/2352` from `INDEX 01 00:00:00` and its `.bin`. When the `.cue` names a path that does not exist (rippers write their own, such as `E:\...\DLM-CDR13.BIN`), the file of that name beside the `.cue` is used, in any case. Other layouts are refused with a message naming what is supported. The image is only read.
  - Sectors are read from the file as the OS asks for them, on a thread of the app's, so the image stays where it is and is never loaded whole. If the file goes away while in the drive (moved, deleted, a USB drive pulled out) the next read fails and the OS shows "DISK DRIVE NOT RESPONDING"; the TS keeps running.
  - To use it: Storage, then SCSI (Soft4), DEVICE-ID=4: STATUS shows the volume name once mounted (about 1.5 s after the page opens), and *LOAD* lists its directories (Musician's Manual Section 13, "SCSI Option").
  - Insert and eject need the audio running, as the floppy's. The CD stays in across a ROM-folder change or Erase, starts empty when the app starts, and is not in the VST3's project state.
- **Size.** The window opens at 1546 x 552 and resizes from 1030 x 368 up, keeping the panel's shape (A112).

## Speech and the computer keyboard

**Speech** (A132, A133). The app speaks through Prism, which uses the screen reader that is running (NVDA, JAWS, VoiceOver, Orca, Narrator, ZDSR and others), and, where the screen reader has a braille display, sends the text there too. When no screen reader runs it uses a system voice (SAPI or OneCore on Windows, AVSpeech on the Mac, Speech Dispatcher on Linux). Settings, SPEECH, **Speak display** chooses when the display speaks by itself:

- **Automatic** (the default): only when a screen reader runs. Someone without one never hears a voice start up.
- **Always**: through whatever Prism found, a system voice if there is no screen reader.
- **Never**: only when asked, with the speech keys below.

The line under it says what Prism is speaking through. When the display changes, the app says the rows that changed, cutting off what it was saying. It waits until the display has stood still for 150 ms, because the OS writes it a few characters at a time; a display that keeps changing (a slider being moved) is said every 600 ms. Blank rows, codes drawn blank and repeated spaces are left out, and flashing is ignored. What the OS underlines is its selection, such as the patch a soft button picked: it is said as "selected" ("PSET, BOREALISPAD selected, SITAR-PAD VELO-ORIENT"), and when only the selection moves (another soft button on the same bank), only the new one is said ("SITAR-PAD selected", A138). Only the panel whose window has the keyboard focus speaks, so of several plugin instances only the one in use does. A screen reader can also read the display and each LED's state (lit, off, flashing) itself: they are accessible as text.

**Keys** (A135). Settings, KEYS lists every panel button, the two patch select buttons, the two contacts of Foot Switch 1 (the right one is sustain) and the speech commands, each with its key. Use the arrow keys to pick one, press Enter (or double-click it, or **Assign key...**), then press the key: any key with any modifiers. Escape cancels. Tab and Shift+Tab move the focus, so they cannot be given. A key that another entry had moves, and the page says whose it was. Delete (or **Clear key**) clears the selected entry; **Reset all keys...** clears every button and gives the commands their default keys back. The buttons start with no keys.

On the panel, a key holds its button down for as long as the key is down, so keys play the TS's button chords: hold the BankSet key, press the Bank 2 key, let both go, then Bank 9 and a soft button. A held key's own modifiers do not get in the way: with BankSet on Shift+B, the plain key for Bank 2 still works while Shift is down. The keys work while the panel has the keyboard focus (click it once, or Tab into it). In a plugin, many hosts keep some keys for themselves; those never reach the panel.

| Command | Default key (Mac: Command for Ctrl) |
|---|---|
| Read the display | Ctrl+Shift+D |
| Read the display's top row | Ctrl+Shift+T |
| Read the display's bottom row | Ctrl+Shift+B |
| Read the lit LEDs | Ctrl+Shift+L |
| Speak display changes on or off (off is Never, on is Automatic) | Ctrl+Shift+S |
| Open the settings | Ctrl+comma |
| Key help on or off | Ctrl+F1 (Mac: Command+F1) |

**The settings page with a screen reader** (A137). The page opens on its first control; Tab and Shift+Tab move through the groups in order (ROMs, Audio and MIDI in the Standalone, Memory, Speech, Keys), and the window scrolls to the next control before it takes the focus (A139). With VoiceOver on the Mac the Keys group is not reached yet (open, A139). Every control has a name and a description. What the page has to say is in read-only text boxes, read with the arrow keys: the ROM files (found, missing or wrong size), the memory status, what speech goes through, the result of the last key change, and the audio status. When something you asked for fails, the focus moves to the box that says why. Erase, Copy to shared memory and Reset all keys ask in the system's own dialog. In the key list, letters jump to a name. Escape closes the window (except while a key is being assigned, where it cancels).

**Key help** (A136). While key help is on, a key does nothing but say what it is set to ("Ctrl + 1: Bank 0", or "J: not set"; Space on a focused button says "presses" and the button's name). Tab and Shift+Tab still move the focus. The key help key or Escape turns it off; so does the app leaving the foreground.

## Presets for the DAW and Komplete Kontrol

Settings > Presets > **Install presets...** (A142-A144) writes a preset file for each of the TS's 540 sounds, so a DAW's preset browser and Komplete Kontrol can pick them:

- **The sounds.** The ROM BankSets R2-R7 (360 sounds, the same on every TS-10), the user BankSets U0 and U1 (120) and the 60 presets. The names are read from the emulated TS on your ROMs as the files are written: it selects each sound and takes the name its display underlines. U0, U1 and the presets live in the instance's memory: their files are named from the factory memory and select that place, so they play whatever your memory holds there.
- **What a preset does.** It holds only the selection (the BankSet and the program). Loading one selects that sound and keeps the instance's memory and its controls (Volume and the rest); it works in the VST3 and the AU, not in the Standalone, which keeps its own memory file (A121).
- **The files.** Each sound is "<bank>-<position> <NAME>" (for example `0-4 FANTASIA`, R3's bank 0, the fourth sound) in a folder per group: `R3 ROM BankSet`, `U0 User BankSet`, `Presets` and so on.

  | Format | Windows | Mac |
  |---|---|---|
  | VST3 (`.vstpreset`) | `Documents\VST3 Presets\TS Reborn\TS Reborn\` | `~/Library/Audio/Presets/TS Reborn/TS Reborn/` |
  | Audio Unit (`.aupreset`) | - | the same folder |
  | Komplete Kontrol (`.nksf`) | `Documents\Native Instruments\User Content\TS Reborn\` | `~/Documents/Native Instruments/User Content/TS Reborn/` |

  **Choose...** and **Use default** set each folder. Komplete Kontrol presets are written only when Komplete Kontrol is installed, or when you chose their folder. With **Komplete Kontrol previews** on, each gets a 4-second clip played by the emulated TS, which Komplete Kontrol's browser plays; the knob pages are **Performance** (Volume, Patch Select, Effects Mix, Track Level and Pan), **Tone and Envelopes** (Attack, Release, Brightness, Timbre and Mod Rate), and **Signal Routing** (FX1 Input, FX2 Input, Dry Input and Aux Output). Komplete Kontrol lists them under User after its next scan.
- **Import NKS bank...** (A149) copies a folder of existing TS Reborn NKS presets to the chosen Komplete Kontrol folder.
  Select a separate source folder, such as the TS Reborn folder of a disk-derived pack. Its subfolders, sound states
  and preset metadata stay intact. The knob pages are refreshed, and available previews are copied when enabled.
  Reimporting replaces the matching imported presets. The factory installation, other imported banks and user files
  are kept. The same operation is available as:

  ```console
  tsrpresets --import-nks SOURCE --nks DIR
  ```

  It reads its sound states from the input presets and can run without ROMs. Use separate source and destination folders.
- **Export current sound...** (A149) is available in the plug-in. Load a disk sound through the plug-in's storage menu,
  select it on the Sounds or Presets page, then open **Settings > Presets** and save it as an NKS file.
  The preset includes editable RAM and any floppy or CD data captured by that instance. Open it in a separate
  instance to keep your current memory when auditioning, since recall loads the saved RAM. This action saves the
  selected sound; use **Import NKS bank...** to bring in a previously prepared collection.

- **Installing again** replaces only the files installed before (a receipt in each folder lists them), all at once once everything is ready, and puts the old ones back if that fails. Presets you saved in those folders yourself are kept. **Cancel install** stops before anything is replaced. With previews it takes about two minutes (eight emulated TS-10s run at once).
- **From the command line:** `tsrpresets [--roms <ROM folder>] [--vst3 DIR] [--au DIR] [--nks DIR] [--defaults] [--no-previews] [--threads N]` (in the release folder; built as the `TSReborn_Presets` target) writes the same files; `--defaults` uses the folders above. Without `--roms` it uses a `roms` folder beside it or, in the Mac release folder, the ROMs inside the bundles beside it: `./tsrpresets --defaults` there writes the VST3 and AU presets.
## Firmware behaviours to know

These are OS v3.10's own behaviour. The app does not work around them, except where stated.

- **The boot takes real time.** The play screen appears at about 3.5 s, on U0-0, and the OS plays notes from then on. At about 5.3 s (A104) the saved sound is restored (A105); that program change mutes the output and makes the OS ignore notes for about 50 ms (next item).
- **A sound change that loads a new effect mutes the output and makes the OS ignore notes for about 50 ms.** This shows after a program change, including the restore at the end of the boot. A note played within 50 ms of the change is lost. The app does not delay or resend notes.
- **VOICE-MUTING** is a setting on the OS's System page. It is the firmware's own and the app passes it through unchanged. Its effect has not been checked here.
- **The OS sometimes answers a MIDI-in program change on MIDI out.** The cause is unknown (Low confidence). The app counts a program change that changes the sound and ignores the rest.

## Debug hooks

Environment variables read when the app starts. Neither is needed for normal use.

- **`TSR_SETTINGS_DIR=<folder>`** uses that folder instead of `%APPDATA%\TS Reborn` for `settings.xml` and the default memory file. The checks use it so they never touch your own settings and memory. It does not move the Standalone wrapper's `TS Reborn.settings`.
- **`TSR_SNAPSHOT_DIR=<folder>`** (checks only): `TSReborn_AppTests` writes PNGs of the painted editor there.

## Open items

- **SCSI** has a CD-ROM drive at ID 4 only; no SCSI hard disk. Disk images in `.hfe` and `.efe` formats are not read (`docs/verification-plan5.md`).
- **The TS-12** is out of scope for this project; this is the TS-10 only.
- **The OS's answer to a MIDI-in program change** (above) is unexplained.
- **Large sysex.** A sysex message over about 1 KB arriving in one host block is cut (A101). The dropped bytes are counted in the engine but shown nowhere.
- **The small print the photo has** (jack labels, "Bypass", "Replace w/FX") is not drawn.
- The person-only checks of Plans 4 and 5 were done by the user on 2026-11-15; what is left for a person is in `docs/verification-plan6.md`.
- **Plan 8** (`docs/verification-plan8.md`): the Mac build, speech with each screen reader, and the keys inside a host were not run by the checks; they are listed there for a person to run. The labels' font on the Mac is the system's, not Segoe UI, whose sizes A123 was measured with.
