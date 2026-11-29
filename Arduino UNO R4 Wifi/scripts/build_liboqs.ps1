param([string]$Source = (Join-Path $PSScriptRoot '../../liboqs'))
$ErrorActionPreference = 'Stop'
$projectDir = Split-Path $PSScriptRoot -Parent
$sourceDir = (Resolve-Path -LiteralPath $Source).Path
$buildDir = Join-Path $projectDir '.pio/liboqs-unor4'
$installDir = Join-Path $projectDir 'lib/liboqs_unor4'
$toolchain = Join-Path $projectDir 'cmake/arm-unor4.cmake'
$ninja = (Get-Command ninja -ErrorAction Stop).Source
$cmake = (Get-Command cmake -ErrorAction Stop).Source
& $cmake -S $sourceDir -B $buildDir -G Ninja "-DCMAKE_MAKE_PROGRAM=$ninja" "-DCMAKE_TOOLCHAIN_FILE=$toolchain" '-DCMAKE_BUILD_TYPE=MinSizeRel' '-DOQS_BUILD_ONLY_LIB=ON' '-DOQS_MINIMAL_BUILD=KEM_ml_kem_512;KEM_hqc_1;KEM_ntru_hps2048509;KEM_frodokem_640_shake' '-DOQS_USE_OPENSSL=OFF' '-DOQS_EMBEDDED_BUILD=ON' '-DOQS_MEMOPT_BUILD=ON' '-DOQS_DIST_BUILD=OFF' '-DOQS_OPT_TARGET=generic' '-DBUILD_SHARED_LIBS=OFF' "-DCMAKE_INSTALL_PREFIX=$installDir"
if ($LASTEXITCODE -ne 0) { throw 'liboqs configure failed' }
& $cmake --build $buildDir --parallel 4
if ($LASTEXITCODE -ne 0) { throw 'liboqs build failed' }
& $cmake --install $buildDir
if ($LASTEXITCODE -ne 0) { throw 'liboqs install failed' }
Copy-Item -LiteralPath (Join-Path $sourceDir 'LICENSE.txt') -Destination $installDir
$stackReports = Get-ChildItem -LiteralPath $buildDir -Recurse -Filter '*.su'
$stackRows = foreach ($report in $stackReports) {
    foreach ($line in Get-Content -LiteralPath $report.FullName) {
        $columns = $line -split "`t"
        if ($columns.Count -ge 3) {
            [pscustomobject]@{ Function = $columns[0]; FrameBytes = [int]$columns[1]; Kind = $columns[2] }
        }
    }
}
$stackRows | Sort-Object FrameBytes -Descending | Export-Csv -NoTypeInformation -LiteralPath (Join-Path $installDir 'stack-frames.csv')
$revision = & git -C $sourceDir rev-parse HEAD
$dirtyFiles = @(& git -C $sourceDir status --porcelain)
[ordered]@{
    Source = $sourceDir
    Revision = $revision
    ModifiedFiles = $dirtyFiles
    ArchiveSHA256 = (Get-FileHash -LiteralPath (Join-Path $installDir 'lib/liboqs.a')).Hash
    Architecture = 'Cortex-M4, Thumb, hard float, -Os, portable C, OQS_MEMOPT_BUILD'
} | ConvertTo-Json -Depth 3 | Set-Content -LiteralPath (Join-Path $installDir 'build-info.json')
