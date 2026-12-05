# Runs clang-tidy over every .c file in src\ and tests\. Headers are covered by HeaderFilterRegex.
# MSYS2's CLANG64 has no clang-tidy, so this uses the first one on PATH, pointed at CLANG64's
# MinGW headers.

. "$PSScriptRoot\common.ps1"

$sources = Get-Sources @('src', 'tests')
Invoke-Native 'clang-tidy' (@('--quiet') + $sources + @(
	'--', '-std=c17', '--target=x86_64-w64-windows-gnu', "--sysroot=$Clang64", "-I$Root\src",
	'-DDEBUG=1'
) + $Defines)
