# FM24 Trainer

This trainer comprises two parts:

- an embedded, injectable DLL, which calls internal FM 24 functions and,
- the trainer, a Windows app which triggers said functions when you ask it to.

The trainer carries the DLL inside itself: when you use it, it extracts the DLL
to `%LOCALAPPDATA%\fm24-trainer\`, loads it into the running `fm.exe` and sends
it jobs over a named pipe. The DLL writes its log, `fm24-trainer.log`, next to
itself.

It works with the FM24 Steam build with PE timestamp 1744804480 and the Epic
Games build with timestamp 1744804949. The DLL checks the build and the code of
every game function it calls before it does anything, and refuses to run if
either differs.

# Requirements

## Windows

You will need MSYS2's CLANG64 environment, with these packages:

`pacman -S git mingw-w64-clang-x86_64-clang mingw-w64-clang-x86_64-clang-tools-extra mingw-w64-clang-x86_64-cmake mingw-w64-clang-x86_64-ninja mingw-w64-clang-x86_64-pkgconf`

The scripts expect it at `C:\msys64` and run in Windows PowerShell 5.1 or
PowerShell 7. CLANG64 has no clang-tidy, so `tidy.ps1` uses the first one on
`PATH` (e.g. from the LLVM installer).

# Getting started

1. Start FM24, load a save and leave the game idle (not processing).
2. Run `fm24-trainer.exe` and click **Hold training talks**.

Every player under contract with your club (U21 and U18 players included) gets
the training talk the game is predicted to accept, as the quick chat on the
training screen would hold it. The table shows each player's talk and how they
replied. Players the game offers no talk to right now are skipped.

Don't attach a debugger or Cheat Engine breakpoints to the game functions the DLL
calls: the DLL refuses to run when it finds a breakpoint, and a debugger holding
the game while the DLL loads makes the trainer time out.

# Development

You will need to enable the git hooks by running the following:

`git config core.hooksPath scripts/hooks`

The pre-commit hook builds the app and checks its formatting. The pre-push hook
builds the app and tests in relwithdebinfo and release mode, runs the tests and
runs clang-tidy, on every commit the remote does not have yet.

## Versioning

**Bump `TRAINER_VERSION` in `src/defines/protocol.h` every time the DLL
changes.** A DLL can't be unloaded from `fm.exe`, and Windows identifies a
loaded DLL by its path, so a rebuilt DLL with the same version is never loaded:
the game keeps running the old one. The version is part of the DLL's file name
and its pipe's name, so a new version loads next to the old one, which idles
until the game exits. Old versions can be deleted from
`%LOCALAPPDATA%\fm24-trainer\` once the game has exited.

## Building

These accept a mode of `relwithdebinfo` (the default), `release` or `debug`, and
write to **./bin/{mode}/**.

- `.\scripts\build.ps1 debug` builds the app. A release build also checks that
  the DLL exports nothing and is embedded in the trainer.
- `.\scripts\test-build.ps1 debug` builds the tests, which you can then run with
  `.\bin\debug\fm24-trainer_test.exe`.

If PowerShell refuses to run scripts, run them with
`powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1`.

## Checking

- `.\scripts\format.ps1` formats the source files. Add `--check` to report
  problems without changing anything.
- `.\scripts\tidy.ps1` runs clang-tidy.

# Licence

GPL-3.0-or-later; see `LICENSE`. Parts of the code come from the FM24 match
harness, under the same licence.
