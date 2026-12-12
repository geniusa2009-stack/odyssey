"""Run against the actual Odyssey.uproject, with short paths for the command-line parser."""
import argparse
import time
import os
import subprocess
import tempfile
from pathlib import Path
import json

args=argparse.ArgumentParser()
args.add_argument('stage',choices=['import','rig','test','cook','capture'])
args.add_argument('--engine',required=True,type=Path)
args.add_argument('--generation',type=int,choices=range(1,5),default=1)
opt=args.parse_args()
art=Path(__file__).resolve().parents[1]
project=art.parents[2]
stage=opt.stage
saved=project/'Saved'/'CharacterMaster'
saved.mkdir(parents=True,exist_ok=True)
log=saved/(stage+'_'+str(os.getpid())+'.log')
env=dict(os.environ)
with tempfile.TemporaryDirectory(prefix='ody-character-') as tmp:
    root=Path(tmp)
    (root/'game').symlink_to(project,True)
    (root/'records').symlink_to(saved,True)
    cmd=[str(opt.engine/'Binaries/Mac/UnrealEditor-Cmd'),str(root/'game/Odyssey.uproject'),
         '-unattended','-nop4','-nosound','-NoSplash','-noxr','-NoRestoreOpenAssetTabs',
         '-abslog='+str(root/'records'/log.name),'-NoShaderWorker','-DDC=NoShared','-ini:Engine:[/Script/Engine.RendererSettings]:r.GenerateMeshDistanceFields=False']
    if stage!='capture':
        cmd+=['-nullrhi']
    if stage in ('import','rig'):
        (root/'master_import.py').symlink_to(art/'Source'/('master_'+stage+'.py'))
        cmd+=['/Engine/Maps/Entry','-ExecutePythonScript='+str(root/'master_import.py'),
              '-EnablePlugins=PythonScriptPlugin','-RenderOffscreen']
    elif stage=='cook':
        env.setdefault('ANDROID_HOME',str(Path.home()/'Library/Android/sdk'))
        env.setdefault('NDKROOT',str(Path(env['ANDROID_HOME'])/'ndk/27.2.12479018'))
        env.setdefault('JAVA_HOME','/Library/Java/JavaVirtualMachines/temurin-17.jdk/Contents/Home')
        packages=['/Game/'+f.relative_to(project/'Content').with_suffix('').as_posix()
                  for f in (project/'Content/Characters/Master01').rglob('*.uasset')]
        assert len(packages)>8
        cmd+=['-run=cook','-targetplatform=Android_ASTC','-PACKAGE='+'+'.join(packages),
              '-OutputDir='+str(root/'records/Cook/[Platform]'),'-CookSinglePackage','-CookProcessCount=1',
              '-NoDefaultMaps','-NoGameAlwaysCook','-SkipZenStore']
    else:
        g=opt.generation
        tests='Odyssey.Gameplay.ExplorerTraversal'
        if stage=='test':
            tests+='+Odyssey.Gameplay.LanderLanding+Odyssey.Character.AvatarSpec+Odyssey.Character.MasterCharacter'
        cmd+=[f'/Game/Earth/EarthCommand/Maps/L_EarthCommand_Slice?ExplorerGeneration={g}',
              '-game',f'-ExplorerGeneration={g}','-benchmark','-fps=60',
              '-ini:Game:[/Script/OdysseyBackend.OdysseyBackendSettings]:bOfflineDemo=True',
              '-ExecCmds=Automation RunTests '+tests,'-TestExit=Automation Test Queue Empty',
              '-ReportExportPath='+str(root/f'records/{stage}{g}')]
        if g==1:
            cmd+=['-CrewPoseDir='+str(root/'game/ArtSource/Characters/Master01/Checks/Poses')]
        if stage=='capture':
            cmd+=['-RenderOffscreen','-ResX=960','-ResY=600','-windowed','-NoVSync',
                  '-ExplorerEvidenceDir='+str(root/'game/ArtSource/Characters/Master01/Evidence'),
                  '-ini:Engine:[SystemSettings]:r.ShadowQuality=1','-ini:Engine:[SystemSettings]:r.ScreenPercentage=85']
    with (saved/(stage+'.stdout')).open('w') as stream:
        started=time.time()
        status=subprocess.run(cmd,env=env,stdout=stream,stderr=subprocess.STDOUT).returncode
    content=log.read_text(errors='replace') if log.exists() else (saved/(stage+'.stdout')).read_text(errors='replace')
    errors=[s for s in content.splitlines() if any(k in s for k in ('Error:', 'Traceback','Exception:', 'Fatal error','Assertion failed','MASTER_'))]
    print('\n'.join(errors[-16:]))
    print(stage,'exit',status,log)
    if stage in ('import','cook','rig') and status:
        raise SystemExit(status if status>0 else 1)
    if stage=='import':
        assert 'MASTER_IMPORT_OK' in content and 'FAILED TO MERGE BONES' not in content and 'AssetCheck: Error:' not in content
    elif stage=='rig':
        assert 'MASTER_RIG_OK' in content
    elif stage=='cook':
        assert 'Success - 0 error(s)' in content
    else:
        report_file=saved/f'{stage}{g}/index.json'
        if not report_file.exists() or report_file.stat().st_mtime<started-1:
            raise RuntimeError('No fresh game report, see '+str(log))
        result=json.loads(report_file.read_bytes())
        report=[{'test':t['fullTestPath'],'result':t['state'],'events':[entry['event']['message'] for entry in t['entries']
                if entry['event']['type']!='Info' or 'Master' in entry['event']['message'] or t['testDisplayName']=='ExplorerTraversal']} for t in result['tests']]
        print([(t['test'],t['result']) for t in report])
        (art/'Checks'/f'{stage}_G{g}.json').write_text(json.dumps(report,indent=2))
        assert not status and report and all(t['result']=='Success' for t in report)
