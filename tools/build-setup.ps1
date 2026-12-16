# Baut Engine, Launcher und Setup mit Versionsnummer, lässt die Tests laufen, die ohne Spieldaten gehen, und probt
# das Setup (tools/setup-test.ps1). Derselbe Ablauf wie in .github/workflows/build.yml, damit lokal und auf GitHub
# dasselbe Setup entsteht.
#   pwsh -File tools/build-setup.ps1 [-Version 0.1.0] [-Full]
# Vorlage: re-playbook/templates/tools/build-setup.ps1 (HANDBUCH.md Abschnitt 13).
#
# Ohne -Version bleibt die zuletzt gesetzte Versionsnummer im CMake-Cache stehen (lokal praktisch); der Workflow
# gibt immer eine mit (Tag oder "dev-<commit>"). -Full lässt Tests und Setup-Probe zusätzlich gegen die Spieldaten
# laufen (nur lokal, auf GitHub gibt es keine).
param([string]$Version = "", [switch]$Full)
$ErrorActionPreference = "Stop"

# Projekt
$Project = "re-freelancer"                  # Setup: .local/bin/re-freelancer-setup.exe
$TestExe = "freelancer_test.exe"            # Testprogramm in .local/bin
$BackgroundEnv = "FREELANCER_BACKGROUND"    # Hintergrundmodus (HANDBUCH.md Abschnitt 18)

$repo = Split-Path -Parent $PSScriptRoot
$bin = Join-Path $repo ".local/bin"
if ($Version) { & (Join-Path $PSScriptRoot "build.ps1") -NoTest -Version $Version }
else { & (Join-Path $PSScriptRoot "build.ps1") -NoTest; $Version = "(Version aus dem CMake-Cache)" }
if ($LASTEXITCODE -and $LASTEXITCODE -ne 0) { throw "tools/build.ps1 fehlgeschlagen" }

$setup = Join-Path $bin "$Project-setup.exe"
if (-not (Test-Path $setup)) { throw "Setup fehlt: $setup" }

# Tests im Hintergrundmodus: kein Fenster im Vordergrund, kein Ton, keine MessageBox.
Set-Item "Env:$BackgroundEnv" "1"
$empty = Join-Path $repo ".local/no-game"
New-Item -ItemType Directory -Force $empty | Out-Null
& (Join-Path $bin $TestExe) $empty
if ($LASTEXITCODE -ne 0) { throw "$TestExe ohne Spieldaten fehlgeschlagen" }
# Spieldaten: eigenes .local/game, sonst das des Hauptarbeitsbaums (Worktrees haben keine Kopie).
$game = ""
if ($Full) {
	$game = Join-Path $repo ".local/game"
	if (-not (Test-Path $game)) {
		$game = Join-Path (Split-Path -Parent (git -C $repo rev-parse --path-format=absolute --git-common-dir)) ".local/game"
	}
	& (Join-Path $bin $TestExe) $game
	if ($LASTEXITCODE -ne 0) { throw "$TestExe mit Spieldaten fehlgeschlagen" }
}
& (Join-Path $PSScriptRoot "setup-test.ps1") -Game $game

$hash = (Get-FileHash $setup -Algorithm SHA256).Hash.ToLower()
Write-Host "Setup $Version`: $setup"
Write-Host "SHA256 $hash"
