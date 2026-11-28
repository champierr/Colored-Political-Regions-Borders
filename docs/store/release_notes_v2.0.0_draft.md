# CPR&B 2.0.0 — draft, not published

Large mods no longer need the fixed 320-center / 96-faction shader layout.
The dynamic renderer keeps all recognized centers and their actual faction colors
in a GPU data texture. It does not discard villages or combine excess owners into
a fallback color. Available memory and graphics hardware remain practical limits.

## Updating from 1.x

Close Warband, run the new patcher, select your existing mod and click
**Install / Update**. Do not manually uninstall first or copy DLLs yourself.
The patcher prepares the update on copies and automatically installs the runtime
beside `mb_warband.exe`. If detection fails, use **Game folder...** once.

The original mod backups are retained across the upgrade. Existing DLLs are
backed up before replacement. Uninstall restores the originals when the last
patched mod stops using the shared runtime. Externally modified files or damaged
backups stop the operation rather than being overwritten. Keep both backup folders.

## Validation status

- Native BVH nearest-two results matched an exhaustive reference search at up to
  10,000 centers, including unique owners beyond the previous palette limits.
- Both D3D9 effect variants compile with D3DCompiler_47.
- Automated parameter and file-transaction tests cover 371/101 data, updates,
  shared runtime use, external DLL edits, corrupted backups and simulated failures.
- The actual 1.2.0 code was installed, upgraded and uninstalled in a file-level
  regression; original mod files and previous DLL bytes were restored exactly.
- **Still required before release:** real in-game rendering, performance,
  captures/ownership changes, Ctrl+1/Ctrl+2, save loading, device reset/Alt-Tab,
  other DLL compatibility and antivirus scanning of the final packaged EXE.

No Defender/SmartScreen compatibility guarantee is made. The build does not
disable protection or install exclusions. An unsigned binary may still receive
a warning despite its clean, inspectable source.

Existing project history and contributor credits are retained.
