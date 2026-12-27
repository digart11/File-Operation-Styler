# File Operation Styler regression checks

Use Windows x64, the Windhawk compiler and the Windows SDK manifest tool. From the repository root, run the following in PowerShell.

~~~powershell
.\tests\run-transfer-viewport-tests.ps1
~~~

The script builds standalone tests in the temporary directory. Use `-CompilerRoot` and `-ManifestTool` to override the tool paths. It runs the viewport tests with and without a Common Controls v6 manifest, followed by the Common Controls compatibility checks.

The tests cover scrolling, clipping, long locations, color settings, independent animations and scaling at 100%, 125%, 150% and 200%. They leave Explorer and installed mods unchanged.

## Manual checks

- Start overlapping copies in Explorer. Check each row’s progress, Pause, Resume and Cancel. Scroll the list, resize the window and switch between compact and expanded views.
- Try a duplicate filename. Confirm Windows keeps its conflict controls accessible.
- Copy a disposable file to and from a compatible portable device. Switch applications and check the window through completion.
- Disable the test mod during a copy. Verify that Windows continues the operation and restores its native dialog.
