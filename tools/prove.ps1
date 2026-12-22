# The whole way of a player in one run: build the setup, install it into an empty folder, start the game through the
# installed launcher, let the autopilot fly, let the autopilot of the story tests play the missions, uninstall.
# Unattended and silent: the game runs in background mode, nothing appears in the user's profile (setup /testroot).
#   pwsh -File tools/prove.ps1 [-Game <game folder>] [-NoBuild] [-NoStory] [-TimeFactor 8] [-MemoryMB 1500]
# The log is .local/prove.log.
# ponytail: the installed program only has the flight autopilot; the missions are flown by freelancer_test.exe of the
# same build. Move the story pilot into the program if the installed game has to play them itself.
param([string]$Game = "", [switch]$NoBuild, [switch]$NoStory, [int]$TimeFactor = 8, [int]$MemoryMB = 1500)
$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
if (-not $Game) {
	$Game = Join-Path $repo ".local/game"
	if (-not (Test-Path $Game)) {
		$Game = Join-Path (Split-Path -Parent (git -C $repo rev-parse --path-format=absolute --git-common-dir)) ".local/game"
	}
}
$Game = (Resolve-Path $Game).ProviderPath
$bin = Join-Path $repo ".local/bin"
$root = Join-Path $repo ".local/prove"
$app = Join-Path $root "app"
$logFile = Join-Path $repo ".local/prove.log"
$env:FREELANCER_BACKGROUND = "1"

function Log([string]$line) {
	$line = "{0:HH:mm:ss} {1}" -f (Get-Date), $line
	Write-Host $line
	Add-Content $logFile $line
}

function Assert([bool]$ok, [string]$what) {
	if (-not $ok) { Log "FAILED: $what"; throw "prove: $what" }
	Log "  ok: $what"
}

function Invoke-Setup([string]$folder, [string[]]$arguments) {
	$p = Start-Process (Join-Path $folder "re-freelancer-setup.exe") -ArgumentList $arguments -PassThru -WindowStyle Hidden
	$null = $p.Handle  # else ExitCode stays empty
	if (-not $p.WaitForExit(120000)) { $p.Kill($true); throw "setup not done after 120 s" }
	return $p.ExitCode
}

# Starts the installed launcher, presses Play with the autopilot set, and waits until the game says it has docked there.
# The game is the only process of this run that is ever ended, by its own id.
function Test-Flight([string]$base, [int]$seconds) {
	$out = Join-Path $root "flight-$base.txt"
	$launcher = Start-Process (Join-Path $app "re-freelancer-launcher.exe") -PassThru -WorkingDirectory $root `
		-RedirectStandardOutput $out -RedirectStandardError "$out.err" `
		-ArgumentList "-background", "-set", "-autopilot=$base", "-set", "-timefactor=$TimeFactor", "-play", "-quit"
	$null = $launcher.Handle
	Assert ($launcher.WaitForExit(60000) -and $launcher.ExitCode -eq 0) "the installed launcher presses Play"
	$id = (Get-CimInstance Win32_Process -Filter "ParentProcessId=$($launcher.Id) AND Name='freelancer.exe'").ProcessId
	Assert ([bool]$id) "the launcher started the game"
	$game = Get-Process -Id $id
	$peak = 0; $docked = $false; $clock = [Diagnostics.Stopwatch]::StartNew()
	try {
		Assert ($game.Path -eq (Join-Path $app "freelancer.exe")) "it is the installed game"
		while (-not $docked -and -not $game.HasExited -and $clock.Elapsed.TotalSeconds -lt $seconds) {
			Start-Sleep -Milliseconds 500
			$game.Refresh()
			$peak = [Math]::Max($peak, [int]($game.PrivateMemorySize64 / 1MB))
			if ($peak -gt $MemoryMB) { break }
			$docked = [bool](Select-String -Path $out -Pattern "^docked: $base\s*$" -Quiet)
		}
	}
	finally { if (-not $game.HasExited) { $game.Kill(); $game.WaitForExit() } }
	Get-Content $out | ForEach-Object { Log "  game: $_" }
	Assert ($peak -le $MemoryMB) "memory stays under $MemoryMB MB (peak $peak MB)"
	Assert $docked ("the autopilot docks at $base ({0:N0} s at time factor $TimeFactor)" -f $clock.Elapsed.TotalSeconds)
}

Set-Content $logFile "re-freelancer $(git -C $repo rev-parse --short HEAD), time factor $TimeFactor"
Log "== build the setup"
if (-not $NoBuild) {
	& (Join-Path $PSScriptRoot "build.ps1") -NoTest -Game $Game *>&1 | ForEach-Object { Add-Content $logFile "$_" }
}
Assert (Test-Path (Join-Path $bin "re-freelancer-setup.exe")) "setup built"

Log "== install into an empty folder"
if (Test-Path $root) { Remove-Item $root -Recurse -Force }
New-Item -ItemType Directory $root | Out-Null
$code = Invoke-Setup $bin "/S", "/testroot", "`"$root`"", "/game", "`"$Game`""
Assert ($code -eq 0) "setup installs (exit $code)"

Log "== start through the launcher, the autopilot flies"
Test-Flight "Li01_02_Base" 300   # the next planet, by trade lane
Test-Flight "Br01_01_Base" 600   # another system, through jump gates
$ini = Get-Content (Join-Path $app "freelancer.ini") -Raw
Assert ($ini.Contains("folder = $Game") -or $ini.Contains("folder=$Game")) "Play keeps the game folder of the setup"

if (-not $NoStory) {
	Log "== the autopilot plays the missions (freelancer_test.exe data_story)"
	& (Join-Path $bin "freelancer_test.exe") $Game data_story *>&1 | ForEach-Object { Add-Content $logFile "$_" }
	Assert ($LASTEXITCODE -eq 0) "all story cases pass"
}

Log "== uninstall"
$code = Invoke-Setup $app "/S", "/uninstall", "/testroot", "`"$root`""
Assert ($code -eq 0) "uninstall (exit $code)"
Assert (-not (Test-Path (Join-Path $app "freelancer.exe"))) "the program is gone"
Log "passed"
