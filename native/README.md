# Native source

`main.cpp` is the single-file Win32 implementation. The project-root `build.bat` is the only supported build entry point; it places temporary MSVC objects in `build\` and writes the standalone program to `dist\TmpModExporter.exe`.

The scanner uses the top-level `installPath` from `%APPDATA%\TruckersMP\launcher-options.json` and a fixed allowlist matching the TruckersMP knowledge-base article. It copies every available allowlisted file; there is no per-file selection. The destination is always the current game's `mod` folder below the Windows Documents known folder. Existing `.scs` files are replaced automatically.

The main window displays the detected TMP installation path. Users can edit it and rescan, or use the folder picker. Invalid paths produce a warning and do not replace the active path; a valid path with no matching files for the selected game also produces a warning. Manually set paths are used for the current process only.

`assets/app-icon.ico` is embedded as the Windows application/window icon. `assets/load-order-one.png` and `assets/load-order-two.png` are embedded through `resources.rc` and shown in the in-app order viewer; the logo is not displayed in the main UI.
