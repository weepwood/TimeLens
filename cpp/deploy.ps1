# Create a new, self-contained application folder. Run from a Qt/MSVC environment.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Build,[Parameter(Mandatory)][string]$Destination)
$ErrorActionPreference='Stop'
$buildRoot=(Resolve-Path -LiteralPath $Build).Path
if(Test-Path -LiteralPath $Destination){throw 'Use a new, empty destination path.'}
$stage=(New-Item -ItemType Directory -Path $Destination).FullName
$files=@('TimeLens.exe','TimeLens.Recorder.exe','TimeLensSample.exe')
$files+=@('TimeLens.SqlCipher.dll','SQLCipher-LICENSE.md','SQLite-LICENSE.md','OpenSSL-LICENSE.txt')
$crypto=@(Get-ChildItem -LiteralPath $buildRoot -File -Filter 'libcrypto-3*.dll')
if($crypto.Count -ne 1){throw 'Expected exactly one OpenSSL 3 crypto DLL.'}
$files+=$crypto[0].Name
foreach($file in $files){Copy-Item -LiteralPath (Join-Path $buildRoot $file) -Destination $stage}
& windeployqt --release --no-compiler-runtime --no-translations --no-system-d3d-compiler --skip-plugin-types qmltooling --qmldir "$PSScriptRoot/desktop" "$stage/TimeLens.exe"
if($LASTEXITCODE){throw 'Cannot deploy Qt.'}
# Windows 11 supplies the ICU forwarder. Do not redistribute a host system DLL.
if(Test-Path -LiteralPath "$stage/icuuc.dll"){Remove-Item -LiteralPath "$stage/icuuc.dll"}
foreach($file in 'platforms/qwindows.dll','imageformats/qsvg.dll','Qt6Quick.dll','Qt6Widgets.dll'){
    if(!(Test-Path -LiteralPath (Join-Path $stage $file))){throw "Missing the runtime file $file"}
}
if($env:VCToolsRedistDir){
    $runtime=Get-ChildItem "$env:VCToolsRedistDir/x64/Microsoft.VC*.CRT" -Directory | Sort-Object Name -Descending | Select-Object -First 1
    if($runtime){Copy-Item -Path "$($runtime.FullName)/*.dll" -Destination $stage}
}
if(Test-Path -LiteralPath "$PSScriptRoot/M2.md"){Copy-Item -LiteralPath "$PSScriptRoot/M2.md" -Destination "$stage/使用说明.md"}
Copy-Item -LiteralPath "$PSScriptRoot/licenses" -Recurse -Destination $stage
Copy-Item -LiteralPath "$PSScriptRoot/THIRD_PARTY.md" -Destination $stage
Write-Output "Built $stage"
