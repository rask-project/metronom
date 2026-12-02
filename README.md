<p align="center">
  <img src="resources/logo.png" alt="Metronom logo" width="256" />
</p>

# Metronom

**Website:** <https://rask-project.github.io/metronom/> — features, downloads and a guide to tempo, time signatures and note values.

A cross-platform metronome for desktop (Linux, Windows, macOS) and Android, built with **Qt 6** (Qt Quick / QML) and **C++23**. It uses the Material style on Android and Linux and a native-looking macOS style on macOS.

## Screenshots

### macOS

<p align="center">
  <img src="docs/screenshots/macos-main-light.png" alt="macOS: main window, light theme" width="260" />
  <img src="docs/screenshots/macos-main-dark.png" alt="macOS: main window, dark theme" width="260" />
  <img src="docs/screenshots/macos-settings-light.png" alt="macOS: settings, light theme" width="260" />
</p>

### Android

<p align="center">
  <img src="docs/screenshots/android-main-light.png" alt="Android: main screen, light theme" width="220" />
  <img src="docs/screenshots/android-main-dark.png" alt="Android: main screen, dark theme" width="220" />
  <img src="docs/images/android-playing.gif" alt="Android: playing in eighth notes" width="220" />
</p>

On a short screen the metronome sits beside the play button and the beat bar; in landscape the controls move to the right.

<p align="center">
  <img src="docs/screenshots/android-compact-light.png" alt="Android: compact layout on a short screen, playing" width="220" />
  <img src="docs/screenshots/android-landscape-light.png" alt="Android: landscape, playing" width="520" />
</p>

The metronome keeps playing in the background. Its notification shows the tempo, the time signature and, as its icon, the note value, with Stop and Resume; tapping it returns to the app.

<p align="center">
  <img src="docs/screenshots/android-notification-playing.png" alt="Android: notification while playing, with Stop" width="340" />
  <img src="docs/screenshots/android-notification-paused.png" alt="Android: notification while paused, with Resume" width="340" />
</p>

<p align="center"><sub>More, including the time signature dialog, in <a href="docs/screenshots">docs/screenshots</a>.</sub></p>

## Features

- BPM control with tempo markings (Largo → Prestissimo)
- Note values: quarter, eighth, sixteenth and thirty-second
- Accented downbeat in 4/4
- Audio output device selection
- Automatic BPM increment at a configurable interval
- Screen-lock inhibition while running
- Android: keeps playing in the background, with a notification (tempo, time signature, note value icon, Stop/Resume)
- Light / dark / system theme
- Adaptive layout for portrait and landscape
- Translations: English (source), Brazilian Portuguese, Spanish, French and Italian
- Persistent settings (BPM, note value, theme, language)

## Architecture

The app is split into two QML modules with a strict separation of concerns: all business logic lives in C++, QML stays declarative.

### `metronom_qml` — C++ core (QML module `Metronom`)

A static library exposing the engine and platform services as `QML_ELEMENT`s:

| Class | Responsibility |
|---|---|
| `Metronome` | Metronome engine: BPM, note value, beat scheduling, audio output |
| `PlaybackService` | Android foreground service: keeps playing in the background, notification with Stop/Resume |
| `LanguageManager` | Language selection (applied on restart) |
| `AppInfo` | Qt versions, website and help links, native menu bar (macOS) |
| `Theme` (QML) | App colours, independent of the Controls style |

### Rask — shared modules

What is not specific to a metronome comes from [Rask](https://github.com/rask-project/rask), the rask-project's shared Qt Quick modules, as a git submodule in `external/rask`:

| Type | Responsibility |
|---|---|
| `Appearance` (`Rask.Platform`) | Light / dark / system choice, applied with `QStyleHints::setColorScheme` |
| `ScreenLockInhibitor` (`Rask.Platform`) | Keeps the screen on while playing |
| `StatusBar` (`Rask.Platform`) | Android status-bar icons over the light or dark theme |
| `NativeWindow` (`Rask.Window`) | Translucent macOS window with the content under the title bar |
| `Updater` (`Rask.Updater`) | Sparkle updates on macOS |

#### Audio engine

`Metronome` renders audio through a `QAudioSink` (44.1 kHz, stereo; sample format — 16-bit int or 32-bit float — negotiated with the device):

- **Sample-accurate scheduling** — ticks are scheduled against a sample counter, not wall-clock timers, so there is no drift between the audio clock and the beat grid.
- **Pre-rendered clicks** — the strong (downbeat) and weak clicks are rendered once as exponentially decaying sine bursts and mixed into the output buffer; the hot path performs zero allocations.
- **Device switching** — the unplayed tail of the current buffer is carried over when the output device changes.

#### Screen-lock inhibition

`Metronome` holds a Rask `ScreenLockInhibitor` while it plays:

- **Linux** — D-Bus: `org.freedesktop.ScreenSaver` (KDE Plasma, most X11 desktops) and the `org.freedesktop.portal.Inhibit` portal (GNOME, Flatpak), on both X11 and Wayland.
- **macOS** — IOKit power assertion.
- **Android** — `FLAG_KEEP_SCREEN_ON` on the activity's window.

### App module (QML)

| File | Role |
|---|---|
| `main.cpp` | Entry point: application metadata, Controls style, locale + translator, icon theme; loads `App.Splash` |
| `Splash.qml` | Splash window that loads the main window behind it |
| `Main.qml` | Main window: adaptive layout, `Settings` persistence, theming |
| `Controls/` | Shared UI: `Background`, `Header`, `SettingsDialog`, `TimeSignatureDialog`, `AboutDialog` |
| `Metronom/*.qml` | Feature controls: `BpmControl`, `NoteValueSelector`, `Transport`, `Metronom` (visual), `AudioDeviceSelector`, `LanguageSelector`, `AutoIncrementControl` |

### Controls style

The style is selected at run time in `main.cpp`: **Material** on Android and Linux, **`MacStyle`** on macOS. `MacStyle` (`MacStyle/`) builds on Qt's macOS style, whose controls are drawn by AppKit, and adds the controls it lacks or draws unlike a native app — `Button` (flat), `RoundButton`, `ToolButton`, `Tumbler`, `ToolTip`, `SwitchDelegate` and `ItemDelegate`.

### Internationalization

The source language is English. Translations live in `translations/*.ts` (pt_BR, es_ES, fr_FR, it_IT), are compiled into `:/i18n/*.qm` by `qt_add_translations`, and are selected at startup from the `language` setting (falling back to the system locale).

### Build

CMake (≥ 3.21) with Qt ≥ 6.10 (`Quick`, `QuickControls2`, `Multimedia`, `QmlIntegration`, `LinguistTools`; `DBus` on Linux). Clone with `--recurse-submodules` (or run `git submodule update --init`) to get `external/rask`. Android builds use the Gradle project under `android/`.

## AI-assisted development

This project was developed with the assistance of an AI coding agent powered by the **Qwen 3.8 27B** model, running locally via **llama.cpp**.

## License

Released under the [MIT License](LICENSE).
