param(
    [string]$Source = 'C:\Users\user\.codex\attachments\2974634b-68c0-4c31-944e-05a09a956955\pasted-text.txt',
    [string]$OutputDirectory = $PSScriptRoot,
    [string]$ReplacementMqttSource = '',
    [string]$InitialSection = '',
    [string[]]$ExcludeTransports = @(),
    [ValidateRange(1, 100000)][int]$MaxSamples = 30,
    [ValidateRange(0, 100000)][int]$MaxMqttSamples = 0,
    [ValidateRange(1, 100000)][int]$WarmupSamples = 1
)

$ErrorActionPreference = 'Stop'
$records = [System.Collections.Generic.List[object]]::new()
$configs = [System.Collections.Generic.List[object]]::new()
$section = ''
$configId = $null
$lineNumber = 0
New-Item -ItemType Directory -Path $OutputDirectory -Force | Out-Null

function Export-UnionCsv($Rows, [string]$Name) {
    $columns = [System.Collections.Generic.List[string]]::new()
    foreach ($row in $Rows) {
        foreach ($property in $row.PSObject.Properties) {
            if (-not $columns.Contains($property.Name)) { $columns.Add($property.Name) }
        }
    }
    $Rows | Select-Object -Property $columns.ToArray() |
        Export-Csv -LiteralPath (Join-Path $OutputDirectory $Name) -NoTypeInformation -Encoding UTF8
}

$inputs = @($Source)
if ($ReplacementMqttSource) { $inputs += $ReplacementMqttSource }
foreach ($inputPath in $inputs) {
$isReplacement = $ReplacementMqttSource -and $inputPath -eq $ReplacementMqttSource
$section = if ($isReplacement) { 'Exp 2' } else { $InitialSection }
$configId = $null
$lineNumber = 0
foreach ($line in Get-Content -LiteralPath $inputPath -Encoding UTF8) {
    $lineNumber++
    $text = $line.Trim()
    if ($text -in @('ML:KEM', 'EXP-2:')) {
        $section = if ($text -eq 'ML:KEM') { 'ML-KEM' } else { 'Exp 2' }
        $configId = $null
        continue
    }
    if ($text -match '^(EC|ML-KEM|HQC|NTRU|FRODOKEM|Exp 2):?$' -or $text -match '^EXP:[12]$') {
        $section = $text.TrimEnd(':')
        $configId = $null
        continue
    }
    if ($text -notmatch '^\{\s*"') { continue }
    try { $record = $text | ConvertFrom-Json } catch {
        throw "Invalid JSON at source line ${lineNumber}: $_"
    }
    if ($ReplacementMqttSource -and -not $isReplacement -and
        ($record.kind -eq 'mqtt_loopback' -or
        ($record.kind -eq 'build_config' -and $record.experiment_mode -eq 2))) { continue }
    if ($isReplacement -and $record.kind -ne 'mqtt_loopback' -and
        -not ($record.kind -eq 'build_config' -and $record.experiment_mode -eq 2)) {
        throw "Unexpected non-MQTT record in replacement capture at line $lineNumber"
    }
    if ($record.kind -eq 'build_config') {
        $configId = 'config_{0:D2}' -f ($configs.Count + 1)
        $target = [ordered]@{ source_section = $section; source_line = $lineNumber; build_config_id = $configId }
        foreach ($property in $record.PSObject.Properties) {
            $value = $property.Value
            if ($null -ne $value -and ($value -is [System.Array] -or $value -is [pscustomobject])) {
                $value = ConvertTo-Json -InputObject $value -Depth 30 -Compress
            }
            $target[$property.Name] = $value
        }
        $configs.Add([pscustomobject]$target)
    } elseif ($record.kind -in @('pqc_only', 'bearssl_x25519_only', 'mqtt_loopback')) {
        $target = [ordered]@{ source_section = $section; source_line = $lineNumber; build_config_id = $configId }
        foreach ($property in $record.PSObject.Properties) { $target[$property.Name] = $property.Value }
        $records.Add([pscustomobject]$target)
    } else {
        throw "Unexpected JSON record kind '$($record.kind)' at line $lineNumber"
    }
}
}

