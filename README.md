# FM24 Trainer

A Windows app that loads a DLL into the running `fm.exe` and has it call the
game's own functions. It works with the FM24 Steam build with PE timestamp
1744804480 and the Epic Games build with timestamp 1744804949, and refuses to
run on any other.

# Features

## Club

![The Club page](docs/club-screen.png)

- **Perfect youth intake**: gives your club the biggest youth intake the game
  allows, all with PA 170–200 and the best personalities. Tick it before preview
  day, about three months before the intake.
- **Max match experience**: keeps all your players' match experience at the top
  band, with no cap on ability growth.
- **Make my sons**: makes up to 25 players of your next youth intake your sons.
  Use it between preview day and intake day, and save first: it can't be undone.

## Training

![The Training page after holding training talks](docs/praise-training.png?v=2)

- **Hold training talks**: gives each of your players the training talk
  predicted to get a positive reply.
- **Hold form talks**: praises the recent form of each player predicted to
  accept it, and criticises those who would accept that instead and gain morale.
  The game allows it once a week per player, after about five appearances.
- **Copy to rest of season**: repeats a team's training week for the rest of its
  season, replacing the schedules already there.

## Match

- **Predict ending**: shows the final score, cards and injuries of the match you
  are watching if nothing else changes. The game replays a match exactly from
  its kick-off and the changes made since, so the trainer plays the rest of it
  in the background. Click any button in the trainer before kick-off, so that it
  records the match from the start.
- **Search for a shout**: pause the match and click **Search** to try all eight
  team shouts at every later time and list how each match would end, best result
  first. In the first half, it looks only as far as half-time.
  - Filter the list by better result, no injuries, no cards, an opposition
    injury or opposition reds.
  - Pick a row to see that match's statistics and events.
  - Click **Apply** while still paused to have the shout given at that exact
    time. Any other change to the match, yours or the AI's, makes the list
    stale, so turn off your assistant's in-match changes.

  ![The Match page with a 6-0 half-time shout picked](docs/shout.png)

  ![The game at half-time, 6-0 with the same statistics](docs/shout-result.png)

- **Search for a team talk**: click **Search** on the team talk screen, before
  kick-off or at half-time, to try every talk for the whole team. Talks before
  kick-off are played to half-time, those at half-time to the end. Give the one
  you pick yourself, to the whole team (**Room**) with exactly that gesture and
  statement, and change nothing else on that screen.

  ![The Match page listing team talks before kick-off](docs/team-talk.png)

  ![The game after the talk, 3-0 up at 18:52](docs/team-talk-result.png)

## Manager

![The Manager page after checking vacancies](docs/vacancies.png)

- **Check vacancies**: lists the vacant manager's jobs at clubs and nations, and
  whether each would accept you. It never applies for you.

## Contracts

- **Find deals**: while you are in contract talks with a player, lists the
  cheapest contract he would sign for each length, by the game's own rules. You
  type the offer in yourself.
  - **Haggle over several rounds** tells you what to offer each round so that
    his demands fall the furthest; untick it for the best deal he would sign at
    once.
  - **Offer release clauses** swaps wages for release clauses, never below the
    lowest fee you'd accept.
  - The appearances, goals and so on that bonuses are paid for start at the
    game's own estimates, and you can change them.

# Getting started

1. Start FM24, load a save and, except on the **Match** page, leave the game
   idle (not processing).
2. Run `fm24-trainer.exe` and pick a page in the sidebar. **Help** explains each
   control in full.

If the bar at the bottom of the window shows an error, in red, click it to open
the DLL's log. The DLL and its log are in `%LOCALAPPDATA%\fm24-trainer\`.

Don't attach a debugger or set Cheat Engine breakpoints on the game while you
use the trainer: the DLL refuses to run or times out.

# Development

## Requirements

You will need MSYS2's CLANG64 environment, with these packages:

`pacman -S git mingw-w64-clang-x86_64-clang mingw-w64-clang-x86_64-clang-tools-extra`

The scripts expect it at `C:\msys64` and run in Windows PowerShell 5.1 or
PowerShell 7. CLANG64 has no clang-tidy, so `tidy.ps1` uses the first one on
`PATH` (e.g. from the LLVM installer).

## Git hooks

You will need to enable the git hooks by running the following:

`git config core.hooksPath scripts/hooks`

The pre-commit hook builds the app and checks its formatting. The pre-push hook
builds the app and tests, runs the tests and runs clang-tidy, on every commit
the remote does not have yet.

## Versioning

**Bump `TRAINER_VERSION` in `src/defines/protocol.h` every time the DLL
changes.** A DLL can't be unloaded from `fm.exe`, and Windows identifies a
loaded DLL by its path, so a rebuilt DLL with the same version is never loaded:
the game keeps running the old one. The version is part of the DLL's file name
and its pipe's name, so a new version loads next to the old one, which idles
until the game exits. Old versions can be deleted from
`%LOCALAPPDATA%\fm24-trainer\` once the game has exited.

## Building

These build in release mode and write to **./bin/**.

- `.\scripts\build.ps1` builds the app, and checks that the DLL exports nothing
  and is embedded in the trainer.
- `.\scripts\test-build.ps1` builds the tests, which you can then run with
  `.\bin\fm24-trainer_test.exe`.

If PowerShell refuses to run scripts, run them with
`powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1`.

## Checking

- `.\scripts\format.ps1` formats the source files. Add `--check` to report
  problems without changing anything.
- `.\scripts\tidy.ps1` runs clang-tidy.

# Licence

GPL-3.0-or-later; see `LICENSE`. Parts of the code come from the FM24 match
harness, under the same licence.
