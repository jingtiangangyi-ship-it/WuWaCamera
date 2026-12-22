[CmdletBinding()]
param([string]$OutputDirectory)
$ErrorActionPreference = 'Stop'
if (!$OutputDirectory) { $OutputDirectory = Join-Path $PSScriptRoot 'build-camera' }
$work = [IO.Path]::GetFullPath($OutputDirectory)
if (Test-Path -LiteralPath $work) { throw "Choose a new output directory: $work" }
New-Item -ItemType Directory -Path $work | Out-Null
Copy-Item -LiteralPath "$PSScriptRoot\source" -Destination "$work\source" -Recurse
Copy-Item -LiteralPath "$PSScriptRoot\LOCAL-INPUTS-DEVELOPER.sha256" -Destination $work
$src = "$work\source"
$addon = "$src\reshade-addon"
$runtime = "$src\vendor\dxc\WuwaTFR.dxcompiler.dll"
if (!(Test-Path -LiteralPath $runtime)) {
    $url = 'https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.9.2602.24/dxc_2026_05_27.zip'
    $ProgressPreference = 'SilentlyContinue'
    Invoke-WebRequest -UseBasicParsing -Uri $url -OutFile "$work\dxc.zip"
    if ((Get-FileHash "$work\dxc.zip").Hash -ne 'cf658aacf070d3045e31b8f1f8a696c2945f37c1095019481ef7c513368db3b4') {
        throw 'Unexpected DXC archive'
    }
    Expand-Archive "$work\dxc.zip" "$work\dxc"
    Copy-Item "$work\dxc\bin\x64\dxcompiler.dll" $runtime
}
# Legacy csc emits a fresh module ID. Pin each local build at both ends of the cache.
$consumers = "$src\project\dev\desktop\native-inspection\inprocess"
$publisher = "$addon\EmbeddedDxc.cpp"
foreach ($name in 'ManagedFacing','ManagedViewGuard','ImmersiveHud') {
    & "$src\tools\Build-$name.ps1" -OutputDirectory "$work\$name" | Out-Null
    Copy-Item "$work\$name\WuWaCamera.$name.dll" "$addon\$name.bin"
    $digest = (Get-FileHash "$addon\$name.bin").Hash.ToLowerInvariant()
    $line = (Select-String -LiteralPath $publisher -SimpleMatch "WuWaCamera.$name.dll`",").Line
    if ($line -notmatch '"([0-9a-f]{64})"') { throw "Missing digest for $name" }
    $old = $Matches[1]
    $header = if ($name -eq 'ImmersiveHud') { 'ImmersiveHudBridge.hpp' } else { 'BodyManagedFacingV2.hpp' }
    foreach ($file in $publisher,"$consumers\$header") {
        $content = [IO.File]::ReadAllText($file)
        if (!$content.Contains($old)) { throw "Digest mismatch in $file for $name" }
        [IO.File]::WriteAllText($file,$content.Replace($old,$digest))
    }
}
& "$addon\build-addon.ps1" -OutputDirectory "$work\out" -BodyManagedFacing -ActionIdle -ActionPoseTrace -ReleaseRegion Universal
