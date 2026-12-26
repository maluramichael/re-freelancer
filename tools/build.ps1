# Builds freelancer.exe, re-freelancer-launcher.exe, re-freelancer-setup.exe and freelancer_test.exe (Release, Win32,
# v141_xp) into .local/bin and runs the tests. -Version sets the version of the setup, else the last one set stays.
#   pwsh -File tools/build.ps1 [-NoTest] [-Game <game folder>] [-Version 0.1.0] [-BuildTimeout 1800] [-TestTimeout 1200]
# Needs Visual Studio 2022 with "MSVC v141 x86/x64 (14.16)" and "C++ Windows XP Support for VS 2017 (v141)".
param([switch]$NoTest, [string]$Game = "", [string]$Version = "", [int]$BuildTimeout = 1800, [int]$TestTimeout = 1200)
$ErrorActionPreference = "Stop"

# Runs a program and ends its whole process tree after $Seconds, so that nothing ever hangs unattended.
function Invoke-Limited([string]$What, [int]$Seconds, [string]$File, [string[]]$Arguments) {
	$info = [Diagnostics.ProcessStartInfo]::new($File)
	foreach ($a in $Arguments) { $info.ArgumentList.Add($a) }
	$info.WorkingDirectory = (Get-Location).ProviderPath
	$process = [Diagnostics.Process]::Start($info)
	try {
		if (-not $process.WaitForExit($Seconds * 1000)) { throw "$What stopped after $Seconds s (time limit)" }
	}
	finally { if (-not $process.HasExited) { $process.Kill($true) } }
	if ($process.ExitCode -ne 0) { throw "$What failed, exit code $($process.ExitCode)" }
}

$repo = Split-Path -Parent $PSScriptRoot
& (Join-Path $PSScriptRoot "check-names.ps1")  # same type name in two headers stops the build
# Game data: own .local/game, otherwise the one of the main working tree (worktrees have no copy).
if (-not $Game) {
	$Game = Join-Path $repo ".local/game"
	if (-not (Test-Path $Game)) {
		$common = git -C $repo rev-parse --path-format=absolute --git-common-dir
		$Game = Join-Path (Split-Path -Parent $common) ".local/game"
	}
}
$build = Join-Path $repo ".local/build"
$bin = Join-Path $repo ".local/bin"

if (-not (Test-Path (Join-Path $build "CMakeCache.txt"))) {
	cmake -S $repo -B $build -G "Visual Studio 17 2022" -A Win32 -T v141_xp
	if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }
}
if ($Version) {
	cmake -S $repo -B $build "-DFREELANCER_VERSION=$Version" | Out-Null
	if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }
}
# At most two heavy builds on the machine at a time.
# Two slots shared by all re repos, so keep the names. Mutexes, not a semaphore: a semaphore slot is lost for good
# when its holder is killed before finally runs, the mutex of a dead process passes on as "abandoned" (NFS-6203).
$slots = [System.Threading.WaitHandle[]]@([System.Threading.Mutex]::new($false, "re-build-slot-1"), [System.Threading.Mutex]::new($false, "re-build-slot-2"))
try { $slot = [System.Threading.WaitHandle]::WaitAny($slots, $BuildTimeout * 1000) }
catch [System.Threading.AbandonedMutexException] { $slot = $_.Exception.MutexIndex }   # ours now
if ($slot -eq [System.Threading.WaitHandle]::WaitTimeout) { $slots | ForEach-Object Dispose; throw "no free build slot after $BuildTimeout s" }
try {
	Invoke-Limited "build" $BuildTimeout "cmake" @("--build", $build, "--config", "Release", "--", "/nologo", "/v:minimal", "/m:4", "/p:XPDeprecationWarning=false")
}
finally { $slots[$slot].ReleaseMutex(); $slots | ForEach-Object Dispose }

New-Item -ItemType Directory -Force $bin | Out-Null
foreach ($exe in "app/Release/freelancer.exe", "launcher/Release/re-freelancer-launcher.exe", "tests/Release/freelancer_test.exe", "setup/Release/re-freelancer-setup.exe") {
	Copy-Item (Join-Path $build $exe) $bin -Force
}
Write-Host "built: $bin/freelancer.exe, $bin/re-freelancer-launcher.exe, $bin/freelancer_test.exe, $bin/re-freelancer-setup.exe"

if (-not $NoTest) {
	$env:FREELANCER_BACKGROUND = "1"
	Invoke-Limited "freelancer_test" $TestTimeout (Join-Path $bin "freelancer_test.exe") @($Game)
}
