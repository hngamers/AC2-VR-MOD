param([switch]$Check)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot
$game=Split-Path $root
$exe=Join-Path $game 'AssassinsCreedIIGame.exe'
$library=Join-Path $root 'bin\d3d9.dll'
$proxy=Join-Path $game 'd3d9.dll'
$setting=Join-Path $root 'logs\session.ini'
function Get-Sha256([string]$path) {
    $stream=[IO.File]::OpenRead($path)
    $sha=[Security.Cryptography.SHA256]::Create()
    try { [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','') }
    finally { $sha.Dispose(); $stream.Dispose() }
}
function Get-Game {
    Get-Process -Name AssassinsCreedIIGame -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe }
}
if((Split-Path $root -Leaf) -ne 'AC2 VR'){throw 'Keep the extracted folder name AC2 VR.'}
foreach($rel in @('bin/d3d9.dll','tools/XR_SIM_XR_Tape/runtime/x86/openxr_loader.dll','config/codex/cover.bmp','config/codex/page0.bmp','camera.ini')){
 if(!(Test-Path -LiteralPath (Join-Path $root $rel))){throw "Missing $rel. Extract the whole AC2 VR folder."}
}
if(Get-Game){throw 'Close the running Assassin''s Creed II session before starting VR.'}
if(!(Test-Path -LiteralPath $exe)){throw "Game executable missing at $exe"}
if((Get-Sha256 $exe) -ne 'A4BA454B0E2A9190A42DB631574B694CC0DBDCEC750106C1B0364B70A6E4D17E'){throw 'This camera build requires the tested Steam AC2 executable.'}
if($Check){Write-Host 'AC2 VR V.2.1 Hotfix files and Steam executable verified.';exit 0}
[void][IO.Directory]::CreateDirectory((Join-Path $root 'logs'))
$installedHere=$false
$lease=[IO.File]::Open((Join-Path $root 'logs\launcher.lock'),'OpenOrCreate','ReadWrite','None')
try {
    $hash=(Get-Sha256 $library)
    if(Test-Path -LiteralPath $proxy){
        if((Get-Sha256 $proxy) -ne $hash){throw "A different D3D9 mod is installed at $proxy. It was left in place."}
    }else{[IO.File]::Copy($library,$proxy,$false);$installedHere=$true}
    $stamp=Get-Date -Format 'yyyyMMdd-HHmmss-fff'
    $run=Join-Path $root "logs\$stamp"
    [void][IO.Directory]::CreateDirectory($run)
    Set-Content -LiteralPath $setting -Value '[headset]' -Encoding Ascii
    $log=Join-Path $root 'logs\renderer.log'
    if(Test-Path -LiteralPath $log){Move-Item -LiteralPath $log -Destination (Join-Path $run 'previous-renderer.log')}
    Write-Host "Starting AC2. Session results: $run"
    $previousApp=$env:SteamAppId
    $oldMode=$env:AC2VR_NATIVE_SWORD
    try {
        $env:SteamAppId='33230'
        $env:AC2VR_NATIVE_SWORD='1'
        Start-Process -FilePath $exe -WorkingDirectory $game -ArgumentList '-uplay_steam_mode'
    } finally { $env:SteamAppId=$previousApp; $env:AC2VR_NATIVE_SWORD=$oldMode }
    $until=(Get-Date).AddMinutes(4)
    do {
        Start-Sleep -Milliseconds 350
        $process=$null
        foreach($candidate in @(Get-Game)){
            if((Test-Path -LiteralPath $log) -and (Select-String -LiteralPath $log -Pattern "pid=$($candidate.Id) game device adapter installed" -Quiet)){
                $process=$candidate
                break
            }
        }
    } until($process -or (Get-Date) -ge $until)
    if(!$process){throw 'The AC2 renderer did not connect in four minutes.'}
    $process.WaitForExit()
    if(!(Test-Path -LiteralPath $log)){throw 'AC2 exited before its renderer connected.'}
    $receipt=Join-Path $run 'renderer.log'
    Copy-Item -LiteralPath $log -Destination $receipt
    if(!(Select-String -LiteralPath $receipt -Pattern 'frame result=0 layers=1 binocularDraws=[1-9]' -Quiet)){
        if(!(Select-String -LiteralPath $receipt -Pattern 'frame result=0 layers=1 ' -Quiet)){
            throw "The headset received no visible layer during this session. Connect and wake the headset before starting AC2 VR. See $receipt"
        }
        throw "The session ended before a stereo gameplay frame was recorded. See $receipt"
    }
    Write-Host "Recorded binocular draw calls and OpenXR submission. Log: $receipt"
} finally {
    if($installedHere -and !(Get-Game) -and $hash -and (Test-Path -LiteralPath $proxy) -and (Get-Sha256 $proxy) -eq $hash){
        Remove-Item -LiteralPath $proxy
        if(Test-Path -LiteralPath $setting){Remove-Item -LiteralPath $setting}
    }
    $lease.Dispose()
}

