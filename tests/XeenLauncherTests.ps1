param([string]$Launcher,[string]$Exe,[string]$GameDir,[string]$TestRoot,[string]$RomDir,[string]$PlayerExe,[string]$StartupExe)
$ErrorActionPreference='Stop'
$testBase=[IO.Path]::GetFullPath($TestRoot)
$TestRoot=Join-Path $testBase ([guid]::NewGuid().ToString('N'))
. $Launcher
function Check([bool]$Value,[string]$Message) { if (-not $Value) { throw $Message } }
Check ((Get-MMGameWindowHandle ([pscustomobject]@{ HasExited=$true; MainWindowHandle=[IntPtr]123 })) -eq [IntPtr]::Zero) 'Exited game has no activation handle'
Check ((Get-MMGameWindowHandle ([pscustomobject]@{ HasExited=$false; MainWindowHandle=$null })) -eq [IntPtr]::Zero) 'Missing window is never passed to native activation'
Check ((Get-MMGameWindowHandle ([pscustomobject]@{ HasExited=$false; MainWindowHandle=[IntPtr]123 })) -eq [IntPtr]123) 'Live game window handle'
$env:MMODERN_PLAYER_DIR=Join-Path $TestRoot 'player files'
$env:MMODERN_WINDOW_FILE=Join-Path $env:MMODERN_PLAYER_DIR 'window.ini'
$env:MMODERN_LOG_FILE=Join-Path $TestRoot 'logs\mmodern.log'
$env:MMODERN_MT32_ROM_DIR=$RomDir
$env:MMODERN_SETTINGS_FILE=Join-Path $TestRoot 'settings.ini'
New-Item -ItemType Directory -Force $env:MMODERN_PLAYER_DIR | Out-Null
function Get-MMHash([string]$Path) {
    $sha=[Security.Cryptography.SHA256]::Create()
    try { return [BitConverter]::ToString($sha.ComputeHash([IO.File]::ReadAllBytes($Path))) }
    finally { $sha.Dispose() }
}
$installedHash=Get-MMHash (Join-Path $GameDir 'WORLD\XEEN.CFG')
$owned=Join-Path $env:MMODERN_PLAYER_DIR 'XEEN.CFG'
[void](Invoke-MMCommand $Exe @('--sound-setup',$GameDir,'--reset'))
$version=Invoke-MMCommand $Exe @('--version')
Check ($version -match '^MMModern \d+\.\d+\.\d+\r?\n$') 'Version output'
$parsed=ConvertFrom-MMReport "version: MMModern test`r`nlog.file: C:\folder with spaces\logs\mmodern.log`r`nunknown: retained`n"
Check ($parsed['log.file'] -eq 'C:\folder with spaces\logs\mmodern.log') 'Report path parsing'
Check ($parsed['unknown'] -eq 'retained') 'Forward compatible parsing'
Check ((Get-MMGameArguments 'F:\Games\gog\Might and Magic 4-5') -eq '"F:\Games\gog\Might and Magic 4-5"') 'Player command line'
Check ((Get-MMGameArguments 'C:\ends in slash\') -eq '"C:\ends in slash\\"') 'Trailing slash quoting'
Check ((ConvertTo-MMArgument 'a"b') -eq '"a\"b"') 'Quote escaping'
$facts=@{ 'game.status'='usable'; 'game.edition'='World of Xeen (CD)'; 'game.folder'='F:\G'; 'game.exe'='usable for intros and Clouds ending'; 'cfg.source'='owned'
    'sound.music'='Roland LAPC-1 / MT-32; played'; 'sound.speech'='PC Speaker; silent'; 'roms.control'='missing'; 'roms.pcm'='missing'; 'roms.folder'='%LOCALAPPDATA%\MMModern\roms'; 'saves.used-slots'='0' }
$status=@(Get-MMStatusRows $facts)
Check (($status | ForEach-Object Title) -join ',' -eq 'Game,Music,Speech,MT-32 ROMs,Language,Saves') 'Status rows'
Check ($status[1].Level -eq 'warn' -and $status[1].Detail -eq 'Needs your MT-32 ROMs') 'MT-32 without ROMs warns'
Check ($status[2].Level -eq 'warn' -and $status[2].Value -eq 'PC Speaker' -and $status[2].Detail -eq 'No sound in MMModern yet') 'Silent device warns by name'
Check ($status[3].Level -eq 'info' -and $status[5].Value -eq 'No saves yet') 'Missing ROMs are only information'
Check ($status[4].Level -eq 'info' -and $status[4].Value -eq 'English') 'English is the default language'
$russianRow=@(Get-MMStatusRows @{ 'game.status'='usable'; 'language'='Russian'; 'language.translation'='D:\RU' }) | Where-Object Title -eq 'Language'
Check ($russianRow.Level -eq 'ok' -and $russianRow.Value -eq 'Russian' -and $russianRow.Detail -eq 'D:\RU') 'Russian language row'
$refusedRow=@(Get-MMStatusRows @{ 'game.status'='usable'; 'language'='English'; 'language.error'='Unknown file' }) | Where-Object Title -eq 'Language'
Check ($refusedRow.Level -eq 'warn' -and $refusedRow.Value -eq 'English' -and $refusedRow.Detail -like '*Unknown file') 'Refused translation plays English'
Check ((Get-MMLanguageArguments 'Russian' 'D:\RU') -join '|' -eq '--language-setup|--language|russian|--translation|D:\RU') 'Language arguments'
Check ((Get-MMLanguageArguments 'English' '') -join '|' -eq '--language-setup|--language|english') 'English arguments'
Check ((Expand-MMReportPath '%USERPROFILE%\Downloads\world-ru') -eq (Join-Path $env:USERPROFILE 'Downloads\world-ru')) 'Reported translation folder is expanded'
Check ((Expand-MMReportPath '') -eq '') 'No reported translation folder'
$facts['roms.control']='identified (MT-32 control 1.07)'; $facts['roms.pcm']='identified (MT-32 PCM)'; $facts['sound.speech']='None; silent'
$status=@(Get-MMStatusRows $facts)
Check ($status[1].Level -eq 'ok' -and $status[1].Detail -eq 'Chosen in Sound setup' -and $status[2].Level -eq 'ok' -and $status[3].Value -eq 'Found') 'Played devices and found ROMs'
Check ((@(Get-MMStatusRows @{ 'cfg.error'='Malformed' }) | Where-Object Title -eq 'Sound').Level -eq 'warn') 'Damaged owned CFG'
Check ((ConvertTo-MMVolumeLabel '1') -eq 'Yes' -and (ConvertTo-MMVolumeLabel '0') -eq 'No') 'Volume answer labels'
Check ((ConvertFrom-MMVolumeLabel 'Yes') -eq '1' -and (ConvertFrom-MMVolumeLabel 'No') -eq '0') 'Volume answer values'
$report=ConvertFrom-MMReport (Invoke-MMCommand $Exe @('--diagnostics',$GameDir))
Check ($report['game.status'] -eq 'usable') 'Original data detection'
Check ($report['cfg.source'] -eq 'installed') 'Installed CFG'
Check ($report['sound.music'] -eq 'Sound Blaster Pro; played') 'Installed SB Pro music'
Check ($report['sound.speech'] -eq 'Sound Blaster 16; played') 'Installed SB16 digital'
Check ($report['roms.control'] -eq 'identified (MT-32 control 1.07)') 'Control ROM identification'
Check ($report['roms.pcm'] -eq 'identified (MT-32 PCM)') 'PCM identification'
Check ($report['game.data-id'] -eq '0000000000cd0ddd-2d073b21-0000000000ac3f53-6421f2f8') 'Expected CD archive identity'
Check ($report['saves.folder'].EndsWith($report['game.data-id'])) 'Data id and saves directory'
# The known data id is independently checked against the existing save directory below.
$saveRoot=[Environment]::ExpandEnvironmentVariables($report['saves.folder'])
Check (Test-Path -LiteralPath $saveRoot -PathType Container) 'Existing original-data save directory'
$raw=Invoke-MMCommand $Exe @('--diagnostics',$GameDir)
Check (-not $raw.Contains($env:USERPROFILE)) 'Report profile redaction'
Check ($report['settings.file'] -eq $env:MMODERN_SETTINGS_FILE) 'Settings override'
Check ($report['language'] -eq 'English' -and -not $report['language.error']) 'English without a language setting'
$languageOut=ConvertFrom-MMReport (Invoke-MMCommand $Exe @('--language-setup'))
Check ($languageOut['language'] -eq 'english') 'Language setup reports English'
$missingTranslation=Join-Path $TestRoot 'no translation'
$refused=$false; try { [void](Invoke-MMCommand $Exe @('--language-setup','--language','russian','--translation',$missingTranslation)) } catch { $refused=$_.Exception.Message -like '*not found*' }
Check $refused 'Russian without the translation is refused'
Check ((ConvertFrom-MMReport (Invoke-MMCommand $Exe @('--language-setup')))['language'] -eq 'english') 'Refusal keeps English'
[void](Invoke-MMCommand $Exe @('--language-setup','--language','english','--translation',$missingTranslation))
$kept=ConvertFrom-MMReport (Invoke-MMCommand $Exe @('--diagnostics',$GameDir))
Check ($kept['language'] -eq 'English' -and $kept['language.translation'] -eq $missingTranslation) 'English keeps the chosen folder'
$rules=ConvertFrom-MMReport (Invoke-MMCommand $Exe @('--sound-setup',$GameDir))
Check ($rules['speech.0.id'] -eq '6') 'PAS Alt writes digital 6'
$music=@(Get-MMDeviceChoices $rules 'music')
Check (($music | ForEach-Object Name) -join '|' -eq 'Adlib|PC Speaker (effects only)|Sound Blaster|Sound Blaster Pro|Pro-Audio Spectrum|Roland Canvas / GS|Roland LAPC-1 / MT-32|None|Wave Blaster|Roland TAP-10') 'Music rows: played, None, then silent'
Check ($music.Count -eq 10 -and @($music | Where-Object Silent).Count -eq 2) 'Every installer music row stays selectable'
Check (($music | Where-Object Recommended).Label -eq 'Sound Blaster Pro (recommended)') 'Recommended music'
Check (($music | Where-Object Id -eq '4').Label -eq 'Roland LAPC-1 / MT-32 (needs MT-32 ROMs)') 'MT-32 names its ROMs'
$speech=@(Get-MMDeviceChoices $rules 'speech')
Check (($speech | ForEach-Object Name) -join '|' -eq 'Sound Blaster|Sound Blaster Pro|Sound Blaster 16|Pro-Audio Spectrum Alt|None|Adlib|PC Speaker|Pro-Audio Spectrum|Disney Sound Source|Covox Sound Master 2') 'Speech rows: played, None, then silent'
Check (($speech | Where-Object Recommended).Key -eq '9') 'Recommended speech is SB16'
Check ((Get-MMDeviceHint ($music | Where-Object Id -eq '4') 'music' $false) -like 'Put your MT-32*') 'MT-32 hint without ROMs'
$silentMusic=Get-MMDeviceHint ($music | Where-Object Name -eq 'Wave Blaster') 'music' $true
Check ($silentMusic -like 'MMModern does not play*not hear its music and effects*speech device is not affected.') 'Silent music hint names only its device'
$silentSpeech=Get-MMDeviceHint ($speech | Where-Object Name -eq 'Disney Sound Source') 'speech' $true
Check ($silentSpeech -like 'MMModern does not play*not hear its voices and digital sounds*Speech from the CD and the music device are not affected.') 'Silent speech hint names only its device'
Check ((Get-MMDeviceHint ($speech | Where-Object Name -eq 'Covox Sound Master 2') 'speech' $true) -eq "$silentSpeech The intros and endings do not play either.") 'Covox hint names the intros and endings'
Check ($rules['music.0.music-port'] -eq '0x220,0x230,0x240,0x250,0x320,0x330,0x340,0x350') 'TAP-10 port list'
[void](Invoke-MMCommand $Exe @('--sound-setup',$GameDir,'--speech','9','--music','8','--digital-port','0x220','--irq','7','--dma','1','--volume','1'))
$windowFile=Join-Path $env:MMODERN_PLAYER_DIR 'window.ini'
[IO.File]::WriteAllText($windowFile,"music_device=2`ninterface=enhanced`n")
$quick=ConvertFrom-MMReport (Invoke-MMCommand $Exe @('--diagnostics',$GameDir))
$quickSetup=ConvertFrom-MMReport (Invoke-MMCommand $Exe @('--sound-setup',$GameDir))
Check ($quick['sound.music'] -eq 'Sound Blaster; played' -and $quickSetup['active.music'] -eq 'Sound Blaster' -and $quickSetup['current.music'] -eq '8') 'Quick switch hides configured device'
$explicitMusic=ConvertFrom-MMReport (Invoke-MMCommand $Exe @('--diagnostics',$GameDir,'--xeen-cfg',(Join-Path $GameDir 'WORLD\XEEN.CFG')))
Check ($explicitMusic['sound.music'] -eq 'Sound Blaster Pro; played') 'Explicit configuration used quick switch'
[void](Invoke-MMCommand $Exe @('--sound-setup',$GameDir,'--speech','9','--music','8','--digital-port','0x220','--irq','7','--dma','1','--volume','1'))
Check ((Get-Content $windowFile -Raw) -notmatch 'music_device=' -and (Get-Content $windowFile -Raw) -match 'interface=enhanced') 'Sound setup clears only the music choice'
$mt32=ConvertFrom-MMReport (Invoke-MMCommand $Exe @('--diagnostics',$GameDir))
Check ($mt32['cfg.source'] -eq 'owned' -and $mt32['sound.music'] -eq 'Roland LAPC-1 / MT-32; played') 'Owned MT-32'
$override=ConvertFrom-MMReport (Invoke-MMCommand $Exe @('--diagnostics',$GameDir,'--xeen-cfg',(Join-Path $GameDir 'WORLD\XEEN.CFG')))
Check ($override['cfg.source'] -eq 'explicit' -and $override['sound.music'] -eq 'Sound Blaster Pro; played') 'Explicit CFG wins'
# Positive player-entry selection, then renderer refusal: no live UI and no save writes.
$env:SDL_VIDEODRIVER='dummy'
$env:SDL_AUDIODRIVER='dummy'
[void](Invoke-MMCommand $Exe @('--sound-setup',$GameDir,'--speech','1','--music','3'))
function Run-Player([string]$Folder,[string[]]$Overrides=@(),[string]$Program=$PlayerExe) {
    $info=New-Object Diagnostics.ProcessStartInfo
    $info.FileName=$Program; $info.Arguments=(Get-MMGameArguments $Folder) + $(if ($Overrides.Count) { " " + (($Overrides | ForEach-Object { ConvertTo-MMArgument $_ }) -join " ") } else { "" })
    $info.UseShellExecute=$false; $info.CreateNoWindow=$true
    $info.RedirectStandardOutput=$true; $info.RedirectStandardError=$true
    $p=New-Object Diagnostics.Process; $p.StartInfo=$info
    try {
        [void]$p.Start(); $out=$p.StandardOutput.ReadToEndAsync(); $err=$p.StandardError.ReadToEndAsync()
        if (-not $p.WaitForExit(30000)) { $p.Kill(); throw 'Player test hung' }
        return @{ Code=$p.ExitCode; Text=$out.Result+$err.Result }
    } finally { $p.Dispose() }
}
# Exercise the same launcher command line through New and one step in a private slot.
$started=Run-Player $GameDir -Program $StartupExe
Check ($started.Code -eq 0 -and $started.Text.Contains('Player entry reached Vertigo (17,4) West')) ("Player entry failed: " + $started.Text)
$player=Run-Player $GameDir
Check ($player.Text.Contains('sound.music: PC Speaker (effects only); played') -and $player.Text -notmatch 'Music device 7: not supported yet') 'Player audio read owned CFG'
$log=Get-Content -LiteralPath $env:MMODERN_LOG_FILE -Raw
Check ($log -match 'date: ' -and $log -match 'version: MMModern ' -and $log -match 'cfg.source: owned') 'Log header'
Check ($log.Contains('sound.music: PC Speaker (effects only); played')) 'Diagnostic also logged'
Check (-not $log.Contains($env:USERPROFILE)) 'Log profile redaction'
$failure=Run-Player (Join-Path $TestRoot 'missing game')
Check ($failure.Code -ne 0) 'Missing player folder fails'
Check ((Get-Content (Join-Path (Split-Path $env:MMODERN_LOG_FILE) 'mmodern-previous.log') -Raw) -eq $log) 'Previous log rotated'
[IO.File]::WriteAllText($owned,'bad')
$bad=Run-Player $GameDir
Check ($bad.Code -ne 0 -and $bad.Text.Contains($owned)) 'Malformed owned CFG stops player with filename'
$explicit=Run-Player $GameDir @('--xeen-cfg',(Join-Path $GameDir 'WORLD\XEEN.CFG'))
Check (-not $explicit.Text.Contains('Malformed XEEN.CFG') -and $explicit.Text.Contains('sound.music: Sound Blaster Pro; played')) 'Player explicit CFG overrides damaged owned file'
[IO.File]::WriteAllBytes($owned,[IO.File]::ReadAllBytes((Join-Path $GameDir 'WORLD\XEEN.CFG')))
$lock=[IO.File]::Open($owned,'Open','Read','None')
try {
    $unreadable=Run-Player $GameDir
    Check ($unreadable.Code -ne 0 -and $unreadable.Text.Contains($owned) -and $unreadable.Text.Contains('Cannot read')) 'Unreadable owned CFG stops with filename'
} finally { $lock.Dispose() }
$before=(Get-Item $env:MMODERN_LOG_FILE).LastWriteTimeUtc
$dev=Invoke-MMCommand $Exe @('--inspect-party',$GameDir)
Check ($dev.Length -gt 0) 'Developer ignores malformed owned CFG'
Check ((Get-Item $env:MMODERN_LOG_FILE).LastWriteTimeUtc -eq $before) 'Developer writes no log'
[void](Invoke-MMCommand $Exe @('--sound-setup',$GameDir,'--reset'))
Check (-not (Test-Path -LiteralPath $owned)) 'Reset removes malformed owned CFG'
$savedLog=$env:MMODERN_LOG_FILE
$blockedLog=Join-Path $TestRoot 'blocked-log'
New-Item -ItemType Directory -Force $blockedLog | Out-Null
$env:MMODERN_LOG_FILE=$blockedLog
$noLog=Run-Player $GameDir
Check ($noLog.Text -match 'Launcher test renderer refusal') 'Unwritable log does not prevent game entry'
Check (Test-Path -LiteralPath $blockedLog -PathType Container) 'Log rotation must not rename a directory'
$env:MMODERN_LOG_FILE=$savedLog
$missing=ConvertFrom-MMReport (Invoke-MMCommand $Exe @('--diagnostics',(Join-Path $TestRoot 'missing')))
Check ($missing['game.status'] -like 'unusable:*') 'Missing diagnostics is a report'
$env:MMODERN_MT32_ROM_DIR=Join-Path $TestRoot 'empty roms'
New-Item -ItemType Directory -Force $env:MMODERN_MT32_ROM_DIR | Out-Null
$wrongFile=Join-Path $env:MMODERN_MT32_ROM_DIR 'wrong.rom'
if (Test-Path -LiteralPath $wrongFile) { Remove-Item -LiteralPath $wrongFile }
$missingRom=ConvertFrom-MMReport (Invoke-MMCommand $Exe @('--diagnostics',$GameDir))
Check ($missingRom['roms.control'] -eq 'missing') 'Empty ROM folder'
[IO.File]::WriteAllText((Join-Path $env:MMODERN_MT32_ROM_DIR 'wrong.rom'),'wrong')
$wrong=ConvertFrom-MMReport (Invoke-MMCommand $Exe @('--diagnostics',$GameDir))
Check ($wrong['roms.control'] -like 'wrong*') 'Wrong ROM'

# M115: the controller checkbox changes only the controller line of window.ini.
$windowIni=Join-Path $TestRoot 'window settings\window.ini'
Check (-not (Get-MMController $windowIni)) 'A missing window.ini has the controller off'
Set-MMController $windowIni $true
Check ([IO.File]::ReadAllText($windowIni) -eq "controller=on`n") 'A missing window.ini gets only the controller line'
$gameText="# MMModern window settings. Alt+Enter toggles fullscreen.`n# Picture shape: aspect=4:3 (default) or aspect=square.`naspect=square`n# Game controller: controller=off (default) or controller=on.`ncontroller=off`nfullscreen=1`nwidth=800`nheight=600`n"
[IO.File]::WriteAllText($windowIni,$gameText)
Check (-not (Get-MMController $windowIni)) 'The game file has the controller off'
Set-MMController $windowIni $true
Check ((Get-MMController $windowIni) -and [IO.File]::ReadAllText($windowIni) -eq $gameText.Replace("controller=off`nfullscreen","controller=on`nfullscreen")) 'Only the controller line changes'
Set-MMController $windowIni $false
Check ([IO.File]::ReadAllText($windowIni) -eq $gameText) 'Turning it off restores the file'
[IO.File]::WriteAllText($windowIni,"fullscreen=1`r`nwidth=960`r`nheight=600`r`ncontroller = on `r`ncontroller=off`r`n")
Check (-not (Get-MMController $windowIni)) 'The last controller line wins, as in the game'
Set-MMController $windowIni $true
Check ([IO.File]::ReadAllText($windowIni) -eq "fullscreen=1`r`nwidth=960`r`nheight=600`r`ncontroller=on`n") 'Other lines keep their bytes; one controller line remains'
[IO.File]::WriteAllText($windowIni,"Controller=on`ncontroller=ON`n")
Check (-not (Get-MMController $windowIni)) 'Keys and values are case-sensitive, as in the game'
Set-MMController $windowIni $true
Check ([IO.File]::ReadAllText($windowIni) -eq "Controller=on`ncontroller=on`n") 'Another key spelled Controller is kept'
Check ((Get-MMWindowSettingsPath) -eq (Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'MMModern\window.ini')) 'The game reads window.ini from Local AppData'
Add-Type -AssemblyName PresentationFramework,PresentationCore,WindowsBase
Check ($null -ne (New-MMWindow $script:MMMainXaml).FindName('Controller')) 'The launcher shows the controller checkbox'

# M116: the picture filter list changes only the filter line of window.ini.
$filterIni=Join-Path $TestRoot 'filter settings\window.ini'
Check ((Get-MMFilter $filterIni) -eq 'off') 'A missing window.ini has the filter off'
Set-MMFilter $filterIni 'crt-phosphor'
Check ([IO.File]::ReadAllText($filterIni) -eq "filter=crt-phosphor`n") 'A missing window.ini gets only the filter line'
$filterText="# MMModern window settings.`naspect=square`ncontroller=on`n# Picture filter, F11 switches it: filter=off (default).`nfilter=off`nfullscreen=1`nwidth=800`nheight=600`n"
[IO.File]::WriteAllText($filterIni,$filterText)
Check ((Get-MMFilter $filterIni) -eq 'off') 'The game file has the filter off'
Set-MMFilter $filterIni 'crt-vga'
Check ((Get-MMFilter $filterIni) -eq 'crt-vga' -and [IO.File]::ReadAllText($filterIni) -eq $filterText.Replace("filter=off`nfullscreen","filter=crt-vga`nfullscreen")) 'Only the filter line changes'
Set-MMFilter $filterIni 'off'
Check ([IO.File]::ReadAllText($filterIni) -eq $filterText) 'Choosing off restores the file'
[IO.File]::WriteAllText($filterIni,"fullscreen=1`r`ncontroller=on`r`nfilter = edge3x `r`nfilter=crt-phosphor`r`n")
Check ((Get-MMFilter $filterIni) -eq 'crt-phosphor') 'The last filter line wins, as in the game'
Set-MMFilter $filterIni 'crt-vga'
Check ([IO.File]::ReadAllText($filterIni) -eq "fullscreen=1`r`ncontroller=on`r`nfilter=crt-vga`n") 'Other lines keep their bytes; one filter line remains'
[IO.File]::WriteAllText($filterIni,"filter=hq2x`nFilter=crt-vga`n")
Check ((Get-MMFilter $filterIni) -eq 'off') 'An unknown or differently cased filter reads as off'
Set-MMFilter $filterIni 'crt-vga'
Check ([IO.File]::ReadAllText($filterIni) -eq "filter=crt-vga`nFilter=crt-vga`n") 'Another key spelled Filter is kept'
$threw=$false; try { Set-MMFilter $filterIni 'bilinear' } catch { $threw=$true }
Check ($threw -and (Get-MMFilter $filterIni) -eq 'crt-vga') 'An unknown filter name is refused and writes nothing'
Check ($script:MMPictureFilters.Count -eq 3 -and $script:MMPictureFilters[0][0] -eq 'off') 'The list has off and two CRT profiles'
$filterWindow=New-MMWindow $script:MMMainXaml
Check ($null -ne $filterWindow.FindName('PictureFilter')) 'The launcher shows the picture filter list'

# M124: the interface card changes only its own lines of window.ini.
$interfaceIni=Join-Path $TestRoot 'interface settings\window.ini'
Check ((Get-MMInterfaceSetting $interfaceIni 'interface') -eq 'original' -and (Get-MMInterfaceSetting $interfaceIni 'damage_numbers') -eq 'on' -and (Get-MMInterfaceSetting $interfaceIni 'mouse_hints') -eq 'on') 'A missing window.ini has the Original interface'
$interfaceText="filter=off`ninterface=original`ndamage_numbers=on`nmouse_hints=on`nsmooth_turning=off`nfullscreen=1`n"
foreach ($change in @(@('interface','enhanced','original'),@('damage_numbers','off','on'),@('mouse_hints','off','on'),@('smooth_turning','on','off'))) {
    Remove-Item -LiteralPath $interfaceIni -ErrorAction SilentlyContinue
    Set-MMInterfaceSetting $interfaceIni $change[0] $change[1]
    Check ([IO.File]::ReadAllText($interfaceIni) -eq "$($change[0])=$($change[1])`n") "A missing window.ini gets only the $($change[0]) line"
    [IO.File]::WriteAllText($interfaceIni,$interfaceText)
    Set-MMInterfaceSetting $interfaceIni $change[0] $change[1]
    Check ((Get-MMInterfaceSetting $interfaceIni $change[0]) -eq $change[1] -and [IO.File]::ReadAllText($interfaceIni) -eq $interfaceText.Replace("$($change[0])=$($change[2])","$($change[0])=$($change[1])")) "Only the $($change[0]) line changes"
    [IO.File]::WriteAllText($interfaceIni,"$($change[0])=$($change[1])`r`n $($change[0]) = sideways `r`nfullscreen=1`r`n")
    Check ((Get-MMInterfaceSetting $interfaceIni $change[0]) -eq $change[2]) "An unknown $($change[0]) reads as the default"
    $threw=$false; try { Set-MMInterfaceSetting $interfaceIni $change[0] 'sideways' } catch { $threw=$true }
    Check $threw "An unknown $($change[0]) value is refused"
}
# No window is taller than its screen: what does not fit scrolls.
Check ((Get-MMHeightLimit 728 1) -eq 728 -and (Get-MMHeightLimit 1032 1.5) -eq 688) 'The height limit follows the monitor and its scale'
foreach ($xaml in $script:MMMainXaml,$script:MMSoundXaml,$script:MMLanguageXaml) {
    $tall=New-MMWindow $xaml
    $view=$tall.Content
    Check ($view -is [Windows.Controls.ScrollViewer] -and $tall.MaxHeight -eq [Windows.SystemParameters]::WorkArea.Height) "$($tall.Title) stays inside the screen"
    $view.Measure((New-Object Windows.Size 560,200))
    $view.Arrange((New-Object Windows.Rect 0,0,560,200))
    $view.UpdateLayout()
    Check ($view.ViewportHeight -le 200 -and $view.ScrollableHeight -ge $view.Content.ActualHeight-200 -and $view.ScrollableHeight -gt 0) "$($tall.Title) scrolls to its last line"
}
# The card shows what the game left in window.ini when it ends.
$interfaceWindow=New-MMWindow $script:MMMainXaml
foreach ($choice in $script:MMInterfaces) { [void]$interfaceWindow.FindName('Interface').Items.Add($choice[1]) }
$script:MMState=@{Window=$interfaceWindow;WindowSettings=$interfaceIni}
[IO.File]::WriteAllText($interfaceIni,"interface=original`n")
Set-MMRunning $true
Check (-not $interfaceWindow.FindName('Interface').IsEnabled -and -not $interfaceWindow.FindName('SmoothTurning').IsEnabled) 'The interface and smooth turning cannot change while the game runs'
[IO.File]::WriteAllText($interfaceIni,"interface=enhanced`nmouse_hints=off`nsmooth_turning=on`n")
Set-MMRunning $false
Check ($interfaceWindow.FindName('SmoothTurning').IsChecked) 'The launcher rereads smooth turning after the game'
Check ($interfaceWindow.FindName('Interface').SelectedIndex -eq 1 -and $interfaceWindow.FindName('InterfaceOptions').IsEnabled -and $interfaceWindow.FindName('DamageNumbers').IsChecked -and -not $interfaceWindow.FindName('MouseHints').IsChecked) 'The launcher rereads the interface after the game'
[IO.File]::WriteAllText($interfaceIni,"interface=original`n")
Set-MMRunning $false
Check ($interfaceWindow.FindName('Interface').SelectedIndex -eq 0 -and -not $interfaceWindow.FindName('InterfaceOptions').IsEnabled) 'The options belong to Enhanced'
Check (-not $interfaceWindow.FindName('SmoothTurning').IsChecked) 'A missing smooth turning line is off'
$script:MMState=@{Exe=$Exe}
Check (Test-GameFolder $GameDir) 'Launcher validation delegates to diagnostics'
Check (-not (Test-GameFolder (Join-Path $TestRoot 'missing'))) 'Launcher rejects unusable folder'
Check ((Get-MMHash (Join-Path $GameDir 'WORLD\XEEN.CFG')) -eq $installedHash) 'Installed CFG byte identity'
Write-Output 'Launcher helpers, diagnostics, player CFG selection and logs passed'

$resolved=[IO.Path]::GetFullPath($TestRoot)
if (-not $resolved.StartsWith($testBase+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)) { throw 'Unsafe test cleanup path' }
Remove-Item -LiteralPath $resolved -Recurse -Force
