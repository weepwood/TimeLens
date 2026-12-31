# Run in an unlocked interactive session. Do not switch focus during a batch.
param([Parameter(Mandatory)][string]$Build,[int]$Batches=6)
$ErrorActionPreference='Stop'
$Build=(Resolve-Path $Build).Path
$dir=(New-Item -ItemType Directory "$Build/results-$([guid]::NewGuid())").FullName
$env:QT_FORCE_STDERR_LOGGING='1'
foreach($exe in 'TimeLensM0.exe','GoProbe.exe','TimeLensProbe.exe'){
    if(!(Test-Path "$Build/$exe")){throw "Missing $exe"}
}
$failed=0
for($i=1;$i -le $Batches;$i++){
    $proc=Start-Process -WindowStyle Hidden "$Build/TimeLensM0.exe" -ArgumentList '--compare' -PassThru -RedirectStandardOutput "$dir/$i.json" -RedirectStandardError "$dir/$i.log"
    Start-Sleep -Milliseconds 800
    if(!$proc.HasExited){$null=(New-Object -ComObject WScript.Shell).AppActivate($proc.Id)}
    if(!$proc.WaitForExit(90000)){ $proc.Kill(); throw 'fixture timeout' }
    $proc.WaitForExit()
    if($proc.ExitCode -ne 0){ $failed++ }
}
Write-Output $dir
if($failed){ throw "$failed invalid batches, inspect logs before comparing" }
