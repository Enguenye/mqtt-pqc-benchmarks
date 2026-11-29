param([string]$Source = (Join-Path $PSScriptRoot 'source_capture.txt'))

$ErrorActionPreference = 'Stop'
$exporter = Join-Path $PSScriptRoot '../../../ESP-32 MQTT PQC tests/results/esp32_2026-09-23/export.ps1'
& $exporter -Source $Source -OutputDirectory $PSScriptRoot -MaxSamples 30 -MaxMqttSamples 60
if (-not $?) { throw 'NodeMCU export failed' }

$mqtt = @(Import-Csv -LiteralPath (Join-Path $PSScriptRoot 'experiment_2_mqtt.csv'))
$groups = @($mqtt | Group-Object transport)
if ($groups.Count -ne 3 -or @($groups | Where-Object Count -ne 60).Count) {
    throw 'Expected exactly 60 retained samples for each of the three MQTT transports'
}
