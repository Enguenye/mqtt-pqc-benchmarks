param([string]$Source = (Join-Path $PSScriptRoot 'source_capture.txt'))

$ErrorActionPreference = 'Stop'
$exporter = Join-Path $PSScriptRoot '../../../ESP-32 MQTT PQC tests/results/esp32_2026-09-23/export.ps1'
& $exporter -Source $Source -OutputDirectory $PSScriptRoot -InitialSection 'EC' `
    -MaxSamples 30 -MaxMqttSamples 60 -ExcludeTransports 'tls_x25519_mlkem768'
if (-not $?) { throw 'UNO R4 export failed' }

$crypto = @(Import-Csv -LiteralPath (Join-Path $PSScriptRoot 'experiment_1_crypto.csv'))
$mqtt = @(Import-Csv -LiteralPath (Join-Path $PSScriptRoot 'experiment_2_mqtt.csv'))
$cryptoGroups = @($crypto | Group-Object source_section, algorithm)
$mqttGroups = @($mqtt | Group-Object transport)
if ($cryptoGroups.Count -ne 3 -or @($cryptoGroups | Where-Object Count -ne 30).Count) {
    throw 'Expected 30 samples each for standalone EC, ML-KEM, and accompanying EC'
}
if ($mqttGroups.Count -ne 2 -or @($mqttGroups | Where-Object Count -ne 60).Count -or
    @($mqtt | Where-Object { $_.transport -notin @('tls_x25519', 'plain_mqtt') }).Count) {
    throw 'Expected 60 samples each for X25519 TLS and plain MQTT only'
}
if (@($crypto | Where-Object { $_.algorithm -notin @('ML-KEM-512', 'BearSSL-X25519-BLAKE2b') }).Count) {
    throw 'Unexpected crypto algorithm in exported results'
}
Write-Output 'UNO R4 selection verified: 90 crypto rows, 120 MQTT rows, no hybrid TLS rows.'
