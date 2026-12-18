"""Append generated records without reserializing any existing runtime byte."""
import sync_basics as tables
import ws_settings_sync as crypto
import csv,io

def codec_for(raw,encoding):return 'utf-16-le' if raw.startswith(b'\xff\xfe') else 'utf-16-be' if raw.startswith(b'\xfe\xff') else 'utf-8' if encoding=='utf-8-sig' else encoding

def append_records(raw,header,rows,key=None):
 if not rows:return raw
 original,encoding=crypto.decode_text(raw)
 assert '\0' not in original,'Do not append behind a text terminator'
 generated,_=crypto.decode_text(tables.dump((header,[],rows,encoding)))
 body=generated.split('\n',1)[1]
 codec=codec_for(raw,encoding)
 separator='' if original.endswith(('\n','\r')) else '\r\n'
 result=raw+(separator+body).encode(codec)
 assert result[:len(raw)]==raw
 def count(data):
  if key:return sum((r.get(key) or '').isdigit() for r in csv.DictReader(io.StringIO(crypto.decode_text(data)[0]),delimiter='\t'))
  return len(tables.load(data)[2])
 assert count(result)==count(raw)+len(rows)
 return result

def patch_field(raw,header,key,identifier,field,value):
 text,encoding=crypto.decode_text(raw);key_index=header.index(key);field_index=header.index(field)
 matches=[line for line in text.splitlines() if line.split('\t')[key_index]==str(identifier)]
 assert len(matches)==1,(identifier,len(matches));old=matches[0];cells=old.split('\t');assert len(cells)==len(header)
 cells[field_index]=str(value);new='\t'.join(cells);codec=codec_for(raw,encoding);before=old.encode(codec);assert raw.count(before)==1
 return raw.replace(before,new.encode(codec),1)
