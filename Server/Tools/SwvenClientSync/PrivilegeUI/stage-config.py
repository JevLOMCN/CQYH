import csv,io,json,hashlib
from pathlib import Path
r=Path(__file__).parent;c=r/'candidate';manifest=[]
def sha(b):return hashlib.sha256(b).hexdigest().upper()
for name in ['monthlyCard.txt','monthlyCard_fast.txt','monthlyCard_green.txt','monthlyCard_classic.txt']:
 stock=(c/(name+'.stock')).read_bytes();text=stock.decode('utf-16');lines=text.splitlines(keepends=True);reader=csv.reader(io.StringIO(text,newline=''),delimiter='\t');last=0;rows=[]
 for cells in reader:
  rows.append((cells,''.join(lines[last:reader.line_num])));last=reader.line_num
 header=rows[0][0];idx=header.index('TypeEnum');supreme='6' if name.endswith('_classic.txt') else '9';out=[];removed=[];count=0
 for n,(cells,raw) in enumerate(rows):
  if n<2 or cells[0]=='0':out.append(raw);continue
  if cells[idx]!=supreme:removed.append({'Index':cells[0],'TypeEnum':cells[idx]});continue
  count+=1
  if supreme=='6':
   rawcells=raw.split('\t');rawcells[header.index('Cost')]='288';rawcells[header.index('Enable')]='1';raw='\t'.join(rawcells)
  assert raw.split('\t')[header.index('Cost')]=='288'
  out.append(raw)
 assert count==1
 new=b'\xff\xfe'+''.join(out).encode('utf-16le');(c/name).write_bytes(new)
 manifest.append({'archive':'MMOGame/Config/00000.pak','member':name,'stock_plain_sha256':sha(stock),'candidate_plain_sha256':sha(new),'removed_offer_rows':removed,'retained_supreme_type':int(supreme),'state_and_reward_table_unchanged':True})
name='title_classic.txt';stock=(c/(name+'.stock')).read_bytes();text=stock.decode('utf-16');lines=text.splitlines(keepends=True);head=lines[0].rstrip('\r\n').split('\t');display=head.index('Display');found=0
for i,line in enumerate(lines):
 if line.startswith('147\t'):
  cells=line.split('\t');assert cells[display]=='0';cells[display]='1';lines[i]='\t'.join(cells);found+=1
assert found==1
new=b'\xff\xfe'+''.join(lines).encode('utf-16le');(c/name).write_bytes(new);manifest.append({'archive':'MMOGame/Config/00000.pak','member':name,'stock_plain_sha256':sha(stock),'candidate_plain_sha256':sha(new),'edits':[{'ID':147,'field':'Display','stock':'0','candidate':'1'}],'attributes_unchanged':True})
name='MMOGame.int';stock=(c/(name+'.stock')).read_bytes();text=stock.decode('utf-16');section=text.index('[MMOUIMonthlyCard]');end=text.index('\n[',section+1);old='UI_TEXT_REMAININGTIME = "\u4f59%s\u5929"';newtext='UI_TEXT_REMAININGTIME = "\u9650\u65f6%s\u7279\u6743"';part=text[section:end];assert part.count(old)==1;part=part.replace(old,newtext);text=text[:section]+part+text[end:];new=b'\xff\xfe'+text.encode('utf-16le');(c/name).write_bytes(new)
manifest.append({'archive':'MMOGame/Localization/00000.pak','member':'INT\\MMOGame.int','candidate_file':name,'stock_plain_sha256':sha(stock),'candidate_plain_sha256':sha(new),'edits':[{'section':'MMOUIMonthlyCard','field':'UI_TEXT_REMAININGTIME','stock':'\u4f59%s\u5929','candidate':'\u9650\u65f6%s\u7279\u6743'}],'expiration_date_format_unchanged':True,'no_duration_constant':True})
(r/'PLAIN_PATCH_PLAN.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
print(json.dumps(manifest,ensure_ascii=True))
