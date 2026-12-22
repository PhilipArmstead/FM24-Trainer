# Shared by the build, test and check scripts: dot-source it.
#   . "$PSScriptRoot\common.ps1"

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$Root = Split-Path -Parent $PSScriptRoot

# The MSYS2 CLANG64 toolchain goes first, ahead of any other clang (e.g. an MSVC-targeting LLVM).
# shortcut: assumes MSYS2's default install location, derive it if someone installs it elsewhere.
$Clang64 = 'C:\msys64\clang64'
if (Test-Path "$Clang64\bin") {
	$env:PATH = "$Clang64\bin;$env:PATH"
}

$Warnings = @(
	'-Wall', '-Werror', '-Wextra', '-Wpedantic', '-Wshadow', '-Wstrict-prototypes',
	'-Wmissing-prototypes', '-Wconversion', '-Wno-sign-conversion'
)
$Defines = @(
	'-DUNICODE', '-D_UNICODE', '-DWIN32_LEAN_AND_MEAN', '-DWINVER=0x0A00', '-D_WIN32_WINNT=0x0A00'
)
# Windows libraries the trainer and the tests link.
$Libraries = @(
	'-luser32', '-lgdi32', '-lcomctl32', '-luxtheme', '-lshell32', '-lole32', '-luuid', '-lwinmm'
)

# The compiler flags and DEBUG value of a build mode; exits with a usage message for an unknown one.
function Get-BuildMode([string]$Mode, [string]$Script) {
	switch ($Mode) {
		'relwithdebinfo' { return @{ Flags = @('-O3', '-g'); Debug = 1 } }
		'release' { return @{ Flags = @('-O3'); Debug = 0 } }
		'debug' { return @{ Flags = @('-O0', '-g'); Debug = 1 } }
	}
	[Console]::Error.WriteLine("usage: $Script [relwithdebinfo|release|debug]")
	exit 2
}

# Every .c file under the directories (relative to the repository root), except the excluded names.
function Get-Sources([string[]]$Directories, [string[]]$Exclude = @()) {
	$files = foreach ($directory in $Directories) {
		Get-ChildItem -Path (Join-Path $Root $directory) -Recurse -Filter '*.c' |
			Where-Object { $Exclude -notcontains $_.Name }
	}
	return @($files | ForEach-Object { $_.FullName })
}

# Runs a native program, failing the script if it fails. Its stderr is not turned into errors:
# Windows PowerShell does that when its own output is redirected, as in git hooks.
function Invoke-Native([string]$Command, [string[]]$Arguments) {
	$preference = $ErrorActionPreference
	$ErrorActionPreference = 'Continue'
	try {
		& $Command @Arguments
	} finally {
		$ErrorActionPreference = $preference
	}
	if ($LASTEXITCODE -ne 0) {
		throw "$Command failed with exit code $LASTEXITCODE"
	}
}
