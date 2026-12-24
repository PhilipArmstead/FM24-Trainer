// SPDX-License-Identifier: GPL-3.0-or-later

// What the DLL (inside fm.exe) and the trainer agree on.
//
// The trainer connects to TRAINER_PIPE_NAME, writes a job of `key=value` lines as one message and
// reads the DLL's one-line outcome as the reply. The pipe has a single instance, so the DLL serves
// one trainer at a time and the others wait for it.
//
// Bump TRAINER_VERSION every time the DLL changes. Windows identifies a loaded DLL by its path and
// it can't be unloaded from fm.exe, so a rebuilt DLL needs a new file name; the old copy keeps
// serving its own, differently named pipe until the game exits.
#pragma once

#define TRAINER_VERSION L"0.5.10"
#define TRAINER_DLL_NAME (L"fm24-trainer-" TRAINER_VERSION L".dll")
#define TRAINER_PIPE_NAME (L"\\\\.\\pipe\\FM24Trainer_" TRAINER_VERSION)
#define TRAINER_LOG_FILE L"fm24-trainer.log"
// The folder in %LOCALAPPDATA% the DLL is extracted to, with its log next to it.
#define TRAINER_DIRECTORY_NAME L"fm24-trainer"
