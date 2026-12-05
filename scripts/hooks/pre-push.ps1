# Rejects the push unless every commit the remote does not have yet builds, passes its tests and
# passes tidy, in relwithdebinfo and release mode.
# Git passes the remote's name as the first argument, and one "localRef localSha remoteRef
# remoteSha" line per ref being pushed on stdin.

param([string]$Remote)

. "$PSScriptRoot\..\common.ps1"

$refs = [Console]::In.ReadToEnd() -split "`n" | Where-Object { $_.Trim() }
$work = Join-Path ([IO.Path]::GetTempPath()) "fm24-trainer-pre-push-$PID"
New-Item -ItemType Directory -Force $work | Out-Null
try {
	foreach ($ref in $refs) {
		$localSha = ($ref.Trim() -split '\s+')[1]
		# An all-zero sha means the ref is being deleted, so there is nothing to check.
		if ($localSha -notmatch '[^0]') {
			continue
		}
		# Oldest first, so the push stops at the earliest bad commit.
		$commits = @(& git rev-list --reverse $localSha --not "--remotes=$Remote")
		if ($LASTEXITCODE -ne 0) {
			throw 'pre-push: git rev-list failed'
		}
		foreach ($commit in $commits) {
			# Check an export of the commit, so the working tree and current branch cannot affect it.
			$tree = Join-Path $work $commit
			if (Test-Path $tree) {
				continue
			}
			New-Item -ItemType Directory $tree | Out-Null
			Invoke-Native 'git' @('archive', '-o', "$tree.tar", $commit)
			Invoke-Native "$env:SystemRoot\System32\tar.exe" @('-x', '-f', "$tree.tar", '-C', $tree)

			Write-Output "pre-push: checking $commit"
			foreach ($mode in 'relwithdebinfo', 'release') {
				& "$tree\scripts\build.ps1" $mode
				& "$tree\scripts\test-build.ps1" $mode
				Invoke-Native "$tree\bin\$mode\fm24-trainer_test.exe" @()
			}
			& "$tree\scripts\tidy.ps1"
		}
	}
} finally {
	Remove-Item -Recurse -Force -ErrorAction SilentlyContinue $work
}
