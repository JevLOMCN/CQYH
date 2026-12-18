"""Read-only native MDF graph view; function index is distinct from node ID."""
import struct,sys
from catalog import ROOT
def main():
    blob=(ROOT/'setting/modifier_tree.mdf').read_bytes()
    for root in map(int,sys.argv[1:]):
        print('ROOT',root);pending=[root];seen=set()
        while pending and len(seen)<45:
            ident=pending.pop(0)
            if not ident or ident in seen:continue
            seen.add(ident);at=12+ident*3236
            kind,parent,yes,no,nxt,key=struct.unpack_from('<6i',blob,at);params=[]
            for n in range(3):
                p=at+152+n*1028;params.append((struct.unpack_from('<i',blob,p)[0],blob[p+4:p+1028].split(b'\0')[0].decode(errors='replace')))
            print(ident,'kind',kind,'function',key,'params',params,'yes',yes,'no',no,'next',nxt)
            pending.extend((yes,no,nxt))
if __name__=='__main__':main()
