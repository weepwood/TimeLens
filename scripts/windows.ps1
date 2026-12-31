param([switch]$Live,[switch]$Pack)
$ErrorActionPreference = 'Stop'
Set-Location "$PSScriptRoot/.."
$env:CGO_ENABLED = '1'
function Assert-BuildSuccess {
    if ($LASTEXITCODE -ne 0) { throw "Command failed ($LASTEXITCODE)" }
}
go test -tags sqlite_fts5 ./...
Assert-BuildSuccess
go build -trimpath -tags sqlite_fts5 -o build/timelens.exe ./cmd/timelens
Assert-BuildSuccess
go build -trimpath -o build/browserhost.exe ./cmd/browserhost
Assert-BuildSuccess
go build -trimpath -tags 'desktop,production,sqlite_fts5' -ldflags '-s -w -H windowsgui' -o build/TimeLensDesktop.exe ./cmd/desktop
Assert-BuildSuccess
dotnet publish native/windows -c Release -o build -p:DebugType=None -p:DebugSymbols=false
Assert-BuildSuccess
if ($Live) { & ./build/timelens.exe -native -keyring } else { & ./build/timelens.exe }
Assert-BuildSuccess
if ($Pack) {
    $sdk = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\10.*\x64\makeappx.exe" | Sort-Object FullName -Descending | Select-Object -First 1
    if (!$sdk) { throw 'Missing Windows SDK' }
    $stage = New-Item -ItemType Directory -Force ./build/stage
    Copy-Item ./build/TimeLensProbe.*,./build/*.dll -Destination $stage -Exclude *.pdb
    Copy-Item native/windows/AppxManifest.xml $stage
    Add-Type -AssemblyName System.Drawing
    foreach ($size in 44,150) {
        $file = if ($size -eq 44) { 'small.png' } else { 'logo.png' }
        $bitmap = [System.Drawing.Bitmap]::new($size,$size)
        $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
        $graphics.Clear([System.Drawing.Color]::MidnightBlue)
        $graphics.FillEllipse([System.Drawing.Brushes]::Turquoise, $size*0.25, $size*0.25, $size*0.5, $size*0.5)
        $bitmap.Save((Join-Path $stage.FullName $file),[System.Drawing.Imaging.ImageFormat]::Png)
        $graphics.Dispose()
        $bitmap.Dispose()
    }
    & $sdk.FullName pack /o /d $stage.FullName /p build/TimeLensProbe.msix
    Assert-BuildSuccess
}
