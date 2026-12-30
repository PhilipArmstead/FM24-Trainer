# Builds the DLL in release mode, embeds a stripped copy of it in the trainer, and writes
# bin\fm24-trainer.exe. Intermediate files go to bin\obj\.

# Without CmdletBinding, PowerShell would silently ignore an argument.
[CmdletBinding()]
param()

. "$PSScriptRoot\common.ps1"

$protocol = Get-Content -Raw (Join-Path $Root 'src\defines\protocol.h')
$version = [regex]::Match($protocol, '#define TRAINER_VERSION L"([0-9.]+)"').Groups[1].Value
if (-not $version) {
	throw 'build: cannot read TRAINER_VERSION from src\defines\protocol.h'
}

$outDir = Join-Path $Root 'bin'
$objDir = Join-Path $outDir 'obj'
New-Item -ItemType Directory -Force $objDir | Out-Null
$flags = @('-std=c17', '-O3') + $Warnings + $Defines + "-I$Root\src"
$release = @('-flto', '-Wl,--gc-sections')
$common = Get-Sources @('src\common')

# The DLL. Static, as fm.exe has neither libunwind nor winpthread to offer it. It exports
# nothing.
$dllName = "fm24-trainer-$version.dll"
$dll = Join-Path $objDir $dllName
Invoke-Native 'clang' ($flags + (Get-Sources @('src\dll')) + $common +
	@('-shared', '-static', '-o', $dll, '-lwinmm', '-Wl,--exclude-all-symbols') + $release)
# Older versions' DLLs are never embedded again.
Get-ChildItem -Path $objDir -Filter 'fm24-trainer-*.dll' |
	Where-Object { $_.Name -ne $dllName } |
	Remove-Item

# The trainer carries a stripped copy of the DLL as a resource and extracts it before injecting it,
# so a release is the one executable.
$embedded = Join-Path $objDir 'embedded.dll'
Invoke-Native 'llvm-strip' @('--strip-unneeded', '-o', $embedded, $dll)
$resourceScript = Join-Path $objDir 'trainer.rc'
$manifest = Join-Path $Root 'src\trainer\trainer.manifest'
Set-Content -Encoding Ascii -Path $resourceScript -Value @(
	'#include "defines/resources.h"'
	"IDR_TRAINER_DLL RCDATA `"$($embedded -replace '\\', '/')`""
	"1 24 `"$($manifest -replace '\\', '/')`""
)
$resources = Join-Path $objDir 'trainer.res.o'
Invoke-Native 'llvm-windres' @("-I$Root\src", '-O', 'coff', '-i', $resourceScript, '-o', $resources)

$exe = Join-Path $outDir 'fm24-trainer.exe'
Invoke-Native 'clang' ($flags + (Get-Sources @('src\trainer')) + $common + $resources +
	@('-municode', '-mwindows', '-static', '-o', $exe) + $release + $Libraries)

# What a release must hold: a DLL that exports nothing, embedded whole in the trainer.
$dllSections = (& llvm-objdump -h $embedded) -join "`n"
if ($LASTEXITCODE -ne 0 -or $dllSections -match '\.edata') {
	throw "build: $dllName must not export symbols"
}
$exeSections = (& llvm-objdump -h $exe) -join "`n"
$rsrc = [regex]::Match($exeSections, '\.rsrc\s+([0-9a-fA-F]+)')
if ($LASTEXITCODE -ne 0 -or -not $rsrc.Success -or
	[Convert]::ToInt64($rsrc.Groups[1].Value, 16) -lt (Get-Item $embedded).Length) {
	throw 'build: the DLL is not embedded in fm24-trainer.exe'
}

Write-Output "built $exe (DLL version $version)"
