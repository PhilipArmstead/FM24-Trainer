# Compiles and links the tests with the DLL's and the trainer's code into
# bin\fm24-trainer_test.exe.

# Without CmdletBinding, PowerShell would silently ignore an argument.
[CmdletBinding()]
param()

. "$PSScriptRoot\common.ps1"

$outDir = Join-Path $Root 'bin'
New-Item -ItemType Directory -Force $outDir | Out-Null

# The entry points are left out: the test runner in tests\test.c has its own main.
$sources = (Get-Sources @('tests', 'src\common')) + (Get-Sources @('src\dll', 'src\trainer') @('main.c'))
$flags = @('-std=c17', '-O3') + $Warnings + $Defines + "-I$Root\src"
Invoke-Native 'clang' ($flags + $sources +
	@('-static', '-o', (Join-Path $outDir 'fm24-trainer_test.exe')) + $Libraries)
