"""Stage Chinese system mail text; preserve IDs, rewards and printf contracts."""
from pathlib import Path
import csv,io,re,json,hashlib
R=Path(__file__).resolve().parents[3]
A=Path('D:/1.05/compat-audit-20261207/user-feedback');A.mkdir(exist_ok=True)
FIXED={
0:('无主题','无正文'),
1:('兑换码奖励','亲爱的玩家，这是您兑换礼包码获得的奖励，请查收附件。感谢您对永恒传奇的支持，祝您游戏愉快！'),
2:('回馈奖励','您的回馈奖励已送达，请查收附件。感谢您对永恒传奇的支持！'),
3:('通关奖励','副本通关奖励，请查收。'),4:('系统补偿','技能书改写系统异常补偿，请查收。'),
2000:('被逐出行会','行会[%s]已将您逐出行会。'),2001:('入会申请未通过','您加入行会[%s]的申请已被拒绝。'),
2002:('结盟申请未通过','行会[%s]拒绝了您的结盟申请。'),2003:('未配置','未配置'),
2004:('行会副本奖励','恭喜您完成行会副本，请查收通关奖励。'),2005:('行会副本奖励','本次行会副本没有可领取的奖励。'),
2006:('行会维护','行会金币不足以支付维护费用，福利已冻结。'),2007:('行会解散','[%s]已解散您所在的[%s]。'),
2008:('行会战胜利','%s进攻%s获胜！获得：行会资金%d、粮食%d、木材%d、石料%d、铁矿%d。'),
2009:('行会战失败','%s未能抵御%s的进攻！损失：行会资金%d、粮食%d、木材%d、石料%d、铁矿%d。'),
2010:('行会战失败','%s进攻%s失败！损失：行会资金%d、粮食%d、木材%d、石料%d、铁矿%d。'),
2011:('行会战胜利','%s成功抵御%s的进攻！获得：行会资金%d、粮食%d、木材%d、石料%d、铁矿%d。'),
2012:('行会宣战','本行会已向行会[%s]宣战，行会战即将开始，请做好进攻准备。'),
2013:('行会宣战','行会[%s]已向本行会宣战，行会战即将开始，请做好防守准备。'),
2014:('行会结盟','行会[%s]与本行会结盟[%d]天。期间开启行会模式不会伤害盟友。'),
2015:('行会敌对','行会[%s]与本行会敌对[%d]天。期间击杀敌对行会成员不会增加PK值。'),
2016:('行会宣战',"本行会已向行会<font color='#B03060'>[%s]</font>宣战，开战时间为<font color='#B03060'>%d/%d 18:30-19:30</font>。<br>开战后通过比奇城【行会战传送员】进入敌方属地，限时摧毁敌方神鼎即可获胜。"),
2017:('行会宣战',"行会<font color='#B03060'>[%s]</font>已向本行会宣战，开战时间为<font color='#B03060'>%d/%d 18:30-19:30</font>。<br>开战后敌方会进攻本行会属地，请守护神鼎；神鼎被摧毁则防守失败。"),
2018:('行会战进攻胜利','本行会进攻行会[%s]获胜。'),2019:('行会战进攻失败','本行会进攻行会[%s]失败。'),
2020:('行会战防守胜利','本行会成功守住了属地。'),2021:('行会战防守失败','本行会未能守住属地。'),
3000:('商城购买：%s','感谢您在商城购买商品，请领取邮件附件。'),3001:('%s赠送%s','感谢您在商城购买商品，请领取邮件附件。'),3002:('包裹已满','您的包裹已满，物品已通过邮件发送，请领取附件。'),
3100:(None,'您的物品已成功售出，获得%I64d金币，已扣除交易税%I64d金币。'),
3101:(None,'您成功购买物品，花费%I64d金币，请领取附件。'),
3102:(None,'寄售时间已到，物品未售出，现退回原物品，请领取附件。'),
3103:(None,'您的竞拍未成功，保证金已退回，请领取附件。'),
3104:(None,'买家未在规定时间付清尾款，原寄售物品已退回，请领取附件。'),
3105:(None,'买家未在规定时间付清尾款，其保证金扣除系统10%费用后发放给您，请领取附件。'),
3106:(None,'您的竞拍出价已被超过，可在【我的竞拍】-【被超价】中继续出价。'),
3107:(None,'您的竞拍出价已提交，可在【我的竞拍】-【竞拍中】查看。'),
3108:(None,'您的寄售物品已被购买，买家须在24小时内付清尾款，可在【我的交易】-【已售出】查看。<br>逾期未付款，物品及保证金将退还卖家。'),
3109:(None,'您已购买寄售物品，请在24小时内通过【我的交易】-【已购入】付清尾款。<br>逾期未付款，物品及保证金将退还卖家。'),
3110:(None,'您未在规定时间付清尾款，购买失败，保证金将交付卖家。'),3111:(None,'您已取消寄售，原物品已退回，请领取附件。'),
3200:('金币购买成功','您以单价%.2f元宝购买了%d万金币，共花费%.2f元宝，请领取附件金币。'),
3201:('金币出售成功','您以单价%.2f元宝出售了%d万金币，共获得%.2f元宝，扣除交易税%.2f元宝，实际到账%.2f元宝。'),
3202:('求购订单已取消','您的求购订单已取消，退回%.2f元宝，请查收。'),
3203:('出售订单已取消','您的出售订单已取消，剩余%d万金币未售出，请领取附件。'),
3204:('金币购买失败','购买金币时发生异常，请联系管理员并提供本邮件。请勿删除！<br>%s'),
3205:('金币出售失败','出售金币时发生异常，请联系管理员并提供本邮件。请勿删除！<br>%s'),
5000:('队伍拍卖流拍','队伍拍卖物品流拍，现归队长所有，请领取附件。'),
5001:('队伍拍卖成功','您花费[%d]金币拍得队伍物品，请领取附件。'),
5002:('队伍拍卖收益','队伍物品已拍出，请领取您的收益。'),5003:('队伍拍卖退款','您的出价已被超过，保证金已退回，请查收。'),
6010:('永恒传奇问卷奖励','亲爱的玩家：<br>感谢您的支持与宝贵建议，现发放问卷奖励，请查收附件。'),
7000:('跨服沙巴克福利','等级达到20级的玩家上线可获得100万金币礼包，请领取附件。'),
7001:('竞技场排行奖励','您在竞技场中表现出色，城主龙相君特授予高级称号以示嘉奖，请查收。'),
}
SUBJECT={'Weapon Upgrade Complete':'武器升级完毕','Apprentice Level Up':'徒弟升级','Apprentice Level-Up Reward':'徒弟升级奖励','Fellow Disciple Congratulations':'同门祝贺',"Master's Congratulations":'师父祝贺','Apprentice Congratulations':'徒弟祝贺','Apprentice Graduated':'徒弟出师','Graduation':'出师奖励','Forced Graduation':'强制出师','Graduation Reminder':'出师提醒','Congratulation Reward':'祝贺奖励','Donation Ranking Reward':'捐献排行奖励'}
TEXT={"Your weapon upgrade is complete, come pick up your blade!":'您的武器已升级完毕，请前往三爷处取回！',
'Congratulations on leveling up! You received 1 Master-Apprentice Gift Pack!':'恭喜您升级，获得1个师徒礼包，请查收。',
'Congratulations, one of your apprentices leveled up! You received 1 Master-Apprentice Gift Pack!':'恭喜您的徒弟升级，您获得1个师徒礼包，请查收。',
"Your congratulations strengthened the bond between master and apprentice, so you gained a portion of your master's EXP":'您的祝贺增进了师徒情谊，现获得部分师父经验，请查收。',
'Your apprentice has graduated! You can open the Master-Apprentice panel to claim the corresponding graduation reward!':'您的徒弟已出师，请打开师徒面板领取出师奖励。',
'Congratulations on graduating! You can open the Master-Apprentice panel to claim the corresponding graduation reward!':'恭喜您出师，请打开师徒面板领取出师奖励。',
'You successfully forced graduation! You received a Graduation Gift Pack':'强制出师成功，获得出师礼包，请查收。',
'You have reached the graduation level and can apply to graduate. Open the Master-Apprentice interface to check.':'您已达到出师等级，可打开师徒面板申请出师。',
'Congratulations, one of your apprentices leveled up! You received 1 bottle of Honor-the-Master Wine!':'您的徒弟升级了，您获得1瓶敬师酒，请查收。',
'You performed outstandingly in the donation ranking, so this reward is issued.':'您在捐献排行中表现出色，现发放排行奖励，请查收。'}
GIFT={'Congratulation Letter':'祝贺信','Blessing Gift Box':'祝福礼盒','Heirloom Gift Box':'传承礼盒','Four Seas Gift Box':'四海礼盒','Dragon Brocade Tribute':'龙锦贡礼'}
def convert(v):
 if v in SUBJECT:return SUBJECT[v]
 if v in TEXT:return TEXT[v]
 m=re.fullmatch(r'Your (fellow disciple|master|apprentice) sent you level-up congratulations! You received a (.+?)\.?',v)
 if m:return {'fellow disciple':'同门','master':'师父','apprentice':'徒弟'}[m[1]]+'向您送来升级祝贺，您获得'+GIFT[m[2]]+'，请查收。'
 m=re.fullmatch(r'Your master spent (\d+) Gold to send you level-up congratulations! You received a (.+?), go collect it now\.',v)
 if m:return '师父花费'+m[1]+'金币向您送来升级祝贺，您获得'+GIFT[m[2]]+'，请查收。'
 m=re.fullmatch(r'Your congratulations inspired your (fellow disciple|apprentice), so you also (?:received a Righteousness Scroll\. Use it to gain|gained) (\d+) Righteousness\.',v)
 if m:
  who='同门' if m[1]=='fellow disciple' else '徒弟'
  return '您的祝贺激励了'+who+'，'+('您获得侠义卷轴，使用后增加'+m[2]+'点侠义值。' if 'Scroll' in v else '您获得'+m[2]+'点侠义值。')
 if not re.search('[A-Za-z]',v) or v.startswith('<#'):return v
 raise AssertionError(('untranslated',v))
