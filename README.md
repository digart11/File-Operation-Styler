# File Operation Styler

A modern, customizable replacement for the standard Windows 11 file operation window.

Redesigned copy, move, delete, and recycle dialogs with circular progress indicators, interactive controls, customizable themes, glass effects, and detailed transfer information — while preserving native Windows file operation behavior.

![File Operation Styler](images/file-operation-styler.png)

## What's new in 1.5.0

**New feature**

- Customizable inner circle border with Solid, Dashed, and Animated styles.
- Adjustable thickness, spacing, segment count, gap, opacity, and rotation speed.

  Available under **Settings > Customization > Progress style > Inner circle border**.

**Improvements**

- Added a compatibility fallback for affected Windows 11 LTSC 24H2 builds.
- Independent animation for simultaneous file operations.
- Improved rendering and animation lifecycle testing.

See the [complete changelog](https://github.com/digart11/File-Operation-Styler/blob/master/CHANGELOG.md) for the full release history.

### Interactive Controls

![File Operation Styler interactive controls](images/file-operation-styler-controls.png)

Click the large progress circle to pause or resume an operation. Optional settings allow you to hide the smaller control buttons and title-bar percentage for a cleaner appearance.

### Default vs File Operation Styler

![Default vs File Operation Styler](images/file-operation-styler-compare.png)

### Themes

![File Operation Styler Themes](images/file-operation-styler-themes-1.2.png)

## Features

- Modern copy, move, delete, and recycle operation dialogs
- Circular overall progress indicator
- Customizable inner circular border with optional animation
- Individual current-file progress bar
- Transferred size, remaining items, speed, and estimated time
- Transfer speed graph in More Details view
- Multiple simultaneous operations with automatic vertical scrolling
- Interactive Pause / Resume control in the large progress circle
- Optional small control buttons and title-bar percentage
- Native Windows conflict and error dialogs
- Built-in themes, including Frosted Glass
- Windows Acrylic and Custom Blur glass effects
- Custom colors, fonts, text sizes, and progress thickness
- Experimental support for compatible third-party file managers

## Customization

Choose one of the built-in themes or customize the appearance to match your desktop.

Available customization options include:

- Background and accent colors
- Text colors, fonts, and sizes
- Circular and horizontal progress thickness
- Footer appearance
- Glass effects, tint, and opacity
- Inner circular border appearance and animation

### Inner circle border

Available under **Customization > Progress style**.

Choose from four border styles:

- **Off** — original progress circle appearance.
- **Solid** — a continuous inner circular border.
- **Dashed** — evenly spaced curved segments.
- **Animated dashed** — smoothly rotating curved segments.

Adjust the number of segments, gap between segments, distance from the main ring, thickness, opacity, and rotation period.

Each active file operation has its own animation. Rotation pauses when the operation is paused or hidden and resumes from its previous position.

The inner border is disabled by default.

## Using another file manager?

File Operation Styler works automatically with Windows Explorer and can also work with some third-party file managers that use compatible native Windows file operation dialogs.

To enable experimental support:

1. Open **File Operation Styler > Advanced** in Windhawk.
2. Find **Custom process inclusion list**.
3. Add your file manager's actual EXE filename, one per line.
4. Save and completely restart the file manager.

Tested examples:

- **OneCommander** — `OneCommander.exe`
- **File Pilot 0.8.5 standalone** — `FPilot.exe`

Executable names and compatibility may vary by application and version.

## Compatibility and notes

File Operation Styler changes the presentation of native Windows file operations. It does not replace the Windows file transfer engine.

Windows continues to handle copying, moving, deleting, conflicts, errors, pause, resume, and cancellation.

Tested on Windows 11 25H2 and 26H2 x64, including build 26300.9818.

Version 1.5.0 introduces a compatibility fallback for an affected Windows 11 LTSC 24H2 Shell32 build. The fallback has passed simulated runtime testing, but confirmation on the affected LTSC installation is still pending.

The mod relies on private Windows Shell presentation interfaces, so compatibility may vary between Windows builds. Unsupported presentations fall back to the native Windows UI.

Settings changes apply to new file operation windows. Operations already in progress may temporarily return to the native Windows presentation.

## Project

[GitHub repository](https://github.com/digart11/File-Operation-Styler) |
[Report an issue](https://github.com/digart11/File-Operation-Styler/issues) |
[Changelog](https://github.com/digart11/File-Operation-Styler/blob/master/CHANGELOG.md)
