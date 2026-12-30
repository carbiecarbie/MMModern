# Builds the APK: docs/dependencies.md#android-build. The trees default to the
# environment variables named here.
param([string]$Sdl2=$env:MMODERN_ANDROID_SDL2,
 [string]$Deps=$env:MMODERN_ANDROID_DEPS,
 [string]$ScummVm=$env:SCUMMVM_SOURCE_DIR,
 [string]$ScummVmBuild=$env:MMODERN_ANDROID_SCUMMVM_BUILD)
foreach ($tree in 'Sdl2','Deps','ScummVm','ScummVmBuild') {
 $path=(Get-Variable $tree).Value
 if (-not $path -or -not (Test-Path -LiteralPath $path -PathType Container)) { Write-Error "-$tree needs an existing folder"; exit 1 }
}
if (-not $env:ANDROID_HOME) { $env:ANDROID_HOME="$env:LOCALAPPDATA\Android\Sdk" }
Push-Location $PSScriptRoot
try { & .\gradlew.bat --console=plain "-Pdeps=$Deps" "-Psdl2=$Sdl2" "-PscummvmSource=$ScummVm" "-PscummvmBuild=$ScummVmBuild" assembleDebug; exit $LASTEXITCODE }
finally { Pop-Location }
