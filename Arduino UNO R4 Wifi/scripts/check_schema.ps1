param([string]$Reference = (Join-Path $PSScriptRoot '../../ESP-32 MQTT PQC tests'))
$ErrorActionPreference = 'Stop'
$project = Split-Path $PSScriptRoot -Parent
# Compare serialized field names, including their order, with the ESP32 emitters.
foreach ($file in @('experiment_runner.cpp', 'mqtt_tls_pubsub.cpp')) {
    $referenceText = Get-Content -Raw -LiteralPath (Join-Path $Reference "src/$file")
    $targetText = Get-Content -Raw -LiteralPath (Join-Path $project "src/$file")
    $pattern = '\\"([a-z][a-z0-9_]*)\\":'
    $expected = @([regex]::Matches($referenceText, $pattern) | ForEach-Object { $_.Groups[1].Value })
    $actual = @([regex]::Matches($targetText, $pattern) | ForEach-Object { $_.Groups[1].Value })
    if ($expected.Count -eq 0 -or ($expected -join ',') -cne ($actual -join ',')) {
        throw "JSON schema differs from ESP32 in $file"
    }
    Write-Output "$file : $($actual.Count) JSON fields match the ESP32 schema and order"
}
