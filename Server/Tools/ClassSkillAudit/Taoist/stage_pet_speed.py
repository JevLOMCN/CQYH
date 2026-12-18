"""Two explicit integer API conversions for native pet Lua initialization."""
from pathlib import Path
import argparse,hashlib,json,shutil,time,difflib
BASE=Path(__file__).resolve().parent;REPO=BASE.parents[3]
RUNTIME=Path('D:/1.05/server-runtime-ws/bin/commonconfig/script/newai/sub_tree/pet_sub_tree.lua')
SOURCE=REPO/'Server/NewServer/bin/commonconfig/script/newai/sub_tree/pet_sub_tree.lua'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    p=argparse.ArgumentParser();p.add_argument('--apply-repo',action='store_true');a=p.parse_args()
    raw=RUNTIME.read_bytes();assert SOURCE.read_bytes()==raw,'Review divergent source/runtime Lua before integrating'
    shared=SOURCE.resolve()==RUNTIME.resolve()
    changed=raw
    for old,new in [(b'SetAttrA(npc, catWalkSpeed, walk_spd)',b'SetAttrA(npc, catWalkSpeed, math.floor(walk_spd))'),(b'SetGlobalCDDelayFrame(atk_spd)',b'SetGlobalCDDelayFrame(math.floor(atk_spd))')]:
        assert changed.count(old)==1;changed=changed.replace(old,new)
    out=BASE/('deployment-pet-speed-'+time.strftime('%Y%m%d-%H%M%S'));out.mkdir()
    candidate=out/'pet_sub_tree.lua';candidate.write_bytes(changed);backup=out/'pet_sub_tree.before.lua';shutil.copy2(RUNTIME,backup);assert sha(backup)==sha(RUNTIME)
    # ASCII substitutions preserve every other byte, including encoding/CRLF.
    patch=''.join(difflib.unified_diff(raw.decode('latin1').splitlines(True),changed.decode('latin1').splitlines(True),fromfile='a/Server/NewServer/bin/commonconfig/script/newai/sub_tree/pet_sub_tree.lua',tofile='b/Server/NewServer/bin/commonconfig/script/newai/sub_tree/pet_sub_tree.lua'))
    (BASE/'PUBLIC_PET_SPEED_INTEGRATION.patch').write_bytes(patch.encode('latin1'))
    if a.apply_repo:
        assert not shared,'Runtime script subtree is a junction: prepare only, normal stop, then apply manifest'
        SOURCE.write_bytes(changed);assert sha(SOURCE)==sha(candidate)
    assert RUNTIME.read_bytes()==raw,'Online Lua must remain unchanged until normal stop/apply'
    m={'status':'prepared','gui_verified':False,'ws_verified':False,'binary_unchanged':True,'repo_integrated':a.apply_repo,'repo_runtime_shared_script':shared,'basis':'Actual Skeleton PetAiInit receives walk_spd19.2; current integer SetAttrA binding rejects nonintegral values and aborts AI initialization before follow variables. Explicit math.floor only at two positive integer API boundaries restores former C++ integer conversion behavior, leaving formulas/units and globalLua conversion policy intact. Original full bytes and SHA retained. Also prevents fractional attack-delay failures for later levels. Other pet types with integral values unchanged; only Taoist real runtime test is claimed. Runtime commonconfig is plain but its script subtree is a junction; normal stop/apply updates both runtime and repo source atomically.','records':[{'target':str(RUNTIME),'source':str(candidate),'backup':str(backup),'before_sha256':sha(backup),'candidate_sha256':sha(candidate)}]}
    path=out/'manifest.json';path.write_text(json.dumps(m,indent=2),encoding='utf-8');print(path)
if __name__=='__main__':main()
