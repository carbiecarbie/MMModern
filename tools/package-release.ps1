# Packages the tested build-rel executable as a Windows release zip.
# The executable is stripped into a staging copy; the build tree is untouched.
param(
	[string]$BuildDir = 'build-rel',
	[Parameter(Mandatory = $true)][string]$OutputDir,
	[string]$Ucrt64 = 'C:\msys64\ucrt64\bin',
	[string]$Ldd = 'C:\msys64\usr\bin\ldd.exe'
)
$ErrorActionPreference = 'Stop'
$repository = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$version = ([regex]::Match((Get-Content (Join-Path $repository 'CMakeLists.txt') -Raw), 'project\(MMModern VERSION ([0-9.]+)')).Groups[1].Value
$scummvm = ([regex]::Match((Get-Content (Join-Path $repository 'docs/dependencies.md') -Raw), 'checkout --detach ([0-9a-f]{40})')).Groups[1].Value
if (-not $version -or -not $scummvm) { throw 'Cannot read the project version or pinned ScummVM revision' }
$cacheText = Get-Content (Join-Path (Join-Path $repository $BuildDir) 'CMakeCache.txt') -Raw
$scummvmSource = ([regex]::Match($cacheText, '(?m)^SCUMMVM_SOURCE_DIR:PATH=(.+)\r?$')).Groups[1].Value.Trim()
if (-not (Test-Path (Join-Path $scummvmSource 'LICENSES/COPYING.LGPL'))) { throw 'Cannot find the pinned LGPL license' }
$pacman = Join-Path (Split-Path $Ldd) 'pacman.exe'
$packageLines = @(& $pacman -Q mingw-w64-ucrt-x86_64-SDL2 mingw-w64-ucrt-x86_64-zlib mingw-w64-ucrt-x86_64-libwinpthread mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-libvorbis mingw-w64-ucrt-x86_64-libogg)
if ($LASTEXITCODE) { throw 'pacman version query failed' }
# Notices and retained license texts describe these upstream releases. MSYS2
# package revisions may vary, but another upstream version needs a notice audit.
$expectedAudioVersions = @{
	'mingw-w64-ucrt-x86_64-libvorbis' = '1.3.7'
	'mingw-w64-ucrt-x86_64-libogg' = '1.3.6'
}
foreach ($package in $expectedAudioVersions.Keys) {
	$entry = @($packageLines | Where-Object { $_ -match "^$([regex]::Escape($package))\s+" })
	if ($entry.Count -ne 1 -or $entry[0] -notmatch '^\S+\s+(\S+)$') {
		throw "Cannot read pacman version for $package"
	}
	$installed = $Matches[1]
	$upstream = ($installed -replace '^\d+:', '') -replace '-[^-]+$', ''
	$expected = $expectedAudioVersions[$package]
	if ($upstream -cne $expected) {
		throw "Unsupported $package version $installed. Release notices and retained license texts require upstream $expected; audit them before packaging another version."
	}
}
$packages = $packageLines -join "`r`n  "
$output = [IO.Path]::GetFullPath($OutputDir)
if ($output.Equals($repository, [StringComparison]::OrdinalIgnoreCase) -or $output.StartsWith($repository + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) { throw 'Output must be outside the repository' }
$name = "MMModern-$version-windows-x64"
$zip = Join-Path $output "$name.zip"
$stage = Join-Path $output $name
if ((Test-Path $zip) -or (Test-Path $stage)) { throw "Output already exists: $zip or $stage" }
$exe = Join-Path (Resolve-Path (Join-Path $repository $BuildDir)).Path 'mmodern.exe'
New-Item -ItemType Directory -Force $stage | Out-Null

& (Join-Path $Ucrt64 'strip.exe') --strip-debug -o (Join-Path $stage 'mmodern.exe') $exe
if ($LASTEXITCODE) { throw 'strip failed' }
# Copy exactly the non-system DLLs ldd resolves, and only from UCRT64.
$dlls = & $Ldd (Join-Path $stage 'mmodern.exe') | ForEach-Object {
	if ($_ -match '^\s*(\S+\.dll) => (\S+)') {
		if ($Matches[2] -like '/ucrt64/bin/*') { $Matches[1] }
		elseif ($Matches[2] -notlike '/c/WINDOWS/*') { throw "Unexpected runtime dependency: $_" }
	}
}
if ($LASTEXITCODE) { throw 'ldd failed' }
foreach ($dll in $dlls) { Copy-Item (Join-Path $Ucrt64 $dll) $stage }

Copy-Item (Join-Path $repository 'LICENSE') (Join-Path $stage 'LICENSE.txt')
Copy-Item (Join-Path $repository 'README.md') (Join-Path $stage 'README.md')
# Upstream license texts as installed by MSYS2, next to the libraries they cover.
$licenses = Join-Path $stage 'licenses'
New-Item -ItemType Directory $licenses | Out-Null
Copy-Item (Join-Path $scummvmSource 'LICENSES/COPYING.LGPL') (Join-Path $licenses 'Nuked-LGPL.txt')
Copy-Item (Join-Path $scummvmSource 'LICENSES/COPYING.LGPL') (Join-Path $licenses 'MT32-LGPL.txt')
foreach ($notice in 'SC55-NOTICE.txt','SC55-GPL.txt') {
 Copy-Item (Join-Path (Split-Path $exe) "sc55\$notice") (Join-Path $licenses $notice)
}
$mt32Sha1Source = Get-Content (Join-Path $scummvmSource 'audio/softsynth/mt32/sha1/sha1.cpp') -Raw
$mt32Sha1Notice = [regex]::Match($mt32Sha1Source, '(?s)^/\*.*?\*/')
if (-not $mt32Sha1Notice.Success) { throw 'Cannot find the pinned mt32emu SHA-1 license notice' }
Set-Content -LiteralPath (Join-Path $licenses 'MT32-SHA1.txt') -Value $mt32Sha1Notice.Value -Encoding UTF8
# MSYS2 libvorbis 1.3.7 omits COPYING; retain the upstream release text here.
Copy-Item (Join-Path $PSScriptRoot 'release\licenses\Vorbis-COPYING.txt') (Join-Path $licenses 'Vorbis.txt')
$share = Join-Path (Split-Path $Ucrt64) 'share\licenses'
foreach ($pair in @(@('SDL2\LICENSE.txt', 'SDL2.txt'), @('zlib\LICENSE', 'zlib.txt'),
		@('libogg\COPYING', 'Ogg.txt'),
		@('winpthreads\COPYING', 'winpthreads.txt'), @('gcc-libs\COPYING.RUNTIME', 'GCC-runtime-exception.txt'))) {
	Copy-Item (Join-Path $share $pair[0]) (Join-Path $licenses $pair[1])
}
@"
MMModern $version - third-party notices

MMModern is free software under the GNU General Public License version 3 or
later (LICENSE.txt). It contains portions of ScummVM (https://www.scummvm.org/),
also licensed GPL-3.0-or-later.

The included CRT shader adapts zfast_crt_standard, copyright 2017 Greg Hogan
(SoltanGris42), GPL-2.0-or-later. Source: https://github.com/libretro/glsl-shaders/blob/a35069864b4bf30f8c8e740d57206543fb7e745e/crt/shaders/zfast_crt.glsl

The statically linked Nuked OPL3 core is LGPL-2.1-or-later
(licenses\Nuked-LGPL.txt), copyright 2013-2020 Nuke.YKT and 2026 Tony Gies.
It is the Nuked-OPL3-fast 1.8-fast.2 core from the pinned ScummVM source below.

The statically linked mt32emu 2.7.0 core is LGPL-2.1-or-later
(licenses\MT32-LGPL.txt), copyright Dean Beeler, Jerome Fisher and
Sergey V. Mikayev. Its SHA-1 implementation is copyright Micael Hildenborg,
BSD-3-Clause (licenses\MT32-SHA1.txt). It is taken from the pinned ScummVM
audio/softsynth/mt32 source below. MT-32 ROMs are not included.

The Sound Canvas backend is Nuked-SC55, GPL-2.0-or-later.
See licenses\SC55-NOTICE.txt for source and the SHA-256 notice.
No SC-55 ROMs are included.

Corresponding source:
  MMModern  https://github.com/carbiecarbie/MMModern  tag v$version
  ScummVM   https://github.com/scummvm/scummvm.git    revision $scummvm

Bundled runtime libraries, MSYS2 UCRT64 builds (license texts in licenses\):
  SDL2.dll             Simple DirectMedia Layer, zlib license (licenses\SDL2.txt)
  zlib1.dll            zlib, zlib license (licenses\zlib.txt)
  libwinpthread-1.dll  mingw-w64 winpthreads, MIT-style license (licenses\winpthreads.txt)

The GCC runtime (libgcc, libstdc++) is linked statically under the GPL version 3
with the GCC Runtime Library Exception, version 3.1
(licenses\GCC-runtime-exception.txt).

The statically linked libvorbisfile and libvorbis libraries are copyright
2002-2020 Xiph.org Foundation, BSD-3-Clause (licenses\Vorbis.txt).
libogg is linked statically, copyright 2002 Xiph.org Foundation,
BSD-3-Clause (licenses\Ogg.txt).
Upstream license/source releases:
  https://github.com/xiph/vorbis/tree/v1.3.7
  https://github.com/xiph/ogg/tree/v1.3.6

Package versions:
  $packages

No Might and Magic game data is included. The original game is required.
"@ | Set-Content -Encoding ascii (Join-Path $stage 'THIRD-PARTY.txt')
# The launcher finds and remembers the game folder; the batch files only start
# it. Windows batch files need CRLF line endings.
Copy-Item (Join-Path $PSScriptRoot 'release\MMModern-launcher.ps1') $stage
$batch = "@echo off`r`nstart `"`" powershell.exe -NoProfile -STA -WindowStyle Hidden -ExecutionPolicy Bypass -File `"%~dp0MMModern-launcher.ps1`"`r`n"
[IO.File]::WriteAllText((Join-Path $stage 'MMModern.bat'), $batch, [Text.Encoding]::ASCII)

# Name entries explicitly: PowerShell 5.1's archive APIs write '\' separators.
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::Open($zip, [IO.Compression.ZipArchiveMode]::Create)
try {
	foreach ($file in Get-ChildItem $stage -Recurse -File) {
		$entry = "$name/" + $file.FullName.Substring($stage.Length + 1).Replace('\', '/')
		[void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $file.FullName, $entry, [IO.Compression.CompressionLevel]::Optimal)
	}
} finally { $archive.Dispose() }
Get-ChildItem $stage | Select-Object Name, Length | Format-Table -AutoSize | Out-String | Write-Output
Write-Output "Package: $zip ($((Get-Item $zip).Length) bytes)"
