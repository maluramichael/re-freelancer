# Probt das gebaute Setup, unsichtbar und nur in .local/setup-test (Schalter /testroot, docs/installer.md): nichts
# davon erscheint im Startmenü, auf dem Desktop oder unter den Apps des Benutzers.
#   pwsh -File tools/setup-test.ps1 [-Game <Spielordner>]
# Ohne -Game nur die Ablehnung eines Ordners ohne Spiel (so läuft es auf GitHub). Mit Spielordner: still
# installieren, das installierte Programm ohne -data starten, deinstallieren und nach Resten suchen.
param([string]$Game = "")
$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
$setup = Join-Path $repo ".local/bin/re-freelancer-setup.exe"
$root = Join-Path $repo ".local/setup-test"
$app = Join-Path $root "app"
$link = Join-Path $root "startmenu\re-freelancer\re-freelancer.lnk"
$desktop = Join-Path $root "desktop\re-freelancer.lnk"
$testKey = "HKCU:\Software\re-freelancer-test"
$env:FREELANCER_BACKGROUND = "1"

function Assert([bool]$ok, [string]$what) {
	if (-not $ok) { throw "Setup-Probe: $what" }
	Write-Host "  ok: $what"
}

# Startet ein Programm, wartet höchstens $seconds und liefert den Exitcode; danach läuft sicher nichts mehr.
function Invoke-Program([string]$file, [string[]]$arguments, [int]$seconds = 60) {
	$p = Start-Process $file -ArgumentList $arguments -PassThru -WindowStyle Hidden
	$null = $p.Handle  # sonst bleibt ExitCode leer
	if (-not $p.WaitForExit($seconds * 1000)) { $p.Kill($true); throw "$file nach $seconds s noch nicht fertig" }
	return $p.ExitCode
}

# Die installierte Kopie löscht sich kurz nach ihrem Ende selbst.
function Wait-Gone([string]$path) {
	for ($i = 0; $i -lt 100 -and (Test-Path $path); $i++) { Start-Sleep -Milliseconds 100 }
	return -not (Test-Path $path)
}

# Startet das installierte Programm ohne Argumente, bis es das Hauptmenü meldet, und beendet es.
function Test-Start {
	$out = Join-Path $root "start.txt"
	$p = Start-Process (Join-Path $app "freelancer.exe") -PassThru -NoNewWindow -RedirectStandardOutput $out -WorkingDirectory $root
	$null = $p.Handle
	$menu = $false
	for ($i = 0; $i -lt 600 -and -not $menu -and -not $p.HasExited; $i++) {
		Start-Sleep -Milliseconds 100
		$menu = [bool](Select-String -Path $out -SimpleMatch "screen: menu" -Quiet)
	}
	if (-not $p.HasExited) { $p.Kill($true); $p.WaitForExit() }
	return $menu
}

if (Test-Path $root) { Remove-Item $root -Recurse -Force }
$empty = Join-Path $root "no-game"
New-Item -ItemType Directory -Force $empty | Out-Null

Write-Host "== Ordner ohne Spiel"
$code = Invoke-Program $setup "/S", "/testroot", "`"$root`"", "/game", "`"$empty`""
Assert ($code -eq 3) "Exitcode 3 (war $code)"
Assert (-not (Test-Path $app)) "nichts installiert"
Assert (-not (Test-Path $testKey)) "kein Eintrag in der Registry"
if (-not $Game) { Write-Host "ohne Spielordner: der Rest entfällt"; return }
$Game = (Resolve-Path $Game).ProviderPath

Write-Host "== Installieren"
$install = "/S", "/desktop", "/testroot", "`"$root`"", "/game", "`"$Game`""
$code = Invoke-Program $setup $install
Assert ($code -eq 0) "Exitcode 0 (war $code)"
foreach ($name in "freelancer.exe", "re-freelancer-launcher.exe", "re-freelancer-setup.exe", "LICENSE.txt", "NOTICE.txt", "THIRD_PARTY.txt", "freelancer.ini") {
	Assert (Test-Path (Join-Path $app $name)) "installiert: $name"
}
$files = @(Get-ChildItem $app -File -Recurse)
Assert ($files.Count -eq 7) "nichts sonst im Programmordner ($($files.Count) Dateien)"
$shell = New-Object -ComObject WScript.Shell
foreach ($l in $link, $desktop) {
	Assert ($shell.CreateShortcut($l).TargetPath -eq (Join-Path $app "re-freelancer-launcher.exe")) "Verknüpfung auf den Launcher: $(Split-Path -Leaf (Split-Path -Parent $l))"
}
$entry = Get-ItemProperty "$testKey\Uninstall"
Assert ($entry.GameDir -eq $Game) "Apps-Eintrag merkt den Spielordner"
Assert ($entry.DisplayVersion.Length -gt 0) "Apps-Eintrag nennt die Version $($entry.DisplayVersion)"

Write-Host "== Start des installierten Programms"
Assert (Test-Start) "findet die Spieldaten ohne -data und zeigt das Hauptmenü"
$ini = Join-Path $app "freelancer.ini"
Move-Item $ini "$ini.away"
Assert (-not (Test-Start)) "Gegenprobe: ohne die freelancer.ini des Setups findet es sie nicht"
Move-Item "$ini.away" $ini
$code = Invoke-Program (Join-Path $app "re-freelancer-launcher.exe") "-background", "-quit"
Assert ($code -eq 0) "der installierte Launcher startet"

Write-Host "== Deinstallieren"
$uninstall = "/S", "/uninstall", "/testroot", "`"$root`""
$code = Invoke-Program (Join-Path $app "re-freelancer-setup.exe") $uninstall
Assert ($code -eq 0) "Exitcode 0 (war $code)"
Assert (Wait-Gone $app) "Programmordner weg"
Assert (-not (Test-Path (Split-Path -Parent $link))) "Startmenü-Ordner weg"
Assert (-not (Test-Path $desktop)) "Desktop-Verknüpfung weg"
Assert (-not (Test-Path $testKey)) "kein Eintrag in der Registry"

Write-Host "== Eigene Dateien des Spielers bleiben"
$code = Invoke-Program $setup $install
Assert ($code -eq 0) "erneut installiert"
Add-Content $ini "[audio]`r`nmusic = 30"
Set-Content (Join-Path $app "autosave.fl") "test"
$code = Invoke-Program (Join-Path $app "re-freelancer-setup.exe") $uninstall
Assert ($code -eq 0) "Exitcode 0 (war $code)"
Assert (Wait-Gone (Join-Path $app "re-freelancer-setup.exe")) "Kopie des Setups weg"
$left = (Get-ChildItem $app -File | Sort-Object Name | ForEach-Object Name) -join ", "
Assert ($left -eq "autosave.fl, freelancer.ini") "geblieben: $left"
Assert (-not (Test-Path $testKey)) "kein Eintrag in der Registry"
Remove-Item $root -Recurse -Force
Write-Host "Setup-Probe bestanden"
