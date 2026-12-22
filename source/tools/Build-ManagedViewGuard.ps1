param([Parameter(Mandatory)][string]$OutputDirectory)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
if(Test-Path -LiteralPath $OutputDirectory){throw 'Preserve helper build'}
$null=New-Item -ItemType Directory -Path $OutputDirectory
$capabilityResources=@(('/resource:'+(Join-Path "$root/reshade-addon" 'VIEWCapabilities38.txt')+',WuWaCamera.Capability.VIEW.txt'),('/resource:'+(Join-Path "$root/reshade-addon" 'ZOOMCapabilities38.txt')+',WuWaCamera.Capability.ZOOM.txt'),('/resource:'+(Join-Path "$root/reshade-addon" 'SHOULDERCapabilities38.txt')+',WuWaCamera.Capability.SHOULDER.txt')); $capabilityResources += @($capabilityResources | ForEach-Object { $_.Replace("Capabilities38.txt","Capabilities40.txt") -replace "\.txt$",".40.txt" })
& 'C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe' @capabilityResources /nologo /noconfig /nostdlib /reference:C:\Windows\Microsoft.NET\Framework64\v4.0.30319\mscorlib.dll /target:library /optimize+ /warnaserror+ ("/resource:$root\reshade-addon\CameraContracts.txt,WuWaCamera.GameContracts.txt") ("/out:$OutputDirectory\WuWaCamera.ManagedViewGuard.dll") "$root\reshade-addon\ManagedViewGuard.cs" "$root\reshade-addon\ManagedCompatibility.cs" "$root\reshade-addon\CapabilityCompatibility.cs" "$root\reshade-addon\FirstPersonActionSignals.cs" "$root\reshade-addon\FirstPersonSensory.cs" *> "$OutputDirectory\build.log"
if($LASTEXITCODE -ne 0){Get-Content "$OutputDirectory\build.log";throw 'View guard helper build failed'}
Get-FileHash "$OutputDirectory\WuWaCamera.ManagedViewGuard.dll"
