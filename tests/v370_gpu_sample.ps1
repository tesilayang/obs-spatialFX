param([Parameter(Mandatory=$true)][string]$Output,[Parameter(Mandatory=$true)][int]$ProcessId,[int]$Seconds=60)
$ErrorActionPreference='Stop'
$samples=@();$watch=[Diagnostics.Stopwatch]::StartNew()
while($watch.Elapsed.TotalSeconds -lt $Seconds){
 $counter=@((Get-Counter '\GPU Engine(*)\Utilization Percentage','\GPU Process Memory(*)\Dedicated Usage','\GPU Process Memory(*)\Shared Usage' -SampleInterval 1 -MaxSamples 1 -ErrorAction SilentlyContinue).CounterSamples|Where-Object {$_.Status -in @(0,1) -and $_.InstanceName -like "pid_${ProcessId}_*"})
 if(!@($counter|Where-Object Path -like '*\utilization percentage').Count){throw 'GPU counter unavailable for OBS process'}
 $gpu=@($counter|ForEach-Object {@{instance=$_.InstanceName;path=$_.Path;value=$_.CookedValue}})
 $p=Get-Process -Id $ProcessId;$samples+=@{utc=[DateTime]::UtcNow.ToString('o');private_bytes=$p.PrivateMemorySize64;working_set_bytes=$p.WorkingSet64;gpu=$gpu}
 @{elapsedSeconds=$watch.Elapsed.TotalSeconds;pid=$ProcessId;samples=$samples}|ConvertTo-Json -Depth 7|Set-Content -LiteralPath $Output -Encoding UTF8
}
Write-Output ('GPU samples='+$samples.Count)
