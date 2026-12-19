# SPDX-License-Identifier: GPL-3.0-or-later
# Sends one job to the loaded DLL's pipe and prints its result line, for jobs the trainer's window
# has no control for (e.g. the inject_shout test). The trainer must have loaded this version's DLL
# (click any of its buttons first).
#
#   .\scripts\send-job.ps1 "command=inject_shout" "shout=64" "tick=12000"
param(
	[Parameter(Mandatory = $true, ValueFromRemainingArguments = $true)][string[]]$Lines
)
$ErrorActionPreference = 'Stop'

$protocol = Get-Content (Join-Path $PSScriptRoot '..\src\defines\protocol.h') -Raw
if ($protocol -notmatch 'TRAINER_VERSION L"([^"]+)"') {
	throw 'cannot find TRAINER_VERSION in src/defines/protocol.h'
}
$pipe = New-Object System.IO.Pipes.NamedPipeClientStream('.', "FM24Trainer_$($Matches[1])", [System.IO.Pipes.PipeDirection]::InOut)
try {
	$pipe.Connect(5000)
	$pipe.ReadMode = [System.IO.Pipes.PipeTransmissionMode]::Message
	$job = [System.Text.Encoding]::UTF8.GetBytes((($Lines -join "`n") + "`n"))
	$pipe.Write($job, 0, $job.Length)
	$pipe.Flush()
	$reply = New-Object System.IO.MemoryStream
	$chunk = New-Object byte[] 512
	do {
		$read = $pipe.Read($chunk, 0, $chunk.Length)
		$reply.Write($chunk, 0, $read)
	} while ($read -gt 0 -and -not $pipe.IsMessageComplete)
	[System.Text.Encoding]::UTF8.GetString($reply.ToArray())
} finally {
	$pipe.Dispose()
}