$retained = [System.Collections.Generic.List[object]]::new()
$selection = [System.Collections.Generic.List[object]]::new()
$audit = [System.Collections.Generic.List[object]]::new()
foreach ($group in ($records | Group-Object source_section, build_config_id, algorithm, transport, measurement_diagnostics)) {
    $rows = @($group.Group | Sort-Object source_line)
    $excluded = $rows[0].kind -eq 'mqtt_loopback' -and $rows[0].transport -in $ExcludeTransports
    $mqttOverride = $rows[0].kind -eq 'mqtt_loopback' -and $MaxMqttSamples -gt 0
    $limit = if ($mqttOverride) { $MaxMqttSamples } else { $MaxSamples }
    $skip = [math]::Max([math]::Min($WarmupSamples, $rows.Count), $rows.Count - $limit)
    $warmupCount = if ($mqttOverride) { $skip } else { [math]::Min($WarmupSamples, $rows.Count) }
    if ($excluded) { $skip = $rows.Count; $warmupCount = 0 }
    for ($i = 0; $i -lt $rows.Count; $i++) {
        $row = $rows[$i]
        $keep = $i -ge $skip
        $decision = if ($excluded) { 'excluded_transport' } elseif ($keep) { 'kept' } elseif ($i -lt $warmupCount) { 'warmup' } else { 'older_sample_cap' }
        $audit.Add([pscustomobject][ordered]@{
            source_section = $row.source_section; source_line = $row.source_line
            build_config_id = $row.build_config_id; algorithm = $row.algorithm
            transport = $row.transport; sample = $row.sample; decision = $decision
        })
        if ($keep) { $retained.Add($row) }
    }
    $selection.Add([pscustomobject][ordered]@{
        source_section = $rows[0].source_section; build_config_id = $rows[0].build_config_id
        algorithm = $rows[0].algorithm; transport = $rows[0].transport
        input_samples = $rows.Count; sample_limit = $limit; warmup_removed = $warmupCount
        cap_removed = $(if ($excluded) { 0 } else { $skip - $warmupCount })
        excluded_samples = $(if ($excluded) { $rows.Count } else { 0 })
        retained_samples = $rows.Count - $skip
        first_retained_sample = $(if ($skip -lt $rows.Count) { $rows[$skip].sample } else { $null })
        last_retained_sample = $(if ($skip -lt $rows.Count) { $rows[-1].sample } else { $null })
    })
}
if ($audit.Count -ne $records.Count) { throw 'Selection audit lost input records' }
if (@($selection | Where-Object { $_.retained_samples -gt $_.sample_limit }).Count) { throw 'Sample cap exceeded' }
$records = @($retained | Sort-Object source_line)
$crypto = @($records | Where-Object kind -ne 'mqtt_loopback')
$mqtt = @($records | Where-Object kind -eq 'mqtt_loopback')
Export-UnionCsv $crypto 'experiment_1_crypto.csv'
Export-UnionCsv $mqtt 'experiment_2_mqtt.csv'
Export-UnionCsv $configs 'build_configurations.csv'
Export-UnionCsv $selection 'selection_counts.csv'
Export-UnionCsv @($audit | Sort-Object source_line) 'selection_audit.csv'

$summary = foreach ($group in ($records | Group-Object source_section, algorithm, transport, measurement_diagnostics)) {
    $first = $group.Group[0]
    $valid = @($group.Group | Where-Object ok -eq $true)
    $row = [ordered]@{
        source_section = $first.source_section
        experiment = $(if ($first.kind -eq 'mqtt_loopback') { 2 } else { 1 })
        algorithm = $first.algorithm
        transport = $first.transport
        measurement_diagnostics = $first.measurement_diagnostics
        samples = $group.Count
        successful_samples = $valid.Count
        failed_samples = $group.Count - $valid.Count
    }
    foreach ($metric in @('total_us', 'keypair_us', 'encaps_us', 'decaps_us', 'tls_handshake_us', 'tls_setup_us', 'tls_exchange_us', 'tcp_connect_us', 'mqtt_connect_protocol_us', 'loopback_latency_ms', 'heap_peak_delta_observed_b')) {
        $values = @($valid | ForEach-Object { if ($null -ne $_.$metric) { [double]$_.$metric } })
        $stats = $values | Measure-Object -Average -Minimum -Maximum
        foreach ($stat in @('Average', 'Minimum', 'Maximum')) {
            $row["${metric}_$($stat.ToLower())"] = if ($values.Count) {
                ([math]::Round($stats.$stat, 3)).ToString([cultureinfo]::InvariantCulture)
            } else { $null }
        }
    }
    [pscustomobject]$row
}
Export-UnionCsv @($summary) 'summary.csv'
$capturePath = Join-Path $OutputDirectory 'source_capture.txt'
if ([IO.Path]::GetFullPath($Source) -ne [IO.Path]::GetFullPath($capturePath)) {
    Copy-Item -LiteralPath $Source -Destination $capturePath
}
if ($ReplacementMqttSource) {
    $mqttCapturePath = Join-Path $OutputDirectory 'source_capture_exp2_updated.txt'
    if ([IO.Path]::GetFullPath($ReplacementMqttSource) -ne [IO.Path]::GetFullPath($mqttCapturePath)) {
        Copy-Item -LiteralPath $ReplacementMqttSource -Destination $mqttCapturePath
    }
}

# Round-trip validation catches dropped rows, columns, and changed scalar values.
foreach ($entry in @(@{ Rows = $crypto; File = 'experiment_1_crypto.csv' }, @{ Rows = $mqtt; File = 'experiment_2_mqtt.csv' })) {
    $loaded = @(Import-Csv -LiteralPath (Join-Path $OutputDirectory $entry.File))
    if ($loaded.Count -ne $entry.Rows.Count) { throw "Row count mismatch: $($entry.File)" }
    for ($i = 0; $i -lt $loaded.Count; $i++) {
        foreach ($property in $entry.Rows[$i].PSObject.Properties) {
            if ($loaded[$i].($property.Name) -cne [string]$property.Value) {
                throw "Round-trip mismatch: $($entry.File), row $i, $($property.Name)"
            }
        }
    }
}
$summary | Select-Object source_section, algorithm, transport, samples, successful_samples, failed_samples | Format-Table -AutoSize
$selection | Format-Table -AutoSize
Write-Output "Validated $($crypto.Count) crypto samples, $($mqtt.Count) MQTT samples, $($configs.Count) build configurations."
