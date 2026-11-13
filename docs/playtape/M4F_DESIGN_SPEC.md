# PLAYTAPE M4-F: Complete Premium UI/UX Design Specification
**Modern Windows Gaming Experience 2026**
*Document Version: 1.0.0 — Target Release: PlayTape 0.14.0-m4f*

---

## 1. Executive Summary & Design Vision

PlayTape is a native high-performance Windows 11 gaming application built on OBS Studio 33.0.1, Qt6, C++20, libobs, and FFmpeg. While earlier milestones established hardware encoder support (AMD AMF AV1, NVIDIA NVENC, Intel QSV), rock-solid Replay Buffer recording, Smart Clips, and standalone distribution, the user interface retained elements of technical configuration docks and rudimentary stylesheets.

**Milestone M4-F** transforms PlayTape into a premier 2026 gaming companion application (rivaling platforms like Steam, Medal.tv, and NVIDIA App, while adhering strictly to Windows 11 Fluent 2 design principles). The design eliminates technical visual debt, replacing dense control grids with purposeful, high-contrast, game-first ergonomics.

### Core Tenets
1. **Zero Distraction, Instant Action**: Gamers focus on their gameplay. The primary action—saving a highlight or reviewing the last moment—requires zero cognitive load.
2. **Native Performance & Respect for GPU**: The UI is purely native Qt6 C++ with hardware-accelerated rasterization. No webviews, Chromium instances, or heavy GPU shaders. Studio preview remains off by default during active gameplay to maximize in-game FPS.
3. **Harmonious 2026 Dark Palette**: A cohesive dark gaming theme based on deep space backgrounds (`#0D1017`), elevated surfaces (`#171C27`, `#1D2431`), and an electric Iris purple accent (`#8178FF`).
4. **Vector Fidelity**: All iconography is rendered procedurally via `QPainter` vector paths, eliminating OS-dependent emoji fallbacks and low-resolution raster artifacts.

---

## 2. Design Tokens & Foundations

### 2.1 Color Palette

| Token Name | Hex Value | Semantic Role |
| :--- | :--- | :--- |
| `color-bg-base` | `#0D1017` | Window background, deepest foundation layer |
| `color-surface-card` | `#171C27` | Primary cards, content panels, tab containers |
| `color-surface-elevated`| `#1D2431` | Hovered surfaces, dropdown popups, dialog backgrounds |
| `color-surface-interactive`| `#232B3A` | Button backgrounds (secondary), input fields, list items |
| `color-border-subtle` | `#2B3545` | Hairline dividers, card outlines, control borders |
| `color-border-focus` | `#8178FF` | Active focus rings, highlighted controls |
| `color-accent-primary` | `#8178FF` | **Iris Purple**: Primary CTA buttons, active tab indicators, branding |
| `color-accent-hover` | `#9690FF` | Primary button hover state |
| `color-accent-pressed` | `#6860DC` | Primary button active/pressed state |
| `color-accent-subtle` | `rgba(129, 120, 255, 0.15)` | Badges, selected item background tint |
| `color-text-primary` | `#F3F5FC` | Headings, active values, button labels |
| `color-text-secondary` | `#B0BACC` | Body text, form labels, secondary descriptions |
| `color-text-muted` | `#8390A5` | Footnotes, hotkey hints, inactive meta tags |
| `color-status-success` | `#38D6A2` | Active buffer, successful save feedback, healthy connection |
| `color-status-warning` | `#F0BE62` | Replay starting, partial capture, pending update |
| `color-status-danger` | `#F16B7A` | Stopped state, deletion warnings, error notifications |

### 2.2 Typography Scale

The typographic system utilizes Windows 11 native font families:
`"Segoe UI Variable Display"`, `"Segoe UI Variable Text"`, `"Segoe UI"`, `system-ui`, `sans-serif`.

