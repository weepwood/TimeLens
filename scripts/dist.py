"""Package the already-built Windows M2 preview. Run at the project root."""
from pathlib import Path
import subprocess,zipfile,sys
dest=Path(sys.argv[1]) if len(sys.argv)>1 else Path("build")
dest.mkdir(exist_ok=True)
def archive(suffix):
    return zipfile.ZipFile(dest/("TimeLens-M2-"+suffix+".zip"),"w",zipfile.ZIP_DEFLATED)
def output(*args):
    return subprocess.check_output(args).decode().strip()
if Path(".git").is_dir():
    files=output("git","ls-files","--cached","-z").strip(chr(0)).split(chr(0))
else:
    files=[p.as_posix() for p in Path(".").rglob("*") if p.is_file() and not set(p.parts).intersection({"bin","obj","build",".git","node_modules"}) and p.suffix not in (".db",".zip")]
with archive("source") as f:
    for p in files:
        if p in ("README.md","README.en.md","CONTRIBUTING.md","SECURITY.md","CHANGELOG.md","go.mod","go.sum",".gitignore",".gitattributes") or p.startswith(("cmd/","internal/","extensions/","scripts/","native/","docs/",".github/")):
            f.write(p,"TimeLens/"+p)
with archive("Windows-x64") as f:
    for name in ("TimeLensDesktop.exe","TimeLensProbe.exe","TimeLensProbe.dll","TimeLensProbe.deps.json","TimeLensProbe.runtimeconfig.json","Microsoft.Windows.SDK.NET.dll","WinRT.Runtime.dll"):
        f.write(Path("build")/name,name)
    f.write("docs/M2-Windows.md","使用说明.md")
    f.write("docs/M2-results.md","验收报告.md")
    f.write("go.mod")
    f.write(Path(output("go","env","GOROOT"))/"LICENSE","licenses/Go.txt")
    modules=output("go","list","-tags","desktop,production,sqlite_fts5","-deps","-f","{{if .Module}}{{.Module.Path}} {{.Module.Version}} {{.Module.Dir}}{{end}}","./cmd/desktop")
    for line in sorted(set(modules.splitlines())):
        if not line or line.startswith("timelens "): continue
        name,ver,p=line.split(" ",2)
        for x in Path(p).iterdir():
            if x.is_file() and x.name.lower().startswith(("license","notice","copying")):
                f.write(x,"licenses/"+name+"@"+ver+"/"+x.name)
    f.writestr("licenses/Windows-SDK.txt","Microsoft.Windows.SDK.NET.Ref 10.0.26100.57: https://aka.ms/WinSDKLicenseURL")
for file in dest.glob("TimeLens-M2-*.zip"):
    with zipfile.ZipFile(file) as f:
        assert f.testzip() is None
        print(file,len(f.namelist()),file.stat().st_size)
