# Run with PowerShell 7 on a Windows developer workstation after windows.ps1 -Pack.
$ErrorActionPreference='Stop'
Set-Location "$PSScriptRoot/.."
if (Get-AppxPackage -Name TimeLens.M0) {throw 'Existing registration found; refusing to replace it'}
$sdk=(Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\10.*\x64\signtool.exe" | Sort-Object FullName -Descending | Select-Object -First 1).DirectoryName
$dir=New-Item -ItemType Directory -Path ("build/test-"+[guid]::NewGuid())
$keyfile=Join-Path $dir.FullName 'local.pfx'
$package=Join-Path $dir.FullName 'test.msix'
Copy-Item build/TimeLensProbe.msix $package
$rsa=[Security.Cryptography.RSA]::Create(2048)
try {
 $req=[Security.Cryptography.X509Certificates.CertificateRequest]::new('CN=TimeLens M0',$rsa,'SHA256',[Security.Cryptography.RSASignaturePadding]::Pkcs1)
 $oids=[Security.Cryptography.OidCollection]::new()
 $null=$oids.Add([Security.Cryptography.Oid]::new('1.3.6.1.5.5.7.3.3'))
 $req.CertificateExtensions.Add([Security.Cryptography.X509Certificates.X509EnhancedKeyUsageExtension]::new($oids,$true))
 $cert=$req.CreateSelfSigned([DateTimeOffset]::Now.AddMinutes(-1),[DateTimeOffset]::Now.AddHours(1))
 $password=[guid]::NewGuid().ToString('N')
 [IO.File]::WriteAllBytes($keyfile,$cert.Export('Pfx',$password))
 & "$sdk/signtool.exe" sign /fd SHA256 /f $keyfile /p $password $package
 if ($LASTEXITCODE) {throw 'Signing failed'}
} finally {
 $rsa.Dispose()
 if (Test-Path $keyfile) {Remove-Item -LiteralPath $keyfile}
}
# No certificate is installed. Register unpacked content using existing developer mode.
& "$sdk/makeappx.exe" unpack /p $package /d "$dir/unpacked" | Out-Null
if ($LASTEXITCODE) {throw 'Unpack failed'}
foreach($file in 'AppxSignature.p7x','AppxBlockMap.xml','[Content_Types].xml'){
 $p=Join-Path "$dir/unpacked" $file
 if(Test-Path -LiteralPath $p){Remove-Item -LiteralPath $p}
}
Add-AppxPackage -Register "$dir/unpacked/AppxManifest.xml"
$pkg=Get-AppxPackage -Name TimeLens.M0
if(!$pkg -or $pkg.InstallLocation -ne "$dir\unpacked"){throw 'Unexpected registration'}
try {
 $report="$env:LOCALAPPDATA\Packages\$($pkg.PackageFamilyName)\LocalState\probe.json"
 if(Test-Path $report){throw 'Unexpected previous report'}
 Start-Process -WindowStyle Hidden explorer.exe -ArgumentList "shell:AppsFolder\$($pkg.PackageFamilyName)!Probe"
 for($i=0;$i -lt 80 -and !(Test-Path $report);$i++){Start-Sleep -Milliseconds 250}
 if(!(Test-Path $report)){throw 'Packaged probe timed out'}
 Start-Sleep -Milliseconds 600
 & ./build/timelens.exe -package-report $report -keyring
 if ($LASTEXITCODE){throw 'Packaged pipeline failed'}
} finally {
 Remove-AppxPackage -Package $pkg.PackageFullName
}
if(Get-AppxPackage -Name TimeLens.M0){throw 'Cleanup failed'}
'Package deregistered'
