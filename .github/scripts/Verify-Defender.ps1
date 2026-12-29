param(
    [Parameter(Mandatory=$true)][string]$Directory,
    [Parameter(Mandatory=$true)][string]$ExpectedExeHash
)
$ErrorActionPreference = 'Stop'
# Native Defender commands have documented, distinct non-zero exit statuses.
$PSNativeCommandUseErrorActionPreference = $false
$root = (Resolve-Path -LiteralPath $Directory).Path
$exe = Join-Path $root 'AvatarStudio.exe'
if (!(Test-Path -LiteralPath $exe -PathType Leaf)) {
    throw 'The expected executable is missing; no security verdict can be issued.'
}
$before = (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash
if ($before -ne $ExpectedExeHash) { throw 'Executable hash does not match the expected artifact.' }
Write-Host "SHA256: $before"
Write-Host "Authenticode: $((Get-AuthenticodeSignature -LiteralPath $exe).Status)"

# Never modify or disable protection to obtain a successful scan.
$status = Get-MpComputerStatus
if (!$status.AMServiceEnabled -or !$status.AntivirusEnabled -or $status.AMRunningMode -ne 'Normal') {
    throw 'Microsoft Defender Antivirus is not active in this environment. Scan unavailable; do not distribute.'
}
Update-MpSignature
$status = Get-MpComputerStatus
Write-Host "Defender engine: $($status.AMEngineVersion); intelligence: $($status.AntivirusSignatureVersion); updated: $($status.AntivirusSignatureLastUpdated)"
if (!$status.AMServiceEnabled -or !$status.AntivirusEnabled -or $status.AMRunningMode -ne 'Normal' -or
    !$status.AntivirusSignatureLastUpdated -or $status.AntivirusSignatureLastUpdated -lt (Get-Date).AddDays(-2)) {
    throw 'Defender state or security intelligence is not suitable for verification.'
}
# Use the synchronous, official scanner. Leave remediation enabled.
$scanner = Join-Path $env:ProgramData "Microsoft/Windows Defender/Platform/$($status.AMProductVersion)/MpCmdRun.exe"
if (!(Test-Path -LiteralPath $scanner -PathType Leaf)) {
    $scanner = Join-Path $env:ProgramFiles 'Windows Defender/MpCmdRun.exe'
}
if (!(Test-Path -LiteralPath $scanner -PathType Leaf)) {
    throw 'Microsoft Defender command-line scanner not found.'
}
# Fail closed if the scanner cannot establish that every package item is in scope.
# CheckExclusion returns 1 for a non-excluded path, 0 for an excluded path.
$targets = @($root) + @(Get-ChildItem -LiteralPath $root -File -Recurse | ForEach-Object { $_.FullName })
foreach ($target in $targets) {
    $scope = & $scanner -CheckExclusion -Path $target 2>&1
    $scopeCode = $LASTEXITCODE
    $scope | Out-Host
    if ($scopeCode -ne 1 -or ($scope | Out-String) -notmatch '(?i)not.*exclu') {
        throw 'Defender could not establish that the package path is included in scanning. Distribution blocked.'
    }
}
$scanStarted = Get-Date
& $scanner -Scan -ScanType 3 -File $root
$scanResult = $LASTEXITCODE
# A zero exit code can include successful remediation; inspect detections too.
$detections = @(Get-MpThreatDetection | Where-Object {
    $_.InitialDetectionTime -ge $scanStarted -or
    @($_.Resources | Where-Object {
        $_.IndexOf($root, [StringComparison]::OrdinalIgnoreCase) -ge 0
    }).Count -gt 0
})
if ($detections.Count -gt 0) {
    $detections | Format-List ThreatID,InitialDetectionTime,ActionSuccess,Resources | Out-Host
    throw 'Microsoft Defender recorded a threat in the package. Distribution blocked.'
}
if ($scanResult -ne 0) { throw "Defender scanner failed or recorded a threat (exit $scanResult). Distribution blocked." }
if (!(Test-Path -LiteralPath $exe -PathType Leaf) -or
    (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash -ne $before) {
    throw 'The executable is missing or changed after the scan. Distribution blocked.'
}
Write-Host 'The active Defender scan reported no detection for these package files. This is not a guarantee of safety.'
