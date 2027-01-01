# Temporary, separate test identity. No certificate installation or setting changes.
param([Parameter(Mandatory)][string]$Build)
$ErrorActionPreference='Stop'
$Build=(Resolve-Path -LiteralPath $Build).Path
$name='TimeLens.RecorderCheck'
if(Get-AppxPackage -Name $name){throw 'An earlier test package is registered. Refusing to replace it.'}
$stage=Join-Path $Build ("fixture-"+[guid]::NewGuid())
& "$PSScriptRoot/deploy.ps1" -Build $Build -Destination $stage
[xml]$manifest=Get-Content -LiteralPath "$PSScriptRoot/AppxManifest.xml" -Raw
$manifest.Package.Identity.Name=$name
$manifest.Package.Properties.DisplayName='TimeLens Recorder Check'
$entry=$manifest.Package.Applications.Application
$entry.Id='Verify'
$entry.Executable='TimeLensSample.exe'
$entry.VisualElements.DisplayName='TimeLens Recorder Check'
$entry.VisualElements.Description='Isolated synthetic capture test'
$manifest.Save("$stage/AppxManifest.xml")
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
$sdk=Get-ChildItem "C:/Program Files (x86)/Windows Kits/10/bin/10.*/x64/makeappx.exe" |
    Sort-Object FullName -Descending | Select-Object -First 1
if(!$sdk){throw 'Windows SDK not found'}
& $sdk.FullName pack /d $stage /p "$stage.msix" | Out-Null
if($LASTEXITCODE){throw 'Package validation failed.'}
try {
    Add-AppxPackage -Register "$stage/AppxManifest.xml"
    $pkg=Get-AppxPackage -Name $name
    if(!$pkg -or $pkg.InstallLocation -ne $stage){throw 'Unexpected registration.'}
    $report="$env:LOCALAPPDATA/Packages/$($pkg.PackageFamilyName)/LocalState/TimeLensRecorderCheck.json"
    if(Test-Path -LiteralPath $report){throw 'Stale test report.'}
    Start-Process -WindowStyle Hidden -FilePath explorer.exe -ArgumentList "shell:AppsFolder\$($pkg.PackageFamilyName)!Verify"
    for($i=0;$i -lt 250 -and !(Test-Path -LiteralPath $report);$i++){Start-Sleep -Milliseconds 400}
    if(!(Test-Path -LiteralPath $report)){throw 'Timed out waiting for the packaged test.'}
    Start-Sleep -Milliseconds 850
    $json=Get-Content -LiteralPath $report -Raw
    $json
    $result=$json|ConvertFrom-Json
    if(!$result.packaged -or !$result.passed){throw 'Packaged recorder verification failed.'}
} finally {
    $own=Get-AppxPackage -Name $name
    if($own -and $own.InstallLocation -eq $stage){Remove-AppxPackage -Package $own.PackageFullName}
}
