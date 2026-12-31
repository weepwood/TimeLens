param([Parameter(Mandatory)][string]$Build)
$ErrorActionPreference='Stop'
$Build=(Resolve-Path $Build).Path
$tmp=New-Item -ItemType Directory -Path "$Build/baseline-$([guid]::NewGuid())"
$root=(Resolve-Path "$PSScriptRoot/../..").Path
foreach($file in 'go.mod','go.sum','internal','cmd','native'){ Copy-Item "$root/$file" $tmp.FullName -Recurse }
Copy-Item "$PSScriptRoot/go_test.go.in" "$tmp/cmd/desktop/qt_windows_test.go"
Push-Location $tmp.FullName
try {
 dotnet build native/windows/Probe.csproj -c Release -o "$tmp/helper"
 if($LASTEXITCODE){throw 'helper build'}
 Copy-Item "$tmp/helper/*" $Build -Recurse -Force
 go test -c -tags 'desktop,production,sqlite_fts5' -o "$Build/GoProbe.exe" ./cmd/desktop
 if($LASTEXITCODE){throw 'Go build'}
} finally {Pop-Location}