| Style Name | Size | Weight | Line Height | Usage |
| :--- | :--- | :--- | :--- | :--- |
| **Headline Display** | `26px` | 800 (Bold) | `32px` | View headers, Active Game Title |
| **Section Title** | `18px` | 700 (Bold) | `24px` | Card headers, Library header, Dialog titles |
| **Card / Item Title**| `15px` | 600 (SemiBold)| `20px` | Clip titles, settings section headers |
| **Body Regular** | `13px` | 500 (Medium) | `18px` | Primary UI controls, comboboxes, body text |
| **Caption / Meta** | `11px` | 600 (SemiBold)| `14px` | Duration badges, hotkey pills, timestamps, tags |

### 2.3 Spacing & Elevation Scale

- **Base Unit**: `4px`
- **Spacing Steps**: `4px`, `8px`, `12px`, `16px`, `20px`, `24px`, `32px`.
- **Corner Radii**:
  - `6px`: Badges, status pills, small utility buttons.
  - `8px`: Primary and secondary buttons, input fields, comboboxes, sliders.
  - `12px`: Cards, group boxes, list containers.
  - `16px`: Dialog windows, full overlay hero containers.
- **Elevation**:
  - `Flat`: Embedded in canvas or rail (`#0D1017`).
  - `Level 1`: Resting cards (`#171C27`, border: 1px solid `#2B3545`).
  - `Level 2`: Hovered card / Modal dialog (`#1D2431`, border: 1px solid `#3B485E`).

---

## 3. Component Architecture

### 3.1 Button Variants

1. **Primary Action (`.PlayTapePrimaryBtn`)**:
   - Background: Iris `#8178FF`, Hover: `#9690FF`, Pressed: `#6860DC`.
   - Text: `#FFFFFF`, Weight: 700, Border-radius: `8px`.
   - Used for: "Zapisz klip", "Uruchom bufor", "Eksportuj klip".
2. **Secondary Action (`.PlayTapeSecondaryBtn`)**:
   - Background: `#1D2431`, Border: 1px solid `#2B3545`, Hover: `#283244`.
   - Text: `#E2E8F0`, Weight: 600, Border-radius: `8px`.
   - Used for: "Otwórz folder", "Wycisz", "Filtruj", "Diagnostyka".
3. **Danger Action (`.PlayTapeDangerBtn`)**:
   - Background: `rgba(241, 107, 122, 0.15)`, Border: 1px solid `#F16B7A`.
   - Hover: `#F16B7A`, Hover Text: `#FFFFFF`.
   - Text: `#FCA5A5`, Weight: 600.
   - Used for: "Przenieś do Kosza", "Usuń profil".
4. **Navigation Rail Button (`.PlayTapeNavBtn`)**:
   - Left sidebar items: transparent background with smooth hover (`#1D2431`).
   - Active state: background `#1D2431`, left vertical accent pill (Iris `#8178FF`, width: 4px), text `#FFFFFF`.

### 3.2 Badges & Status Indicators

- **Replay Active**: Green dot `●`, text `Bufor aktywny (60s)`, subtle green tint (`rgba(56, 214, 162, 0.15)`).
- **Game Detected**: Iris dot `●`, text `CS2.exe (Game Capture)`, iris tint.
- **Hotkey Badge**: High-contrast pill `[ Alt+0 ]`, text `#8178FF`, background `#171C27`, border `#2B3545`.
- **Duration Badge**: Translucent black pill (`rgba(0, 0, 0, 0.75)`), white text `00:45`, placed bottom-right of video thumbnails.
- **Resolution & Codec Pill**: Translucent pill (`rgba(0, 0, 0, 0.75)`), cyan text `AV1 1080p60`, placed bottom-left of video thumbnails.

### 3.3 Form & Interactive Controls

- **Combobox (`QComboBox`)**: Fluent style with custom styled dropdown arrow, hover glow, and elevated popup list (`#1D2431`).
- **Slider (`QSlider`)**: Sleek horizontal track (`4px` height, `#2B3545`), iris filled sub-page (`#8178FF`), smooth circular white thumb (`14px`) with iris glow on hover.
- **Toggle / Checkbox (`QCheckBox`)**: Custom rounded rectangle checkmark with Iris fill on checked state.
- **Click-to-Seek Bar (`ClickableSeekSlider`)**: Instant seek with hover cursor feedback.

### 3.4 Vector Icon System (`IconHelper`)

