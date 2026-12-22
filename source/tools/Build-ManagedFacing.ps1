param([Parameter(Mandatory)][string]$OutputDirectory)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
if(Test-Path -LiteralPath $OutputDirectory){throw 'Preserve helper build'}
New-Item -ItemType Directory -Path $OutputDirectory|Out-Null
$compiler='C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe'
$capabilityResources=@(('/resource:'+(Join-Path "$root/reshade-addon" 'FACINGCapabilities38.txt')+',WuWaCamera.Capability.FACING.txt')); $capabilityResources += @($capabilityResources | ForEach-Object { $_.Replace("Capabilities38.txt","Capabilities40.txt") -replace "\.txt$",".40.txt" })
& $compiler @capabilityResources /define:WUWA_FACING_CONTRACT /nologo /target:library /optimize+ /warnaserror+ ("/resource:$root\reshade-addon\CameraContracts.txt,WuWaCamera.GameContracts.txt") ("/out:$OutputDirectory\WuWaCamera.ManagedFacing.dll") "$root\reshade-addon\ManagedFacing.cs" "$root\reshade-addon\ManagedFacingOffset38.cs" "$root\reshade-addon\ManagedCompatibility.cs" "$root\reshade-addon\CapabilityCompatibility.cs" *> "$OutputDirectory\build.log"
if($LASTEXITCODE -ne 0){Get-Content -LiteralPath "$OutputDirectory\build.log";throw 'Managed helper build failed'}
Get-FileHash -LiteralPath "$OutputDirectory\WuWaCamera.ManagedFacing.dll"
