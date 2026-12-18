"""Launch Earth Command or Region 01 with Surface Operations on the local source build of UE 5.8.4.

Only use this fallback for a source tree with the same active engine version,
project build ID and precompiled plugin objects. Engine folders are read only.
"""
from pathlib import Path
import argparse
import json
import os
import shlex
import subprocess as sp
import tempfile

p=Path(__file__).resolve().parents[4]
default=Path.home()/'TitanEngine/UE-5.8.4/Engine'

def plugins(folder, engine):
    build=json.loads((engine/'Binaries/Mac/UnrealEditor.modules').read_text())['BuildId']
    assert json.loads((p/'Binaries/Mac/UnrealEditor.modules').read_text())['BuildId']==build
    cache=p/'Saved/SurfaceQA/LinkedPlugins'/build
    for plugin in ['WorldConditions','SmartObjects','GameplayStateTree','DataRegistry','GameplayTargetingSystem','GameplayAbilities']:
        root=engine/'Plugins'/('Experimental' if plugin=='GameplayTargetingSystem' else 'Runtime')/plugin
        src=root/'Binaries/Mac'
        manifest=json.loads((src/'UnrealEditor.modules').read_text())
        if manifest['BuildId']==build:continue
        dest=Path(folder)/plugin
        output=dest/'Binaries/Mac'
        output.mkdir(parents=True)
        for f in root.iterdir():
            if f.suffix=='.uplugin' or f.name in ('Resources','Config','Content','Shaders'): (dest/f.name).symlink_to(f)
        cache.mkdir(parents=True,exist_ok=True)
        for name,binary in manifest['Modules'].items():
            rsp=root/'Intermediate/Build/Mac/arm64/UnrealEditor/Development'/name/(binary+'.rsp')
            target=cache/binary
            args=shlex.split(rsp.read_text())
            assert '-dynamiclib' in args and '-o' in args
            args[args.index('-o')+1]=str(target)
            deps=[(engine/'Source'/x).resolve() for x in args if x.endswith('.o') or (x.endswith('.dylib') and x.startswith('../'))]
            if not target.exists() or any(x.stat().st_mtime>target.stat().st_mtime for x in deps+[rsp]):
                R=sorted({str(x.parent) for x in deps if x.suffix=='.dylib'})
                for path in R:args+=['-rpath',path]
                print('Linking project-local module',name,flush=True)
                sp.run(['xcrun','clang++',*args],check=True,cwd=engine/'Source')
            (output/binary).symlink_to(target)
        manifest['BuildId']=build
        (output/'UnrealEditor.modules').write_text(json.dumps(manifest))

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--engine',type=Path,default=Path(os.environ.get('UE_ENGINE_DIR',default)))
    parser.add_argument('--horizon',action='store_true',help='Launch the planetary campaign')
    parser.add_argument('--test',choices=['horizon','surface','spider','mantis','nomad'])
    parser.add_argument('--capture',action='store_true',help='Capture the First Horizon run on Metal')
    engine_args=parser.parse_args()
    engine=engine_args.engine.expanduser().resolve()
    project=p/'Odyssey.uproject'
    if not project.exists() or not (engine/'Binaries/Mac/UnrealEditor-Cmd').exists():
        parser.error('Pass --engine with the path to the Engine folder of the 5.8.4 source build.')
    if (engine/'Build/Build.version').exists():
        version=json.loads((engine/'Build/Build.version').read_text())
        if (version['MajorVersion'],version['MinorVersion'],version['PatchVersion'])!=(5,8,4):
            parser.error('This launcher is scoped to UE 5.8.4.')
    if any((p/'Plugins').glob('FieldQA_*')):
        parser.error('Another Surface Operations test has a plugin overlay active.')
    kind=engine_args.test
    horizon=kind=='horizon' or engine_args.horizon
    if engine_args.capture and kind!='horizon':parser.error('Use --capture with --test horizon.')
    if horizon and kind not in (None,'horizon'):parser.error('Select one map for each run.')
    tests={'horizon':'Odyssey.Planet.FirstHorizon','surface':'Odyssey.Surface.DeepSignal','spider':'Odyssey.Spider.G1','mantis':'Odyssey.Mantis.G1','nomad':'Odyssey.Nomad.G4'}
    args=[str(engine/'Binaries/Mac/UnrealEditor-Cmd'),str(project),
          ('/Game/Region01/L_Horizon' if horizon else '/Game/Earth/EarthCommand/Maps/L_EarthCommand_Slice')+'?ExplorerGeneration=1?NomadGeneration=4',
          '-game','-nop4','-noxr','-NoSaveConfig','-NoLiveCoding','-NoSourceControl','-NomadGeneration=4',
          '-ini:Game:[/Script/OdysseyBackend.OdysseyBackendSettings]:bOfflineDemo=True']
    if kind is None or kind in ('horizon','surface'):
        args+=['-SurfaceOps']
    if kind:
        report=p/('Saved/PlanetQA' if horizon else 'Saved/SurfaceQA')/('run-'+kind+'-'+str(os.getpid()))
        args+=['-unattended','-NoSplash','-nosound','-benchmark','-fps=30' if horizon else '-fps=60','-nullrhi',
               '-NoShaderWorker','-DDC=(ProjectPak,EnginePak,Local)','-NoRestoreOpenAssetTabs',
               '-NoAssetRegistryCache','-NoAssetRegistryCacheWrite',
               '-ini:Engine:[/Script/Engine.RendererSettings]:r.GenerateMeshDistanceFields=False',
               '-ExecCmds=Automation RunTests '+tests[kind],'-TestExit=Automation Test Queue Empty',
               '-abslog='+str(report.with_suffix('.log')),'-ReportExportPath='+str(report)]
        if kind in ('surface','horizon'):
            args+=['-OpsQA']
        else:
            args+=['-'+kind.capitalize()+'Output='+str(report.parent)]
        if engine_args.capture:
            view=report.parent/(report.name+'-frames')
            view.mkdir(parents=True)
            args=[a for a in args if a not in ('-nullrhi','-fps=30') and not a.startswith('-ExecCmds=')]
            rendering=('DisableAllScreenMessages,Odyssey.Debug.Overlay 0,r.DynamicGlobalIlluminationMethod 0,'
                       'r.ReflectionMethod 0,r.Streaming.MipBias 0,r.Streaming.PoolSize 620,r.ScreenPercentage 100,'
                       'r.Shadow.Virtual.NonNanite.IncludeInCoarsePages 0,r.Shadow.Virtual.OnePassProjection.MaxLightsPerPixel 32,'
                       'r.Shadow.Virtual.ResolutionLodBiasDirectional 0,r.Shadow.Virtual.ResolutionLodBiasLocal 2,'
                       'r.Shadow.Virtual.AllowScreenOverflowMessages 0,')
            args+=['-RenderOffscreen','-windowed','-ResX=1280','-ResY=720','-ForceRes','-fps=24','-corelimit=6',
                   '-NoPython','-NoTutorial','-NoAnalytics','-NoAutoSDK','-OpsShots','-OpsOutput='+str(view),
                   '-ini:Engine:[/Script/Engine.AutomationTestSettings]:DefaultInteractiveFramerate=0.5',
                   '-ini:Engine:[/Script/Engine.AutomationTestSettings]:DefaultInteractiveFramerateDuration=1',
                   '-ini:Engine:[DevOptions.Shaders]:NumUnusedShaderCompilingThreads=7',
                   '-ini:Engine:[DevOptions.Shaders]:NumUnusedShaderCompilingThreadsDuringGame=7',
                   '-ExecCmds='+rendering+'Automation RunTests '+tests[kind]]
            print('Frames',view,flush=True)
        print('Report',report,flush=True)
    with tempfile.TemporaryDirectory(prefix='FieldQA_',dir=p/'Plugins') as folder, tempfile.TemporaryDirectory(prefix='od-flight-') as paths:
        # Unreal parses some report arguments before unescaping spaces. A directory
        # link lets paths with spaces and Arabic characters resolve to the original.
        short=Path(paths)/'game'
        short.symlink_to(p)
        args=[a.replace(str(p),str(short)) for a in args]
        plugins(folder,engine)
        sp.run(args,check=True,cwd=p,timeout=1250 if horizon and kind else 600 if kind else None)
    if kind:
        results=json.loads((report/'index.json').read_bytes())['tests']
        if len(results)!=1 or results[0]['state']!='Success' or results[0]['errors']:
            raise SystemExit('Automation failed. Inspect '+str(report))
        if engine_args.capture and len(list(view.glob('[0-9][0-9]_*.png')))!=13:
            raise SystemExit('Missing gameplay captures. Inspect '+str(view))
        print(tests[kind],results[0]['state'])

if __name__=='__main__':
    main()
