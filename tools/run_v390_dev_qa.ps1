# Historical compatibility: preview only. No legacy caller can silently modify shared/.
param([switch]$DriverOnly)
$scenario=if($DriverOnly){'baseline'}else{'smoke'}
& "$PSScriptRoot/run_shared_qa.ps1" -Version 3.9.0 -Scenario $scenario
