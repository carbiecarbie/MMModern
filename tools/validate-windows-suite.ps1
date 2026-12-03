# Verify a native Windows build around the existing full-suite runner.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$BuildDir,
    [string]$CTest = 'ctest',
    [ValidateRange(0, 256)][int]$Jobs = 0,
    [string]$Configuration = ''
)
$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $BuildDir).Path
$results = Join-Path $build 'ctest-results'
function Get-CheckoutIdentity {
    $value = & python -B (Join-Path $PSScriptRoot 'checkout_identity.py') --build-dir $build
    if ($LASTEXITCODE -ne 0 -or !$value) { throw 'Cannot identify this checkout and build' }
    return $value
}
function Get-BuildHashes {
    (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $build 'CMakeCache.txt')).Hash,
    (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $build 'mmodern.exe')).Hash
}
$before = Get-CheckoutIdentity
& cmake --build $build --parallel 4
if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
$built = Get-CheckoutIdentity
if ($built -cne $before) { throw 'Checkout changed during the Windows build' }
$hashes = @(Get-BuildHashes)
$previous = @(Get-ChildItem -Directory -LiteralPath $results -ErrorAction SilentlyContinue | ForEach-Object Name)
& (Join-Path $PSScriptRoot 'run-full-ctest.ps1') -BuildDir $build -Jobs $Jobs -CTest $CTest -Configuration $Configuration
$code = $LASTEXITCODE
$after = Get-CheckoutIdentity
$runs = @(Get-ChildItem -Directory -LiteralPath $results | Where-Object { $_.Name -notin $previous })
if ($runs.Count -ne 1 -or !(Test-Path -LiteralPath (Join-Path $runs[0].FullName 'summary.txt'))) {
    throw 'Expected the summary of exactly one new sequential suite'
}
$stable = $before -ceq $after -and !(Compare-Object $hashes @(Get-BuildHashes) -SyncWindow 0)
$complete = $false
if ($code -eq 0) {
    & python -B (Join-Path $PSScriptRoot 'checkout_identity.py') --build-dir $build --ctest $CTest "--configuration=$Configuration" --check-log (Join-Path $runs[0].FullName 'full.log')
    $complete = $LASTEXITCODE -eq 0
}
$evidence = [ordered]@{
    before = $before | ConvertFrom-Json
    afterBuild = $built | ConvertFrom-Json
    afterTests = $after | ConvertFrom-Json
    build = $build
    cacheSha256 = $hashes[0]
    executableSha256 = $hashes[1]
    suiteExit = $code
    valid = ($stable -and $complete)
}
$evidence | ConvertTo-Json | Set-Content -Encoding UTF8 -LiteralPath (Join-Path $runs[0].FullName 'identity.json')
if (!$stable) { throw 'Checkout or build changed during the Windows suite' }
if ($code -eq 0 -and !$complete) { throw 'Incomplete CTest output' }
exit $code