Procedural vector icons drawn via `QPainter` with antialiasing:
- `gamepad_icon`: Modern gamepad outline with D-pad and action buttons.
- `film_icon`: Film reel / frame with center play indicator.
- `studio_icon`: Studio sliders / layout icon.
- `settings_icon`: Precision gear outline.
- `trash_icon`: Wastebasket with hinged lid.
- `star_icon`: 5-point star (filled for favorites, outline for regular).
- `scissors_icon`: Precision trim scissors for clip editing.
- `play_icon` & `pause_icon`: Solid media control shapes.
- `folder_icon`: Folder with tab.
- `volume_icon` & `mic_icon`: Audio wave and microphone indicators.
- `refresh_icon`, `pin_icon`, `save_icon`, `filters_icon`, `chevron_down_icon`.

---

## 4. View Architecture & Specifications

### 4.1 App Shell & Top Header

```
+-----------------------------------------------------------------------------------------------+
| [PLAYTAPE •]  [● Counter-Strike 2]  [● Bufor aktywny: 60s]  [Alt+0]  |  [Zapisz klip (Alt+0)] [⋮] |
+-----------+-----------------------------------------------------------------------------------+
|  [Gry]    |                                                                                   |
|  [Klipy]  |                                 MAIN CONTENT AREA                                 |
|  [Studio] |                                                                                   |
|  [Ustaw.] |                                                                                   |
|           |                                                                                   |
|           |                                                                                   |
| [OBS] v14 |                                                                                   |
+-----------+-----------------------------------------------------------------------------------+
```

- **Top Header Bar**: Height constrained to `50px`. Eliminated the previous row of 6-7 cluttered buttons.
  - Left: Brand `PLAYTAPE` with Iris dot.
  - Center-Left: Game badge (`● CS2.exe`), Replay buffer status pill (`● Bufor aktywny: 60s`), Global hotkey badge (`[Alt+0]`).
  - Right: Single primary action button `Zapisz klip` (Iris `#8178FF`), followed by a compact `[⋮]` dropdown menu containing manual buffer controls (*Uruchom bufor*, *Zatrzymaj bufor*, *Włącz podgląd wideo*).
- **Navigation Rail**: Width `210px`.
  - Brand heading, followed by 4 spacious navigation items: `Gry`, `Klipy`, `Studio`, `Ustawienia`.
  - Bottom: `Klasyczny OBS` button and version tag `PlayTape v0.14.0`.

### 4.2 Games View

- **Waiting State (No game active)**:
  - Hero Card (`PlayTapeCard`): Centered layout with subtle Iris pulse badge: `● PlayTape czeka na grę • Auto-Replay Aktywny`.
  - Large headline: "Oczekiwanie na uruchomienie gry".
  - Clear guidance: "PlayTape automatycznie wykryje rozgrywkę i rozpocznie buforowanie powtórek w tle. Wciśnij Alt+0 w dowolnym momencie gry."
  - Action row: Quick launch / manual test button, link to Studio scene setup, link to Clip library.
- **Active Game State**:
  - Game Title (`26px Bold`), Process name, Session timer, Assigned composition profile.
  - Capture diagnostic pill: `Game Capture (Hook) • 1080p60 • AMF AV1`.
  - Big primary action: `Zapisz klip (Alt+0)`.
- **Status Dashboard Row**:
  - Column 1: Hardware Encoder card (GPU name, selected codec, RAM buffer footprint).
  - Column 2: Audio & Voice card (Game audio capture status, microphone state, volume meter preview).
- **Recent Saved Clip Card**:
  - Instant access card displaying thumbnail of the latest recorded highlight, title, timestamp, and quick buttons: `Odtwórz`, `Edytuj w PlayTape`, `Otwórz folder`.

### 4.3 Clips Library View

- **Header & Filter Bar**:
  - Title "Biblioteka Nagrań i Klipów", clip count pill (`14 klipów`), total size pill (`1.2 GB`).
  - Instant search bar with clear button.
  - Filter by Game dropdown (`Wszystkie gry`, `Counter-Strike 2`, `League of Legends`, ...).
  - Sort dropdown (`Najnowsze`, `Najstarsze`, `Najdłuższe`, `Największe`).
  - Favorites toggle button (`★ Tylko ulubione`).
  - `Otwórz folder nagrań` and `Odśwież` action buttons.
