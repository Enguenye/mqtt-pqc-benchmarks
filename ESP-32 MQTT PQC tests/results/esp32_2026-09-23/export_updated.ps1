param([string]$MqttSource = (Join-Path $PSScriptRoot 'source_capture_exp2_updated.txt'))

$ErrorActionPreference = 'Stop'
$cryptoPath = Join-Path $PSScriptRoot 'experiment_1_crypto.csv'
$cryptoHash = (Get-FileHash -LiteralPath $cryptoPath).Hash
& (Join-Path $PSScriptRoot 'export.ps1') `
    -Source (Join-Path $PSScriptRoot 'source_capture.txt') `
    -ReplacementMqttSource $MqttSource -OutputDirectory $PSScriptRoot `
    -MaxSamples 30 -MaxMqttSamples 60
if (-not $?) { throw 'Updated ESP32 export failed' }
if ((Get-FileHash -LiteralPath $cryptoPath).Hash -ne $cryptoHash) {
    throw 'Experiment 1 CSV unexpectedly changed'
}
$mqtt = @(Import-Csv -LiteralPath (Join-Path $PSScriptRoot 'experiment_2_mqtt.csv'))
$groups = @($mqtt | Group-Object transport)
if ($groups.Count -ne 3 -or @($groups | Where-Object Count -ne 60).Count) {
    throw 'Expected exactly 60 samples per MQTT transport'
}
Write-Output 'Verified: Experiment 1 unchanged; Experiment 2 has 60 samples per transport.'
