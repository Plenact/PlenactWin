# Daily moods

Open **Account & Settings** from the Application menu's **System** submenu or from your sidebar profile.
It contains **Appearance - Daily moods**. Follow the day uses the PC's local
clock; a fixed Morning, Day, Evening, or Night selection ignores the time. Automatic boundaries
are Morning 06:00, Day 10:00, Evening 17:00, and Night 21:00. Night continues across midnight.
The existing minute timer checks for clock, timezone, and date changes while the app is open.

Expand a mood to customize its start time (24-hour HH:mm), two background colors using swatch buttons and native visual color pickers,
window-title phrase, and up to twenty subtitles (one per line). Boundaries must stay
in Morning, Day, Evening, Night order. Each subtitle can contain up to 240 characters and each
window phrase up to 160. The app appends ` | Plenact` to the window phrase. The Board/context
title remains unchanged. One subtitle is chosen per local date and mood, without rotating while
you work.

**Preview this mood** temporarily applies that phase regardless of the clock. **Preview selected
setting** previews the automatic/fixed choice. **Reset this mood** restores that editor's preset;
**Reset all moods** restores all four presets and Follow the day. Reset values remain drafts and update the visible color swatches.
Save writes the complete account/settings draft; Cancel discards it and restores saved appearance.
Preview does not alter the workspace or what Export User Data captures.

The visual pickers expose a color spectrum, adjustment slider, preview, and an editable
**RGB hex** field for precise #RRGGBB values. Separate numeric RGB channel fields and alpha
controls are hidden. Color selections remain draft values until Save. Existing
#RRGGBB storage and export values are retained for compatibility.

The backdrop transitions over 800 ms when Windows animations are enabled; first launch and
disabled animations apply colors immediately. The header uses the first color as a solid background; its text uses green, black, or white
ink to maintain at least 4.5:1 contrast. Cards, navigation, dialogs, and working surfaces retain their established
light presentation; Night is a subdued backdrop and header, rather than a complete dark theme.

Preferences are an optional `daily_appearance` object in Windows store_version 1, containing
`mode` (0 automatic; 1-4 fixed) and four ordered `moods` with `start_minute`, `first_color`,
`last_color`, `title`, and `subtitles`. Older workspaces receive defaults without changing their
Boards. Invalid explicit settings fail store verification instead of silently losing customization.
Native user-data ZIP exports include saved preferences in workspace.json. This is a Windows-local
extension; matching iOS behavior or cross-platform import compatibility is not implied.

Verification covers schedule boundaries, midnight wrap, fixed selections, round-trip persistence,
older stores, invalid settings, and export retention in the native workspace/export tests.

## Quieter title-bar companion colors

The window title bar uses a separate neutral frame for each preset: Morning warm ivory
(`#F4ECE5`), Day soft cream (`#F0EDE4`), Evening warm gray (`#DED5CE`), and Night charcoal
green (`#202C2C`). The main workspace header and background retain the selected mood colors.

For customized background palettes, the title bar derives a light or dark neutral with a 15%
tint from the background start color. Its title, Application menu icon, and native caption
buttons use independently selected contrasting ink. Wording/time changes alone keep the preset
companion color. This is derived presentation, with no extra saved preference or export field.
