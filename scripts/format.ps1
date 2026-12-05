# Formats src\ and tests\ in place. With --check, changes nothing and fails on unformatted files.
# Usage: format.ps1 [--check]

param([string]$Option = '')

. "$PSScriptRoot\common.ps1"

switch ($Option) {
	'' { $mode = @('-i') }
	'--check' { $mode = @('--dry-run', '--Werror') }
	default {
		[Console]::Error.WriteLine('usage: format.ps1 [--check]')
		exit 2
	}
}

# .clang-format uses BreakBeforeCloseBracketFunction, which older versions reject.
$version = (& clang-format --version) -join ''
$major = [regex]::Match($version, 'version (\d+)').Groups[1].Value
if (-not $major -or [int]$major -lt 22) {
	throw "format: clang-format 22 or newer is required, found: $version"
}

$files = Get-ChildItem -Path (Join-Path $Root 'src'), (Join-Path $Root 'tests') -Recurse -Include '*.c', '*.h' |
	ForEach-Object { $_.FullName }
Invoke-Native 'clang-format' ($mode + $files)