def fmt(s):return re.findall(r'%(?:I64)?(?:\.\d+)?[sdfu]',s)
def main():
 p=R/'Server/NewServer/bin/commonconfig/setting/mail_template.txt';raw=p.read_bytes();rows=list(csv.reader(io.StringIO(raw.decode('utf16')),delimiter='\t'));old=[r[:] for r in rows]
 for r in rows[2:]:
  if not any(r):continue
  n=int(r[0]);new=FIXED.get(n)
  for i in (1,2):
   value=new[i-1] if new and new[i-1] is not None else convert(r[i]);assert fmt(value)==fmt(r[i]),(n,i);r[i]=value
 for before,after in zip(old,rows):assert before[:1]+before[3:]==after[:1]+after[3:] and len(before)==len(after)
 out=io.StringIO(newline='');csv.writer(out,delimiter='\t',lineterminator='\r\n').writerows(rows)
 (A/'mail_template-before.txt').write_bytes(raw);(A/'mail_template.txt').write_bytes(out.getvalue().encode('utf16'))
 report={'rows':len(rows),'changed_rows':sum(a!=b for a,b in zip(old,rows)),'ids_rewards_and_format_preserved':True,'sha256':hashlib.sha256((A/'mail_template.txt').read_bytes()).hexdigest()}
 (A/'mail-checks.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf8');print(report)
if __name__=='__main__':main()
