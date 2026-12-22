param([Parameter(Mandatory)][string]$OutputDirectory)
$ErrorActionPreference='Stop'
if(Test-Path -LiteralPath $OutputDirectory){throw 'Preserve helper output.'}
$null=New-Item -ItemType Directory -Path $OutputDirectory
$source=Join-Path (Split-Path $PSScriptRoot -Parent) 'reshade-addon/ImmersiveHud.cs'
$compiler='C:/Windows/Microsoft.NET/Framework64/v4.0.30319/csc.exe'
$core='C:/Windows/Microsoft.NET/Framework64/v4.0.30319/mscorlib.dll'
$binary=[IO.Path]::GetFullPath((Join-Path $OutputDirectory 'WuWaCamera.ImmersiveHud.dll'))
$wheel=Join-Path (Split-Path $source -Parent) 'HudWheel.png'
$dpad=Join-Path (Split-Path $source -Parent) 'HudDpad.png'
$capabilityResources=@(('/resource:'+(Join-Path (Split-Path $source -Parent) 'HUDCapabilities38.txt')+',WuWaCamera.Capability.HUD.txt')); $capabilityResources += @($capabilityResources | ForEach-Object { $_.Replace("Capabilities38.txt","Capabilities40.txt") -replace "\.txt$",".40.txt" })
& $compiler @capabilityResources /nologo /noconfig /nostdlib /target:library /optimize+ /warnaserror+ /define:WUWA_HUD_CONTRACT ("/reference:"+$core) ("/resource:"+(Join-Path (Split-Path $source -Parent) 'HudContracts.txt')+',WuWaCamera.GameContracts.txt') ("/resource:"+$wheel+',WuWaCamera.HudWheel.png') ("/resource:"+$dpad+',WuWaCamera.HudDpad.png') ("/out:"+$binary) ([IO.Path]::GetFullPath($source)) (Join-Path (Split-Path $source -Parent) 'ManagedCompatibility.cs') (Join-Path (Split-Path $source -Parent) 'CapabilityCompatibility.cs') *> "$OutputDirectory/build.log"
if($LASTEXITCODE -ne 0){Get-Content -LiteralPath "$OutputDirectory/build.log";throw 'Standalone HUD compilation failed.'}
Get-FileHash -LiteralPath $binary
