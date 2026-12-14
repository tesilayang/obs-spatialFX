# Read-only unless tools/finish.cmd supplies a fresh, tested local batch.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidatePattern('^v?\d+\.\d+\.\d+$')][string]$Version,
    [ValidateSet('smoke','camera','baseline')][string]$Scenario='smoke',
    [ValidatePattern('^finish-[0-9]{8}-[0-9]{6}-[a-f0-9]{32}$')][string]$Batch,
    [switch]$Installed,
    [ValidatePattern('^[a-fA-F0-9]{64}$')][string]$ExpectedDigest
)
$ErrorActionPreference='Stop'
# Keep serialization and file ordering identical even from Windows PowerShell.
if($PSVersionTable.PSVersion.Major -lt 7){
    $pwsh=@("$env:USERPROFILE\.cache\codex-runtimes\codex-primary-runtime\dependencies\native\powershell\pwsh.exe",
            "$env:ProgramFiles\PowerShell\7\pwsh.exe") | Where-Object {Test-Path -LiteralPath $_ -PathType Leaf} | Select-Object -First 1
    if(!$pwsh){throw 'PowerShell 7 required. No downloads or fallback to 5.1.'}
    $forward=@('-Version',$Version,'-Scenario',$Scenario)
    if($Installed){$forward+='-Installed'}
    if($Batch){$forward+=@('-Batch',$Batch)}
    if($ExpectedDigest){$forward+=@('-ExpectedDigest',$ExpectedDigest)}
    & $pwsh -NoProfile -NonInteractive -File $PSCommandPath @forward
    if($LASTEXITCODE -ne 0){throw 'PowerShell 7 QA failed'}
    return
}
if(!(Get-Command Start-Process).Parameters.ContainsKey('Environment')){
    throw 'PowerShell 7.4+ required for process-local QA networking; no system settings changed.'
}
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$guard=Join-Path $PSScriptRoot 'guard.cmd'
$pre=& $guard preflight --stage qa --version $Version --json
if($LASTEXITCODE -ne 0){throw "QA preflight failed: $pre"}
$v=($pre | ConvertFrom-Json).version
$DriverOnly=$Scenario -eq 'baseline'
$registry=Get-Content -LiteralPath "$PSScriptRoot/qa_scenarios.json" -Encoding UTF8 -Raw | ConvertFrom-Json
$case=$registry.$v.$Scenario
if(($Batch -or $ExpectedDigest) -and (!$Batch -or !$ExpectedDigest -or $DriverOnly -or $registry.$v.finish -cne $Scenario)){
    throw 'Only the registered finish scenario may run, with both batch and digest.'
}
if(!$case -or $case -cnotmatch '^[a-z0-9_-]+$' -or $DriverOnly -ne ($case -ceq 'baseline')){
    throw "Unregistered scenario $Scenario for $v"
}
if(!(Select-String -LiteralPath "$root\tests\obs_qa_driver.cpp" -SimpleMatch ('scenario=="'+$case+'"') -Quiet)){
    throw "No registered QA scenario for $v. Do not use another version's tests."
}
$rt=Join-Path $root 'shared\runtime\obs33'
$bin=Join-Path $rt 'bin\64bit'
$exe=Join-Path $bin 'obs64.exe'
$build=Join-Path $root 'build'
$manifest=Get-Content -Raw -Encoding UTF8 (Join-Path $root 'shared/assets-manifest.json') | ConvertFrom-Json
$entry=$manifest.assets | Where-Object id -eq 'obs-runtime-33.0.1'
if (!$entry -or (Get-FileHash -LiteralPath $exe).Hash -ne $entry.sha256 -or (Get-Item $exe).VersionInfo.ProductVersion -ne '33.0.1'){throw 'Unexpected shared OBS build'}
if(Get-Process obs64 -ErrorAction SilentlyContinue){throw 'Close OBS before starting this test.'}
$save=Join-Path $rt '.shared-qa-originals'
if(Test-Path -LiteralPath $save){throw "Previous QA interrupted. Check originals in $save before retrying."}
$plugin=Join-Path $rt 'plugins\obs-spatial-fx'
$driver=Join-Path $rt 'plugins\spatial-qa-driver'
$config=Join-Path $rt 'config'
$dirs=@($config,$plugin,$driver)
function Assert-LocalTree($path){
    if((Get-Item -LiteralPath $path -Force).Attributes -band [IO.FileAttributes]::ReparsePoint){throw "Refusing link: $path"}
    if(Get-ChildItem -LiteralPath $path -Force -Recurse -Attributes ReparsePoint){throw "Unexpected link in $path"}
    if(Get-ChildItem -LiteralPath $path -Force -File -Recurse | Where-Object LinkType){throw "Unexpected linked file in $path"}
}
function Fingerprint([switch]$UseBackups) {
    foreach($dir in $dirs){
        $source=if($UseBackups -and $dir -in $moved){Join-Path $save (Split-Path $dir -Leaf)}else{$dir}
        Assert-LocalTree $source
        Get-ChildItem -LiteralPath $source -Force -File -Recurse | Sort-Object FullName | ForEach-Object {
            [PSCustomObject]@{file=$dir.Substring($rt.Length+1)+$_.FullName.Substring($source.Length);sha256=(Get-FileHash -LiteralPath $_.FullName).Hash}
        }
    }
}
foreach($dir in @($rt,"$rt\plugins")+$dirs){if((Get-Item -LiteralPath $dir).FullName -ne $dir -or ((Get-Item -LiteralPath $dir).Attributes -band [IO.FileAttributes]::ReparsePoint)){throw "Not local: $dir"}}
if(Get-ChildItem -LiteralPath $driver -Force){throw 'Unexpected existing QA driver'}
$before=Fingerprint | ConvertTo-Json -Compress
$dllHash=(Get-FileHash -LiteralPath "$build\obs-spatial-fx.dll").Hash
$variant=if($Installed){'installed'}else{'qa'}
$plan="shared-qa/3`n$variant`n$Scenario`n$case`n$pre`n$before`n$((Get-FileHash -LiteralPath $PSCommandPath).Hash)"
$sha=[Security.Cryptography.SHA256]::Create()
try {$digest=[BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes($plan))).Replace('-','')}
finally {$sha.Dispose()}
if(!$Batch){
    [ordered]@{action='PREVIEW ONLY';version=$v;scenario=$case;exe=$exe;temporaryMoves=$dirs;
        backup=$save;files=($before|ConvertFrom-Json);inputs=($pre|ConvertFrom-Json).protected;
        restore='After exit: remove only owned temporary trees and restore all originals. Stop on uncertainty.';
        approvalDigest=$digest} | ConvertTo-Json -Depth 6
    return
}
if($ExpectedDigest -cne $digest){throw 'Batch inputs changed after preview. No changes made.'}
$active=Join-Path $root "work\v$v\active"
$task=Join-Path $active $Batch
$run=Join-Path $task $variant
$owner=Get-Content -LiteralPath "$active\finish-lock\owner.txt" -Raw -Encoding utf8
if($owner -cne $Batch -or (Test-Path -LiteralPath $run)){throw 'Unknown or reused batch'}
$ready=if($Installed){'installed-ready.json'}else{'ready.json'}
$proof=Get-Content -LiteralPath "$task\$ready" -Raw -Encoding utf8 | ConvertFrom-Json
if($proof.batch -cne $Batch -or $proof.version -cne $v -or $proof.digest -cne $digest -or $proof.scenario -cne $Scenario){throw 'Stale batch proof'}
$expectedPlugin=$plugin
if($Installed){
    $base='C:\ProgramData\obs-studio\plugins\obs-spatial-fx'
    $expectedPlugin="$base\portable33\obs-spatial-fx"
    Assert-LocalTree $expectedPlugin
    if(!$proof.setup -or $proof.setup -ne (Get-FileHash "$build\OBS_Spatial_FX_V${v}_Setup.exe").Hash -or
       $proof.setup -ne (Get-FileHash "$base\Uninstall.exe").Hash -or
       $proof.devReport -ne (Get-FileHash "$task\qa\dock-smoke.json").Hash -or
       (Get-Content "$base\install-manifest.txt" -First 1) -cne "OBS Spatial FX $v"){throw 'Invalid installed QA proof'}
}
foreach($stage in 'build','test'){
    $log=Join-Path $task "$stage.log"
    $post=Get-Content -LiteralPath $log -Tail 1 -Encoding UTF8 | ConvertFrom-Json
    if((Get-FileHash -LiteralPath $log).Hash -ne $proof.$stage -or $post.version -cne $v -or $post.root -ne $root -or
       $post.stage -cne $stage -or $post.phase -cne 'postflight' -or $post.task -cne 'PASS' -or $post.status -cne 'PASS' -or !$post.compared -or
       $post.protected.qa_state -cne ($pre|ConvertFrom-Json).protected.qa_state){throw "Missing successful $stage proof for current inputs"}
}
$recheck=& $guard preflight --stage qa --version $v --json
if($LASTEXITCODE -ne 0 -or $recheck -ne $pre -or (Get-Process obs64 -ErrorAction SilentlyContinue)){throw 'Environment changed. Stop and preserve evidence.'}
$nonce=[guid]::NewGuid().ToString('N')
New-Item -ItemType Directory -Path $run | Out-Null
# Keep private path inventories and logs accessible only to this user and SYSTEM.
$acl=Get-Acl -LiteralPath $run
$acl.SetAccessRuleProtection($true,$false)
$user=[System.Security.Principal.WindowsIdentity]::GetCurrent().User
$system=[System.Security.Principal.SecurityIdentifier]::new('S-1-5-18')
foreach($sid in $user,$system){
    $acl.AddAccessRule([System.Security.AccessControl.FileSystemAccessRule]::new($sid,'FullControl','ContainerInherit,ObjectInherit','None','Allow'))
}
Set-Acl -LiteralPath $run -AclObject $acl
$checkAcl=Get-Acl -LiteralPath $run
$rules=$checkAcl.GetAccessRules($true,$true,[System.Security.Principal.SecurityIdentifier])
if(!$checkAcl.AreAccessRulesProtected -or $rules.Count -ne 2 -or ($rules|Where-Object {$_.IdentityReference.Value -notin @($user.Value,$system.Value)})){throw 'Private evidence ACL failed'}
$pre | Set-Content "$run\preflight.json" -Encoding UTF8
$digest | Set-Content "$run\input-digest.txt" -Encoding Ascii
$before | Set-Content "$run\originals.json" -Encoding UTF8
New-Item -ItemType Directory -Path $save | Out-Null
$prevOutput=$env:SPATIAL_QA_OUTPUT;$prevScenario=$env:SPATIAL_QA_SCENARIO
$obs=$null;$moved=@();$loaded=@()
try {
    if((Fingerprint | ConvertTo-Json -Compress) -ne $before){throw 'Originals changed after preview'}
    foreach($dir in $dirs){
        Move-Item -LiteralPath $dir -Destination $save
        $moved+=$dir
        New-Item -ItemType Directory -Path $dir | Out-Null
        Set-Content -LiteralPath "$dir\.qa-owner" -Value $nonce -Encoding Ascii
    }
    $profile='basic\profiles\SpatialFXTest'
    $settings="$config\obs-studio"
    New-Item -ItemType Directory -Path "$settings\$profile" | Out-Null
    Copy-Item -LiteralPath "$save\config\obs-studio\global.ini" -Destination $settings
    Copy-Item -LiteralPath "$save\config\obs-studio\$profile\basic.ini" -Destination "$settings\$profile"
    @('[General]','FirstRun=true','Language=zh-CN','ConfirmOnExit=false','Pre19Defaults=false','Pre21Defaults=false','Pre23Defaults=false','Pre24.1Defaults=false','','[Basic]','Profile=Spatial FX Test','ProfileDir=SpatialFXTest','SceneCollection=SpatialFXSharedQA','SceneCollectionFile=SpatialFXSharedQA') | Set-Content "$settings\user.ini" -Encoding Ascii
    # Start with an explicit empty collection; do not run OBS's first-scene wizard.
    New-Item -ItemType Directory -Path "$settings\basic\scenes" | Out-Null
    '{"name":"SpatialFXSharedQA","current_scene":"SpatialFXSharedQA","current_program_scene":"SpatialFXSharedQA","scene_order":[{"name":"SpatialFXSharedQA"}],"sources":[{"id":"scene","name":"SpatialFXSharedQA","settings":{"items":[]}}]}' | Set-Content "$settings\basic\scenes\SpatialFXSharedQA.json" -Encoding Ascii
    if(!$Installed){
        Copy-Item -LiteralPath "$build\obs-spatial-fx.dll" -Destination $plugin
        New-Item -ItemType Directory -Path "$plugin\data" | Out-Null
        Copy-Item -LiteralPath "$root\data\effects" -Recurse -Destination "$plugin\data"
    }
    Copy-Item -LiteralPath "$build\spatial-qa-driver.dll" -Destination $driver
    $pins=($pre|ConvertFrom-Json).protected
    if((Get-FileHash -LiteralPath "$expectedPlugin\obs-spatial-fx.dll").Hash -ne $pins.'obs-spatial-fx.dll' -or
       (Get-FileHash -LiteralPath "$driver\spatial-qa-driver.dll").Hash -ne $pins.'spatial-qa-driver.dll' -or
       (Get-FileHash -LiteralPath $exe).Hash -ne $entry.sha256 -or (Get-Process obs64 -ErrorAction SilentlyContinue)){
        throw 'Runtime busy or staged binaries changed'
    }
    $env:SPATIAL_QA_OUTPUT=$run;$env:SPATIAL_QA_SCENARIO=$case
    # --disable-updater covers the app, not the independent libcurl service updater.
    # Keep its HTTP(S) requests off the network in this one child only. Port 0 is reserved.
    $offline=@{http_proxy='http://127.0.0.1:0';https_proxy='http://127.0.0.1:0';
               all_proxy='http://127.0.0.1:0';no_proxy='localhost,127.0.0.1,::1'}
    # Same process-local layout as the installed OBS 33 portable shortcut.
    foreach($name in 'OBS_PLUGINS_PATH','OBS_PLUGINS_DATA_PATH','OBS_LEGACY_PLUGINS_PATH','OBS_LEGACY_PLUGINS_DATA_PATH'){$offline[$name]=$null}
    if($Installed){$offline['OBS_PLUGINS_PATH']="$base\portable33"}
    $obs=Start-Process -Environment $offline -FilePath $exe -WorkingDirectory $bin -ArgumentList '--portable','--disable-shutdown-check','--disable-updater' -WindowStyle Hidden -PassThru
    Write-Output "OBS: $exe PID $($obs.Id); evidence: $run"
    for($i=0;$i -lt 100 -and !$obs.HasExited;$i++){
        $obs.Refresh();$loaded=@($obs.Modules | Where-Object ModuleName -eq 'obs-spatial-fx.dll' | ForEach-Object FileName)
        if($loaded){break};Start-Sleep -Milliseconds 200
    }
    if(!$obs.WaitForExit(120000)){throw 'OBS exit timeout'}
    if($obs.ExitCode -ne 0){throw "OBS exit $($obs.ExitCode)"}
    if($loaded.Count -ne 1 -or $loaded[0] -ne "$expectedPlugin\obs-spatial-fx.dll" -or (Get-FileHash -LiteralPath $loaded[0]).Hash -ne $dllHash){throw 'Wrong DLL loaded'}
    @{exe=$exe;exeHash=$entry.sha256;module=$loaded[0];dllHash=$dllHash;exit=$obs.ExitCode} | ConvertTo-Json | Set-Content "$run\module.json" -Encoding UTF8
    $report=Get-Content -Raw -Encoding UTF8 -LiteralPath "$run\dock-smoke.json" | ConvertFrom-Json
    if($null -eq $report.failed -or $report.failed -ne 0 -or $report.scenario -ne $case -or !$report.checks -or @($report.checks|Where-Object {$_.pass -ne $true}).Count){throw 'QA checks failed'}
    Write-Output "$($report.checks.Count) checks passed"
} finally {
    $env:SPATIAL_QA_OUTPUT=$prevOutput;$env:SPATIAL_QA_SCENARIO=$prevScenario
    if($obs -and !$obs.HasExited){$null=$obs.CloseMainWindow();$null=$obs.WaitForExit(30000)}
    if(Get-Process obs64 -ErrorAction SilentlyContinue){throw "OBS still running. Originals preserved in $save"}
    if($moved -contains $config -and (Test-Path -LiteralPath $config)){Assert-LocalTree $config; Get-ChildItem -LiteralPath "$config\obs-studio\logs" -Filter '*.txt' -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1 | Copy-Item -Destination "$run\obs.log" -ErrorAction Continue}
    if((Resolve-Path -LiteralPath $save).Path -ne $save){throw 'Unexpected backup path'}
    Assert-LocalTree $save
    if((Fingerprint -UseBackups | ConvertTo-Json -Compress) -ne $before){throw "Originals changed. Preserve $save"}
    # Validate all originals and ownership before removing even one temporary tree.
    foreach($dir in $moved){
        $original=Join-Path $save (Split-Path $dir -Leaf)
        if(!(Test-Path -LiteralPath $original)){throw "Missing backup: $original"}
        if(Test-Path -LiteralPath $dir){
            if((Resolve-Path -LiteralPath $dir).Path -ne $dir -or $dir -notin $dirs){throw "Unexpected path: $dir"}
            Assert-LocalTree $dir
            if(!(Test-Path -LiteralPath "$dir\.qa-owner") -or (Get-Content -LiteralPath "$dir\.qa-owner" -Raw).Trim() -cne $nonce){
                throw "Unknown ownership. Do not delete. Originals in $save"
            }
        }
    }
    foreach($dir in $moved){
        $original=Join-Path $save (Split-Path $dir -Leaf)
        if(Test-Path -LiteralPath $dir){
            Remove-Item -LiteralPath $dir -Recurse -Force
        }
        Move-Item -LiteralPath $original -Destination $dir
    }
    [IO.Directory]::Delete($save)
    if((Fingerprint | ConvertTo-Json -Compress) -ne $before -or (Get-ChildItem -LiteralPath $driver -Force) -or (Get-FileHash -LiteralPath $exe).Hash -ne $entry.sha256){throw 'Shared runtime verification failed'}
    $post=& $guard postflight --stage qa --version $v --before "$run\preflight.json" --json
    $rc=$LASTEXITCODE
    $post | Set-Content "$run\postflight.json" -Encoding UTF8
    if($rc -ne 0){throw "QA postflight failed: $post"}
    'PASS: shared EXE, original plugin and config unchanged; QA driver removed' | Tee-Object -FilePath "$run\restore.txt"
}
