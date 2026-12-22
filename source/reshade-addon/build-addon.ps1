param([string]$VcRoot,[string]$SdkRoot,[string]$SdkVersion,[string]$OutputDirectory,[ValidateSet('AddonMain.cpp','CaptureAddon.cpp')][string]$SourceName='AddonMain.cpp',[switch]$BodyMoveArbitration,[switch]$BodyUpstreamEvidence,[switch]$BodyUpstreamFacing,[switch]$BodyManagedFacing,[switch]$EyeIdentityReadOnly,[switch]$ActionPoseTrace,[switch]$ActionIdle,[switch]$Developer,[ValidateSet('Universal','CN','Global','Bilibili')][string]$ReleaseRegion='Universal')
$ErrorActionPreference='Stop'
if($ActionIdle){$ActionPoseTrace=$true}
if($Developer -and !$ActionIdle){throw 'Developer console requires the current ActionIdle production variant.'}
$classificationInputs=Join-Path $PSScriptRoot '../../LOCAL-INPUTS-DEVELOPER.sha256'
foreach($line in Get-Content -LiteralPath $classificationInputs){$parts=$line -split '\s+',2;$file=Join-Path $PSScriptRoot ('../../'+$parts[1]);
    if(!(Test-Path -LiteralPath $file) -or (Get-FileHash -LiteralPath $file).Hash.ToLowerInvariant() -ne $parts[0]){throw 'Restore the matching hair classification input.'}}
if($ActionPoseTrace -and !$BodyManagedFacing){throw 'ActionPoseTrace requires the BodyManagedFacing production variant.'}
if($BodyManagedFacing){$BodyUpstreamFacing=$true}
if($BodyUpstreamEvidence -and $BodyUpstreamFacing){throw 'Select either evidence-only capture or upstream-facing integration.'}
$addonRoot=$PSScriptRoot
$root=Split-Path -Parent $addonRoot
. "$root\toolchain.ps1" -VcRoot $VcRoot -SdkRoot $SdkRoot -SdkVersion $SdkVersion
$src=Join-Path $root 'project\dev\desktop\native-inspection\inprocess'
$addon=$addonRoot
$out=$addon
if($OutputDirectory){
    $out=[IO.Path]::GetFullPath($OutputDirectory)
    if(Test-Path -LiteralPath $out){throw 'Preserve previous add-on build.'}
    $null=New-Item -ItemType Directory -Path $out
}
$name='WuWaCamera.addon64'

$args=@('/nologo','/std:c++latest','/EHsc','/W4','/WX','/O2','/Gy','/MT','/utf-8',
    ('/I'+$vc+'\include'),('/I'+$src),('/I'+$addon),('/I'+$root+'\dependencies\include'),('/I'+$root+'\test-inputs'))
