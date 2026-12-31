param([Parameter(Mandatory)][string]$Build,[int]$Runs=8)
$ErrorActionPreference='Stop'
$Build=(Resolve-Path $Build).Path
for($i=0;$i -lt $Runs;$i++) {
    $out=Join-Path $Build "cold-$([guid]::NewGuid()).json"
    $p=Start-Process -WindowStyle Hidden "$Build/TimeLensM0.exe" -ArgumentList '--probe' -PassThru -RedirectStandardOutput $out
    if(!$p.WaitForExit(45000)){ $p.Kill();throw 'probe timeout' }
    $p.WaitForExit()
    $row=Get-Content -Raw $out | ConvertFrom-Json
    if($p.ExitCode -or !$row.pass){throw "invalid probe $out"}
    $row | ConvertTo-Json -Compress
}
