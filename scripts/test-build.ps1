# Compiles and links the tests with the DLL's and the trainer's code into
# bin\{mode}\fm24-trainer_test.exe.
# Usage: test-build.ps1 [relwithdebinfo|release|debug], defaulting to relwithdebinfo.

param([string]$Mode = 'relwithdebinfo')

. "$PSScriptRoot\common.ps1"

$build = Get-BuildMode $Mode 'test-build.ps1'
$outDir = Join-Path $Root "bin\$Mode"
New-Item -ItemType Directory -Force $outDir | Out-Null

# The entry points are left out: the test runner in tests\test.c has its own main.
$sources = (Get-Sources @('tests', 'src\common')) + (Get-Sources @('src\dll', 'src\trainer') @('main.c'))
$flags = @('-std=c17') + $build.Flags + "-DDEBUG=$($build.Debug)" + $Warnings + $Defines +
	"-I$Root\src"
Invoke-Native 'clang' ($flags + $sources +
	@('-static', '-o', (Join-Path $outDir 'fm24-trainer_test.exe')) + $Libraries)
