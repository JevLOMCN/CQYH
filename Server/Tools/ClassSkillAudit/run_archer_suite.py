"""Sequential owned-role WS acceptance; stop at the first failure to repair it."""
from pathlib import Path
import json,subprocess,sys,time
ROOT=Path(__file__).resolve().parent
OUT=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
SUITES={
 'rapid': [('rapid-base-solo','probe_archer_rapid.py','0'),('rapid-base-group','probe_archer_rapid.py','0','group'),
   ('rapid-phantom-solo','probe_archer_rapid.py','1'),('rapid-phantom-group','probe_archer_rapid.py','1','group'),
   ('rapid-might-solo','probe_archer_rapid.py','2'),('rapid-seamless-solo','probe_archer_rapid.py','3')],
 'area': [('scatter-base','probe_archer_area.py','2045','0'),('scatter-four','probe_archer_area.py','2045','1'),
   ('scatter-marks','probe_archer_area.py','2045','2'),('scatter-rain','probe_archer_area.py','2045','3'),('phoenix','probe_archer_area.py','2054','0')],
 'effects': [('assault-spirit-burn','probe_archer_effects.py','2048','3'),('piercing-burn','probe_archer_effects.py','2050','1'),('piercing-slow','probe_archer_effects.py','2050','2')],
 'veil': [('veil-bloom','probe_archer_reactive.py','2058','1'),('veil-agility','probe_archer_reactive.py','2058','2'),('veil-magic','probe_archer_reactive.py','2058','3')],
 'mark': [('mark-chain','probe_archer_mark_push.py','1'),('mark-spirit','probe_archer_mark_push.py','2'),('mark-daze','probe_archer_mark_push.py','3')],
 'focus': [('focus-hunter','probe_archer_passives.py','1'),('focus-condensed','probe_archer_passives.py','2'),('focus-three','probe_archer_passives.py','3')],
 'evasion': [('evasion-flash','probe_archer_evasion.py','1'),('evasion-mind','probe_archer_evasion.py','2'),('evasion-return','probe_archer_evasion.py','3'),('evasion-gale','probe_archer_evasion.py','4')],
 'protection': [('protection-physical-archery','probe_archer_protection.py','3'),('protection-melee','probe_archer_protection.py','2'),('protection-magic-excluded','probe_archer_protection.py','6')],
}
SUITES['fixes']=[('evasion-return','probe_archer_evasion.py','3'),('mark-spirit','probe_archer_mark_push.py','2'),('mark-daze','probe_archer_mark_push.py','3'),('push-immunity','probe_archer_push_immunity.py'),('renumbered-spawns','probe_spawn_indices.py')]

SUITES['remaining']=SUITES['effects'][1:]+SUITES['evasion']+SUITES['protection']+SUITES['veil']+SUITES['mark']

def main():
    suite=sys.argv[1];results=[];run=OUT/('suite-'+suite+'-'+time.strftime('%H%M%S'));run.mkdir()
    jobs=SUITES[suite]
    pause_file=Path(sys.argv[sys.argv.index('--pause-file')+1]) if '--pause-file' in sys.argv else None
    assert len({job[0] for job in jobs})==len(jobs),'Duplicate case names would overwrite acceptance evidence'
    if len(sys.argv)>3 and sys.argv[2]=='--from':jobs=jobs[next(i for i,x in enumerate(jobs) if x[0]==sys.argv[3]):]
    for name,script,*args in jobs:
        # Shared runtime handover only after the previous probe has completed
        # normal owned-role cleanup. Never terminate an active game probe.
        if pause_file and pause_file.exists():
            paused={'paused':True,'next_case':name,'run':str(run),'completed':len(results),'total':len(jobs)}
            (run/'pause.json').write_text(json.dumps(paused,indent=2),encoding='utf-8')
            print(json.dumps(paused),flush=True)
            return 2
        report=run/(name+'.json');start=time.monotonic()
        p=subprocess.run([sys.executable,str(ROOT/script),str(report),*args],capture_output=True,text=True,encoding='utf-8',errors='replace')
        (run/(name+'.stdout.txt')).write_text(p.stdout+'\n'+p.stderr,encoding='utf-8')
        data=json.loads(report.read_text(encoding='utf-8')) if report.exists() else {'error':'No report'}
        result={'case':name,'success':p.returncode==0 and data.get('success') is True,'seconds':round(time.monotonic()-start,1),'report':str(report)}
        if not result['success']:result['error']=data.get('error',p.stderr[-1000:])
        results.append(result);(run/'summary.json').write_text(json.dumps(results,indent=2),encoding='utf-8');print(json.dumps(result),flush=True)
        if not result['success']:return 1
    return 0
if __name__=='__main__':sys.exit(main())