- **Clips Grid**:
  - Dynamic responsive grid: 2 columns on 1366x768, 3-4 columns on 1920x1080, up to 5 on 2560x1440.
  - Card anatomy:
    - 16:9 thumbnail with rounded corners (`8px`).
    - Top badges: Smart Clip (`⚡ SMART`), Exported (`EKSPORT`).
    - Top-right: Star toggle button for favorites.
    - Bottom badges: Resolution/Codec (`AV1 1080p60`) on bottom-left, Duration (`00:45`) on bottom-right.
    - Hover overlay: Semi-transparent dark wash with centered circular Iris Play button.
    - Details footer: Title (`14px Bold`), Game name & timestamp (`12px Muted`), quick action buttons (`Edytuj`, `Kosz`, `⋮`).

### 4.4 Clip Player & Editor

- **Native Video Player Dialog**:
  - Dark cinematic modal overlay (`#0D1017`).
  - Video viewport scaling aspect ratio accurately without black letterbox jitter.
  - Floating bottom control bar: Play/Pause toggle, Click-to-Seek slider with timecode readout (`00:15 / 00:45`), Volume slider with mute toggle, Fullscreen toggle, `Edytuj klip` shortcut.
- **Clip Editor**:
  - Integrated trimming workflow.
  - Dual-handle scrubber bar for IN and OUT trim markers.
  - Instant loop playback of trimmed region.
  - Export presets: `Oryginalna jakość (Direct Copy)`, `Zoptymalizowany dla Discord (8 MB / 25 MB)`, `Wysoka jakość 1080p`.
  - Progress bar with percentage and estimated time remaining during export.

### 4.5 Studio View & Audio Mixer

- **Studio Splitter Architecture**:
  - Canvas area on the left/center, Sources and Scene inspector on the right.
  - Top Bar: Profile switcher (`Scena CS2`, `Scena LoL`, etc.), `Zapisz profil`, `Diagnostyka scen`.
  - Canvas Editor: Default state has GPU preview suspended with a clean placeholder:
    > "Podgląd sceny wstrzymany (oszczędzanie zasobów GPU) • Przechwytywanie gry działa w tle z pełną wydajnością."
    > Button: `[Włącz podgląd w Studio]`.
- **Audio Mixer Card**:
  - Multi-track mixer: Desktop Audio, Microphone, Game Process Audio.
  - High-precision volume faders with `0-200%` gain boost slider.
  - Peak LED meter with green (-60 to -12 dB), yellow (-12 to -3 dB), red (-3 to 0 dB).
  - Quick mute button with status color change.

### 4.6 Settings View

- Clean 2-column layout:
  - Left: Category navigation (`🎥 Nagrywanie`, `🔊 Dźwięk`, `⌨ Skróty klawiszowe`, `⚡ Smart Clips`, `⚙ Aplikacja`, `🛠 Aktualizacje i diagnostyka`).
  - Right: Scrollable cards grouped logically.
- High-contrast switch toggles and clear descriptive captions explaining each setting's impact on game performance.

---

## 5. Responsive Breakpoint Guidelines

| Viewport Width | Navigation Rail | Grid Columns | Top Header Elements |
| :--- | :--- | :--- | :--- |
| **1366 × 768** (Min) | 190px | 2 columns | Compact game pill, hotkey badge, primary button, overflow `⋮` |
| **1920 × 1080** (Standard) | 210px | 3 to 4 columns | Full game pill, capture pill, replay pill, hotkey badge, primary button |
| **2560 × 1440+** (Ultrawide/4K) | 230px | 4 to 5 columns | Expanded telemetry, all pills, prominent recording status |

---

## 6. Implementation Summary

All components specified in this document are implemented natively using Qt6 C++ and libobs without external web runtimes. Stylesheets are centralized in `workspace_theme.hpp`, vector icons in `icon_helper.hpp`/`.cpp`, and window orchestration in `playtape_workspace.cpp`.