$args+=('/I'+$root+'\vendor\wuwatfr\src')
$args+=('/external:I'+$root+'\vendor\reshade\include')
$args+=('/external:I'+$root+'\vendor\dxc')
$args+=('/external:I'+$root+'\vendor\tomlplusplus')
$args+='/external:W0'
foreach($p in @('ucrt','shared','um','winrt')){$args+=('/I'+$kit+'\Include\'+$sdk+'\'+$p)}
foreach($define in @('TYPED_SHOULDER_PROBE','F7F8_SHOULDER_PROBE','CONTINUOUS_SHOULDER','CONFIGURABLE_SHOULDER',
    'FIRST_PERSON_PROBE','ANIMATED_HEAD_PROBE','WORLD_COLLISION','SELF_CLEARANCE','Z_CYCLE','SETTINGS_PANEL',
    'BODY_ENGINE_REQUEST','RESHADE_ADDON')){$args+=('/DWUWA_'+$define)}
if($BodyMoveArbitration -or $BodyUpstreamEvidence -or $BodyUpstreamFacing){$args+='/DWUWA_BODY_MOVE_ARBITRATION'}
if($BodyUpstreamEvidence){$args+='/DWUWA_BODY_UPSTREAM_EVIDENCE'}
if($BodyUpstreamFacing){$args+='/DWUWA_BODY_UPSTREAM_FACING'}
if($BodyManagedFacing){$args+='/DWUWA_BODY_MANAGED_FACING'}
if($ActionPoseTrace){$args+='/DWUWA_ACTION_POSE_TRACE'}
if($ActionIdle){$args+='/DWUWA_ACTION_IDLE'}
if($Developer){$args+='/DWUWA_DEVELOPER'}
if($EyeIdentityReadOnly){$args+='/DWUWA_EYE_IDENTITY_READ_ONLY'}
if($ReleaseRegion -eq 'CN'){$args+='/DWUWA_RELEASE_REGION=1'}elseif($ReleaseRegion -eq 'Global'){$args+='/DWUWA_RELEASE_REGION=2'}
elseif($ReleaseRegion -eq 'Bilibili'){$args+='/DWUWA_RELEASE_REGION=3'}

$links=@('/link',('/LIBPATH:'+$vc+'\lib\x64'),('/LIBPATH:'+$kit+'\Lib\'+$sdk+'\ucrt\x64'),('/LIBPATH:'+$kit+'\Lib\'+$sdk+'\um\x64'),
    '/OPT:REF','/OPT:ICF','/DYNAMICBASE','/NXCOMPAT','kernel32.lib','bcrypt.lib','cabinet.lib','user32.lib','gdi32.lib','psapi.lib','shell32.lib')
foreach($n in @('lua','safetyhook','Zydis','Zycore')){$links+=(Join-Path "$root\dependencies\lib" ($n+'.lib'))}

$vendor=Join-Path $root 'vendor\wuwatfr\src'
$vendorSources=@('dxc_bridge','dxil_ir_lexer','fade_primitive_detector','fade_primitive_runtime',
    'pixel_shader_identity','pre_fade_fmin_analysis','target_dither_bypass')
$objects=@()
$prevEAP = $ErrorActionPreference
$ErrorActionPreference = 'Continue'
foreach($unit in $vendorSources){
    $object=Join-Path $out ($unit+'.obj')
    & "$vc\bin\Hostx64\x64\cl.exe" @args /WX- /W3 /c (Join-Path $vendor ($unit+'.cpp')) ('/Fo'+$object) *> (Join-Path $out ($unit+'.build.log'))
    if($LASTEXITCODE -ne 0){Get-Content -LiteralPath (Join-Path $out ($unit+'.build.log')) -Tail 35;throw "Upstream shader compilation failed: $unit"}
    $objects+=$object
}
$ErrorActionPreference = $prevEAP
foreach($unit in @('EmbeddedDxc','AutoSkinPreparation','FirstPersonTransparency')){
    $object=Join-Path $out ($unit+'.obj')
    & "$vc\bin\Hostx64\x64\cl.exe" @args /c (Join-Path $addon ($unit+'.cpp')) ('/Fo'+$object) *> (Join-Path $out ($unit+'.build.log'))
    if($LASTEXITCODE -ne 0){Get-Content -LiteralPath (Join-Path $out ($unit+'.build.log')) -Tail 40;throw "Integration compilation failed: $unit"}
    $objects+=$object
}
$runtime=Join-Path $root 'vendor\dxc\WuwaTFR.dxcompiler.dll'
if((Get-FileHash -LiteralPath $runtime).Hash -ne '9B5E10ED756C461B4EC2C83A99F1D6ACE20E97826E9C0B0E966B7B1CD6F2AEC6'){
    throw 'Embedded DXC identity changed.'
}
$resource=Join-Path $out 'EmbeddedDxc.res'
$resourceArgs=@()
if($ActionPoseTrace){$resourceArgs+='/dWUWA_ACTION_POSE_TRACE'}
if($Developer){$resourceArgs+='/dWUWA_DEVELOPER'}
& "$kit\bin\$sdk\x64\rc.exe" /nologo @resourceArgs ('/I'+$root+'\vendor\dxc') ('/I'+$addon) ('/fo'+$resource) "$addon\EmbeddedDxc.rc" *> "$out\resource.log"
if($LASTEXITCODE -ne 0){Get-Content -LiteralPath "$out\resource.log";throw 'Embedded resource build failed.'}
& "$vc\bin\Hostx64\x64\cl.exe" @args /LD "$addon\$SourceName" @objects $resource ('/Fo'+$out+'\') ('/Fe'+(Join-Path $out $name)) @links *> "$out\build.log"
if($LASTEXITCODE -ne 0){ Get-Content -LiteralPath "$out\build.log" -Tail 40; throw 'Add-on build failed.' }

& "$vc\bin\Hostx64\x64\dumpbin.exe" /exports (Join-Path $out $name) *> "$out\exports.txt"
if($LASTEXITCODE -ne 0){throw 'Export inspection failed.'}
& "$vc\bin\Hostx64\x64\dumpbin.exe" /imports (Join-Path $out $name) *> "$out\imports.txt"
if($LASTEXITCODE -ne 0){throw 'Import inspection failed.'}
[ordered]@{release_region=$ReleaseRegion;body_managed_facing=[bool]$BodyManagedFacing;action_idle=[bool]$ActionIdle;action_pose_trace=[bool]$ActionPoseTrace;developer=[bool]$Developer;addon_sha256=(Get-FileHash -LiteralPath (Join-Path $out $name)).Hash.ToLowerInvariant()}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $out 'build-config.json')
"BUILD_OK $((Get-FileHash -LiteralPath (Join-Path $out $name)).Hash.ToLowerInvariant()) $((Get-Item (Join-Path $out $name)).Length)"
