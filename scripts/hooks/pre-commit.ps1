# Rejects the commit unless the content being committed builds and is correctly formatted.

. "$PSScriptRoot\..\common.ps1"

# Check an export of the index, so unstaged edits cannot hide a problem in what is being committed.
$work = Join-Path ([IO.Path]::GetTempPath()) "fm24-trainer-pre-commit-$PID"
try {
	Invoke-Native 'git' @('checkout-index', '--all', "--prefix=$($work -replace '\\', '/')/")
	& "$work\scripts\build.ps1" debug
	& "$work\scripts\format.ps1" --check
} finally {
	Remove-Item -Recurse -Force -ErrorAction SilentlyContinue $work
}
