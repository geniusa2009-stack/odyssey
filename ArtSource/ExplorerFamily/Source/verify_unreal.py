"""Import, exercise or Android-cook one generation in the actual ODYSSEY project."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("generation",type=int,choices=range(1,5))
parser.add_argument("stage",choices=("import","game","android"))
parser.add_argument("--engine",type=Path,required=True,help="Engine directory of the Mac Unreal checkout")
parser.add_argument("--reports",type=Path,help="Write a fresh game or cook audit to this directory")
args=parser.parse_args()
g=args.generation
family=Path(__file__).resolve().parents[1]
project=family.parents[1]
engine=args.engine.resolve()
art=family/f"G{g}"
if args.reports and args.stage=="import":parser.error("Import records are stored beside their source art.")
audit=args.reports.resolve() if args.reports else art/"Checks"
audit.mkdir(exist_ok=True,parents=True)
saved=project/"Saved"/"ExplorerFamily"/f"G{g}"
saved.mkdir(exist_ok=True,parents=True)
rootpath="/Game/Vehicles/Explorer" if g==1 else f"/Game/Vehicles/ExplorerFamily/G{g}"
report=saved/"Automation"
native=project/"Content"/rootpath.removeprefix("/Game/")
def package_names():
    return sorted(rootpath+"/"+p.relative_to(native).with_suffix("").as_posix() for p in native.rglob("*.uasset"))
def save(name,data):
    (audit/name).write_text(json.dumps(data,indent=2,ensure_ascii=False)+"\n")
with tempfile.TemporaryDirectory(prefix="odyssey-ue-") as tmpdir:
    q=Path(tmpdir)
    (q/"game").symlink_to(project,target_is_directory=True)
    (q/"out").symlink_to(saved,target_is_directory=True)
    env={**os.environ,"ODYSSEY_EXPLORER_GENERATION":str(g)}
    env.pop("ODYSSEY_EXPLORER_FBX",None)
    cmd=[str(engine/"Binaries/Mac/UnrealEditor-Cmd"),str(q/"game/Odyssey.uproject")]
    if args.stage=="import":
        if g==1:raise SystemExit("G1 is locked. Inspect its committed native import audit.")
        (q/"import_explorer.py").symlink_to(project/"Tools/Editor/import_explorer.py")
        cmd+=["/Engine/Maps/Entry","-ExecutePythonScript="+str(q/"import_explorer.py"),
              "-EnablePlugins=PythonScriptPlugin","-NoRestoreOpenAssetTabs","-RenderOffscreen"]
    elif args.stage=="game":
        cmd+=[f"/Game/Earth/EarthCommand/Maps/L_EarthCommand_Slice?ExplorerGeneration={g}","-game",
              f"-ExplorerGeneration={g}","-benchmark","-fps=60","-noxr",
              "-ini:Game:[/Script/OdysseyBackend.OdysseyBackendSettings]:bOfflineDemo=True",
              "-ExecCmds=Automation RunTests Odyssey.Gameplay.ExplorerTraversal+Odyssey.Gameplay.LanderLanding",
              "-TestExit=Automation Test Queue Empty",
              "-ReportExportPath="+str(q/"out"/report.name)]
    else:
        env.setdefault("ANDROID_HOME",str(Path.home()/"Library/Android/sdk"))
        env.setdefault("NDKROOT",str(Path(env["ANDROID_HOME"])/"ndk/27.2.12479018"))
        env.setdefault("JAVA_HOME","/Library/Java/JavaVirtualMachines/temurin-17.jdk/Contents/Home")
        requested=package_names()
        assert len(requested)==65,requested
        cmd+=["-run=cook","-targetplatform=Android_ASTC","-PACKAGE="+"+".join(requested),
              "-OutputDir="+str(q/"out/Cook/[Platform]"),"-CookSinglePackage","-CookProcessCount=1",
              "-NoDefaultMaps","-NoGameAlwaysCook","-NoShaderWorker","-SkipZenStore"]
    cmd+=["-nullrhi","-unattended","-nosound","-nop4","-NoSplash","-abslog="+str(q/"out"/(args.stage+".log"))]
    with (saved/(args.stage+".stdout")).open("w") as log:
        status=subprocess.run(cmd,env=env,stdout=log,stderr=subprocess.STDOUT).returncode
    logfile=saved/(args.stage+".log")
    message=logfile.read_text(errors="replace") if logfile.is_file() else (saved/(args.stage+".stdout")).read_text(errors="replace")
    if status:
        lines=[s for s in message.splitlines() if any(x in s for x in ("Error:","Fatal error","AssertionError","Traceback","Exception"))]
        raise SystemExit(f"Unreal exited {status}. {logfile}\n"+"\n".join(lines[-12:]))
    if args.stage=="import":
        assert "EXPLORER_IMPORT_COMPLETE 47" in message,logfile
        items=json.loads((audit/"Unreal_Import.json").read_text())
        assert len(items)==47 and all(v["android_min_lod"]==2 and v["sections"][2:]==[1,1] for v in items.values())
        print("Imported 47 native meshes, each with four LODs; checked bounds, sockets and collision.",flush=True)
    elif args.stage=="game":
        data=json.loads((report/"index.json").read_bytes())
        assert len(data["tests"])==2
        for test in data["tests"]:
            save(test["testDisplayName"]+".json",{"map":"/Game/Earth/EarthCommand/Maps/L_EarthCommand_Slice",
                 "generation":g,"renderer":"NullRHI",
                 "run":data.get("reportCreatedOn"),"test":test})
            if test["state"]!="Success" or test["errors"]:
                raise SystemExit(str([v["event"]["message"] for v in test["entries"] if v["event"]["type"]=="Error"]))
        assert f"Explorer G{g} loaded 47 modules" in message and f"Explorer G{g} traversal tick intervals" in message,logfile
        print("Traversal, physical controls, flight, landing and egress passed for G"+str(g),flush=True)
    else:
        artifact=saved/"Cook/Android_ASTC/Odyssey"
        registry=(artifact/"AssetRegistry.bin").read_bytes()
        ref=set((artifact/"Metadata/ReferencedSet.txt").read_text().casefold().splitlines())
        packages=package_names()
        for package in packages:
            assert package.casefold() in ref and package.casefold().encode() in registry.lower(),package
        totals=re.findall(r"Success - (\d+) error\(s\), (\d+) warning\(s\)",message)
        assert totals and int(totals[-1][0])==0 and len(packages)==65,(len(packages),totals)
        loose=artifact/"Content"/rootpath.removeprefix("/Game/")
        cooked_assets=list(loose.rglob("*.uasset"))
        assert len(cooked_assets)==len(packages),(loose,len(cooked_assets))
        cooked_bytes=sum(f.stat().st_size for f in loose.rglob("*") if f.is_file())
        save("Android_Cook.json",dict(target="Android_ASTC",generation=g,packages=packages,
             cooked_asset_files=len(cooked_assets),cooked_payload_bytes=cooked_bytes,
             errors=int(totals[-1][0]),warnings=int(totals[-1][1]),registry_sha256=hashlib.sha256(registry).hexdigest(),
             physical_device_measured=False))
        print(f"G{g}: all {len(packages)} packages verified in Android ASTC registry and referenced set.",flush=True)
