param([string]$Version='dev')
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$true
if($Version -notmatch '^(dev|cpp-m\d+\.\d+-preview\.\d+)$'){throw 'Invalid version'}
Set-Location $PSScriptRoot
$root=Join-Path $env:RUNNER_TEMP 'tl'
$qt="$root/Qt"
$b="$root/build"
$stage="$root/portable"
$out="$root/out"
New-Item -ItemType Directory -Path $qt,$out | Out-Null
$base='https://download.qt.io/online/qtsdkrepository/windows_x86/desktop/qt6_6103/qt6_6103'
foreach($pkg in (Get-Content qt-windows.json -Raw|ConvertFrom-Json)){
    Write-Output $pkg.path
    curl.exe --retry 3 --max-time 240 -fLsS "$base/$($pkg.path)" -o "$root/package.7z"
    if((Get-FileHash "$root/package.7z").Hash -ne $pkg.sha256){throw 'Qt checksum mismatch'}
    7z x -y "-o$qt" "$root/package.7z" | Out-Null
}
$env:Path="$qt/bin;$env:Path"
$vs=& "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
Import-Module "$vs/Common7/Tools/Microsoft.VisualStudio.DevShell.dll"
Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64'
$tool="$env:VCPKG_INSTALLATION_ROOT/scripts/buildsystems/vcpkg.cmake"
if(!(Test-Path $tool)){throw 'Missing vcpkg toolchain'}
$baseline=(Get-Content vcpkg.json -Raw|ConvertFrom-Json).'builtin-baseline'
git -C $env:VCPKG_INSTALLATION_ROOT fetch --depth=1 https://github.com/microsoft/vcpkg.git $baseline
git -C $env:VCPKG_INSTALLATION_ROOT checkout --detach $baseline
ninja --version
cmake -S . -B $b -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$qt" "-DCMAKE_TOOLCHAIN_FILE=$tool" -DVCPKG_TARGET_TRIPLET=x64-windows
cmake --build $b --parallel 3
ctest --test-dir $b -LE interactive --output-on-failure --timeout 120
./deploy.ps1 -Build $b -Destination $stage
foreach($file in 'msvcp140.dll','vcruntime140.dll','vcruntime140_1.dll','TimeLens.Recorder.exe','TimeLens.SqlCipher.dll','Qt6QuickControls2.dll'){
    if(!(Test-Path "$stage/$file")){throw "Missing $file"}
}
$compiler="${env:ProgramFiles(x86)}/Inno Setup 6/ISCC.exe"
if(!(Test-Path $compiler)){choco install innosetup --version=6.4.3 --yes --no-progress}
& $compiler /Qp "/O$out" "/DStage=$stage" "/DVersion=$Version" windows.iss
[IO.Compression.ZipFile]::CreateFromDirectory($stage,"$out/TimeLens-Windows-x64-Portable.zip")
function Invoke-CheckedProcess([string]$Program,[string[]]$Options){
    $p=Start-Process -FilePath $Program -ArgumentList $Options -PassThru -WindowStyle Hidden
    if(!$p.WaitForExit(90000)){throw "Timeout $Program"}
    if($p.ExitCode -ne 0){throw "$Program failed with code $($p.ExitCode)"}
}
$install="$root/installed"
Invoke-CheckedProcess "$out/TimeLens-Windows-x64-Setup.exe" @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART',"/DIR=$install")
$env:Path="$env:SystemRoot/System32;$env:SystemRoot"
$env:QT_QUICK_BACKEND='software'
Invoke-CheckedProcess "$install/TimeLens.exe" @('--self-test','--pages')
Invoke-CheckedProcess "$install/unins000.exe" @('/VERYSILENT','/NORESTART')
if(Test-Path "$install/TimeLens.exe"){throw 'Uninstall failed'}
Set-Location $out
$assets=Get-ChildItem -File | Sort-Object Name
$assets | ForEach-Object {
    (Get-FileHash $_.FullName).Hash.ToLowerInvariant()+'  '+$_.Name
} | Set-Content -Encoding ascii SHA256SUMS.txt
