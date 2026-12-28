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

`pacman -S git mingw-w64-clang-x86_64-clang mingw-w64-clang-x86_64-clang-tools-extra`

The scripts expect it at `C:\msys64` and run in Windows PowerShell 5.1 or
PowerShell 7. CLANG64 has no clang-tidy, so `tidy.ps1` uses the first one on
`PATH` (e.g. from the LLVM installer).

# Getting started

1. Start FM24, load a save and leave the game idle (not processing).
2. Run `fm24-trainer.exe` and pick a page in the sidebar: **Club**,
   **Training**, **Match** or **Manager**. **Help** says what each control does.

The bar at the bottom of the window shows how the last action went. If it shows
an error, in red, click it to open the DLL's log.

## Club

Tick **Perfect youth intake** to give every club a human manages a perfect
youth intake. Other clubs' intakes are unchanged. Each such club gets:

- as many intake players as the game allows (25, minus any candidates it
  already holds);
- the best quality tier for every player, with PA 170–200 and the best CA the
  game would give for that PA;
- 20 in every personality attribute (Controversy 1), Determination,
  Consistency, Important Matches and Versatility 20, and Injury Proneness and
  Dirtiness 1. Neither the head of youth development nor nationality can change
  these;
- the hidden "late developer" mark: growth runs 1–4 years later (set by the
  player's id), with a one-off chance of a late jump from age 26. The head of
  youth development rates late developers on current ability, so the intake
  shows them at about 2 stars of potential;
- every attribute shaped by the best multiplier any archetype has;
- a 5-star preview graded A, showing the exact player count.

Tick it before your club's preview day, about three months before the intake:
the number of players and their tier are fixed then. It patches the game's code
until you untick it or the game exits. Tick it again after changing club.

Tick **Max match experience** to give every player at a club a human manages
match experience 150 (the top band the monthly development reads) and ability
cap tier 5 (no cap on current ability growth). The values are rewritten every 5
seconds while the game is idle, so new signings get them too, and the monthly
reset of match experience is undone. A player who leaves those clubs gets 1 for
both. It lasts until you untick it or the game exits; unticking it leaves the
values as they are.

To have sons in your next youth intake, type how many (1 to 25) under **Sons in
the next intake** and click **Make my sons**. The trainer counts the incoming
players who are your sons already and makes up the difference: the best quality
tier first, then players who share your nationality. It never undoes any, and
it leaves alone a player who is already someone else's son or brother.

Use it between your club's preview day and intake day, while the game holds the
incoming players. The game makes them your sons itself on intake day, with your
surname and nationality; their ability doesn't change. You must manage the
club's first team. Save first: only reloading undoes it.

## Training

Click **Hold training talks** to talk to your players. Every player under
contract with your club (U21 and U18 players included) gets the training talk
predicted to get a positive reply, as the quick chat on the training screen
would hold it. The table shows each player's talk and how they replied. Players
the game offers no talk to right now are skipped, and so are those who would
question or reject every talk: a questioned talk changes neither morale nor
their relationship with you.

To give a team the same training week for the rest of the season, pick it in
the team list (opening the list loads every team with players at a club a human
manages, e.g. "Aston Villa", "Aston Villa U21") and click **Copy to rest of
season**. The team's schedule for the week of today is copied onto every later
week that starts before its season ends, replacing their schedules. As with the
training calendar's paste, the week's match sessions are left out and the game
fits each week's sessions around its own fixtures. If the game holds no
schedule for this week yet, open the team's training calendar first.

## Match

Click **Predict ending** while watching a match to see how it ends if
nothing else changes: the score, yellow and red cards, and players injured off
for each side. The game keeps a match as its kick-off plus every change made
since (shouts, substitutions, team talks, yours and the AI's) and replays it
exactly; the trainer copies that record each time a change is applied, replays
it up to that change in the background and, when you click, plays only the rest
of the match. The recording starts when the trainer's DLL is
loaded, so click any button before kick-off; otherwise the match is recorded
from its next change.

To find a shout that changes the ending, pause the match in play and click
**Search**. The trainer tries each of the eight team shouts at
every later time from a match minute ahead (16 minutes apart first, then ever
finer, down to 15 seconds), plays each future to the end on all but one of your
processor's threads, and lists the best 200 futures that meet every ticked goal,
best result first, under a "No shout" row with the ending as things stand. Tick
or untick a goal at any time, during the search or after it, to filter the list
without searching again; with none ticked it lists any future:

- **Better result**: a better goal difference than with no shout or talk.
- **No injuries**, **No cards**: none for your side after the shout or
  talk.
- **Opposition injury**: at least one opposition player goes off injured after
  the shout.

A search started in the first half tries only times before half-time and plays
each future only to half-time, so the goals and the list go by the half-time
score, cards and injuries: your team talk changes everything after it. If no
time is left before half-time, the trainer says so; search again in the second
half.

To choose a team talk, click **Search** while the game shows its team talk
screen, before kick-off or at half-time. The trainer tries every gesture and
statement the game offers there for the whole team, and lists them the same way
under a "No talk" row. Talks before kick-off are played to half-time (your
half-time talk changes the rest), those at half-time to the end. Pick a row to
read its talk in full above the list, then give it yourself on the game's
screen, to the whole team (**Room**) and with exactly that gesture and statement.
Statements with the same effect are listed once, under the first of them. Any
other change made with the talk (tactics, substitutions, talks to single
players, your assistant's changes) leads to a different match, so make those
at another time.

Pick a row (the "No shout" one too) to see that match beside the list, as the
game's match screen would show it: shots, xG, corners, fouls, cards, passes and
possession, then the goals, assists, cards and injuries with their minutes,
those already played included.

Pick a shout and click **Apply** (the button names the shout and its time)
while the match is still paused: the trainer gives that shout at that exact time
once you resume. Applying another before then replaces it. A change made after
the search started (yours or the AI's) makes the list stale; search again. Turn
off your assistant's in-match changes while you use it.

## Manager

Click **Check vacancies** to list every manager's job in the Job Centre that
nobody holds, at clubs and nations, and whether it would accept you. The trainer
asks the game's own rules and never applies for you. The jobs that would accept
you come first, then those it is too early to judge, then the rest, the closest
first. Other kinds of job aren't listed.

- **Your score** comes mostly from your reputation, ability and Manager
  aptitude, with the bonus the game gives for applying.
- **Score to beat** is, for a club, its fifth-best listed candidate or its own
  minimum, whichever is higher; for a nation, its best candidate.
- **Yes** at a club puts you on its shortlist, which it offers the job to from
  the top down.
- **Maybe** means the club hasn't listed its candidates yet: check again in a few
  days.

The score to beat can change until the job is filled.

## Debuggers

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
