# PowerShell 7, existing developer mode only. Never install a certificate.
param([Parameter(Mandatory)][string]$Build)
$ErrorActionPreference='Stop'
$Build=(Resolve-Path -LiteralPath $Build).Path
$name='TimeLens.QtProbe'
if(Get-AppxPackage -Name $name){ throw 'Existing registration. Refusing to replace.' }
$stage=(New-Item -ItemType Directory -Path (Join-Path $Build ("stage-"+[guid]::NewGuid()))).FullName
Copy-Item "$Build/TimeLensM0.exe","$Build/TimeLens.SqlCipher.dll","$Build/libcrypto-3*.dll","$Build/*-LICENSE.*","$PSScriptRoot/AppxManifest.xml" $stage
& windeployqt --release --no-compiler-runtime --no-translations --qmldir $PSScriptRoot "$stage/TimeLensM0.exe"
if($LASTEXITCODE){throw 'Qt deployment failed'}
Add-Type -AssemblyName System.Drawing
foreach($size in 44,150){
    $file=if($size -eq 44){'small.png'}else{'logo.png'}
    $bmp=[System.Drawing.Bitmap]::new($size,$size)
    $g=[System.Drawing.Graphics]::FromImage($bmp)
    $g.Clear([System.Drawing.Color]::MidnightBlue)
    $bmp.Save("$stage/$file",[System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose()
    $bmp.Dispose()
}
$sdk=(Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\10.*\x64\makeappx.exe" | Sort-Object FullName -Descending | Select-Object -First 1)
& $sdk.FullName pack /d $stage /p "$stage.msix" | Out-Null
if($LASTEXITCODE){throw 'MSIX validation failed'}
try {
    Add-AppxPackage -Register "$stage/AppxManifest.xml"
    $pkg=Get-AppxPackage -Name $name
    if(!$pkg -or $pkg.InstallLocation -ne $stage){throw 'Unexpected registration'}
    $report="$env:LOCALAPPDATA\Packages\$($pkg.PackageFamilyName)\LocalState\TimeLensQtProbe.json"
    if(Test-Path $report){throw 'Stale report'}
    Start-Process -WindowStyle Hidden explorer.exe -ArgumentList "shell:AppsFolder\$($pkg.PackageFamilyName)!Probe"
    for($i=0;$i -lt 100 -and !(Test-Path $report);$i++){Start-Sleep -Milliseconds 300}
    if(!(Test-Path $report)){throw 'Packaged run timed out'}
    Start-Sleep -Milliseconds 700
    $json=Get-Content -LiteralPath $report -Raw
    $json
    $result=$json | ConvertFrom-Json
    if(!$result.packaged -or !$result.pass){throw 'Packaged probe failed'}
} finally {
    $own=Get-AppxPackage -Name $name
    if($own -and $own.InstallLocation -eq $stage){Remove-AppxPackage -Package $own.PackageFullName}
}
