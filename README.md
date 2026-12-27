# File Operation Styler

Customize copy, move, delete and recycle dialogs in Windows 11. Windows handles the file operations, conflicts and errors.

![File Operation Styler](images/file-operation-styler.png)

## What's new in 1.6.0

**New features**

- Styled transfers to and from Android and compatible MTP devices.
- Optional Windows accent color synchronization.
- Mica and Mica Alt background effects.

**Improvements**

- Better handling of long filenames and folder locations.
- Improved text readability and color customization.
- More reliable stacked transfers and conflict dialogs.
- Improved compatibility with older Windows 11 builds.

[Full changelog](https://github.com/digart11/File-Operation-Styler/blob/master/CHANGELOG.md)

## Interactive controls

Click the progress circle to pause or resume a supported operation. Expand **More details** to see the speed graph. Windows decides which transfers share a window. Stacked rows scroll when space runs out.

![Progress and transfer controls](images/file-operation-styler-controls.png)

[Compare the default and styled dialogs](https://github.com/digart11/File-Operation-Styler/blob/master/images/file-operation-styler-compare.png)

## Android and MTP

Copy files to or from a compatible device in Explorer. Portable transfers show progress and Cancel. Pause, speed and time estimates are unavailable in this view.

![Portable transfer with example names](images/file-operation-styler-portable.png)

## Appearance

Under **Customization**, enable **Follow Windows accent color** to match Windows. A manual **Colors > Accent** setting takes priority.

For **Frosted Glass**, choose Windows Acrylic, Custom Blur, Mica or Mica Alt. The Mica options are previews and require Windows backdrop support.

![File Operation Styler themes](images/file-operation-styler-themes-1.2.png)

## Compatibility

- Windows 11 x64. Support varies by Windows build and device. Some 23H2 and LTSC layouts may keep the native dialog.
- For compatible third-party file managers, add `OneCommander.exe` or `FPilot.exe` under **Advanced > Custom process inclusion list** and restart the app. Support is experimental.

[GitHub](https://github.com/digart11/File-Operation-Styler) · [Report an issue](https://github.com/digart11/File-Operation-Styler/issues) · [GPL-3.0](https://github.com/digart11/File-Operation-Styler/blob/master/LICENSE)

## Credits

Author — [digART](https://github.com/digart11)

Contributor — [steveji2021](https://github.com/steveji2021) · Mica, accent colors and path improvements

Acknowledgments — [Rooock-roll](https://github.com/Rooock-roll) · Windows 11 23H2 compatibility research
