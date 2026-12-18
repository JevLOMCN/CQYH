"""Packed v4 modifier append and lossless TSV row helpers for staged repairs."""
from pathlib import Path
import struct
from catalog import crypto
def read_table(path):
    text,encoding=crypto.decode_text(Path(path).read_bytes());rows=[line.split('\t') for line in text.splitlines()]
    return rows[0],rows[1:],encoding
def write_table(path,header,rows,encoding):
    Path(path).write_bytes(('\r\n'.join(['\t'.join(header)]+['\t'.join(row) for row in rows])+'\r\n').encode(encoding))
class Modifiers:
    def __init__(self,path):
        self.original=Path(path).read_bytes();self.blob=bytearray(self.original)
        tag,version,self.count=struct.unpack_from('<IIi',self.blob);assert (tag,version)==(0x46434b4d,4)
        assert len(self.blob)==12+self.count*3236;self.added=[]
    def node(self,kind,key,params=(0,0,0),name='ClassRepair'):
        ident=self.count+len(self.added);record=bytearray(3236);struct.pack_into('<6i',record,0,kind,0,0,0,0,key)
        label=(name+'_'+str(ident)).encode();assert len(label)<128;record[24:24+len(label)]=label
        for j,value in enumerate(params):
            xtype,expression=value if isinstance(value,tuple) else (0,str(value))
            expression=str(expression).encode();assert len(expression)<1024
            struct.pack_into('<i',record,152+j*1028,xtype);record[156+j*1028:156+j*1028+len(expression)]=expression
        self.blob.extend(record);self.added.append({'id':ident,'kind':kind,'key':key,'params':params,'name':name});return ident
    def link(self,ident,**links):
        offsets={'parent':4,'yes':8,'no':12,'next':16}
        assert self.count<=ident<self.count+len(self.added)
        for key,value in links.items():struct.pack_into('<i',self.blob,12+ident*3236+offsets[key],value)
    def chain(self,ids):
        for left,right in zip(ids,ids[1:]):self.link(left,next=right)
        return ids[0]
    def write(self,path):
        assert self.blob[12:12+self.count*3236]==self.original[12:]
        struct.pack_into('<i',self.blob,8,self.count+len(self.added));Path(path).write_bytes(self.blob)
