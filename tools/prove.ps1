# The whole way of a player in one run: build the setup, install it into an empty folder, start the game through the
# installed launcher, let the autopilot fly, let the game play the story by itself (-story), uninstall.
# Unattended and silent: the game runs in background mode, nothing appears in the user's profile (setup /testroot).
#   pwsh -File tools/prove.ps1 [-Game <game folder>] [-NoBuild] [-NoStory] [-StoryTo M13] [-TimeFactor 8] [-MemoryMB 1500]
# The log is .local/prove.log.
param([string]$Game = "", [switch]$NoBuild, [switch]$NoStory, [string]$StoryTo = "M13", [int]$TimeFactor = 8, [int]$MemoryMB = 1500)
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

# Starts the installed launcher, presses Play with these switches set, and watches the game until its output has the line
# `$done`. The game is the only process of this run that is ever ended, by its own id.
function Test-Game([string]$name, [string[]]$switches, [string]$done, [int]$seconds, [string]$what) {
	$out = Join-Path $root "$name.txt"
	$set = $switches | ForEach-Object { "-set", $_ }
	$launcher = Start-Process (Join-Path $app "re-freelancer-launcher.exe") -PassThru -WorkingDirectory $root `
		-RedirectStandardOutput $out -RedirectStandardError "$out.err" `
		-ArgumentList (@("-background") + $set + @("-play", "-quit"))
	$null = $launcher.Handle
	Assert ($launcher.WaitForExit(60000) -and $launcher.ExitCode -eq 0) "the installed launcher presses Play"
	$id = (Get-CimInstance Win32_Process -Filter "ParentProcessId=$($launcher.Id) AND Name='freelancer.exe'").ProcessId
	Assert ([bool]$id) "the launcher started the game"
	$game = Get-Process -Id $id
	$peak = 0; $found = $false; $clock = [Diagnostics.Stopwatch]::StartNew()
	try {
		Assert ($game.Path -eq (Join-Path $app "freelancer.exe")) "it is the installed game"
		while (-not $found -and $clock.Elapsed.TotalSeconds -lt $seconds) {
			$ended = $game.HasExited  # before the look at the output: what an ended game wrote is all there
			if (-not $ended) {
				Start-Sleep -Milliseconds 500
				$game.Refresh()
				$peak = [Math]::Max($peak, [int]($game.PrivateMemorySize64 / 1MB))
				if ($peak -gt $MemoryMB) { break }
			}
			$found = [bool](Select-String -Path $out -Pattern "^$done\s*$" -Quiet)
			if ($ended) { break }
		}
	}
	finally { if (-not $game.HasExited) { $game.Kill(); $game.WaitForExit() } }
	Get-Content $out | ForEach-Object { Log "  game: $_" }
	Assert ($peak -le $MemoryMB) "memory stays under $MemoryMB MB (peak $peak MB)"
	Assert $found ("{0} ({1:N0} s)" -f $what, $clock.Elapsed.TotalSeconds)
}

function Test-Flight([string]$base, [int]$seconds) {
	Test-Game "flight-$base" "-autopilot=$base", "-timefactor=$TimeFactor" "docked: $base" $seconds `
		"the autopilot docks at $base at time factor $TimeFactor"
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
	Log "== the installed game plays the story from New Game to $StoryTo"
	# Time factor 1000: nobody watches, the story pilot flies as fast as the machine does.
	Test-Game "story" "-story=$StoryTo", "-timefactor=1000" "story: success" 1500 "the story is played to $StoryTo"
}

Log "== uninstall"
$code = Invoke-Setup $app "/S", "/uninstall", "/testroot", "`"$root`""
Assert ($code -eq 0) "uninstall (exit $code)"
Assert (-not (Test-Path (Join-Path $app "freelancer.exe"))) "the program is gone"
Log "passed"
