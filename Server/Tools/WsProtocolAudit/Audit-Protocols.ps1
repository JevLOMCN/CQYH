param(
 [string]$Reference='D:\TLCY\天龙传永\天龙游戏服务器\游戏服务器\游戏服务器\网络类',
 [string]$Server='D:\1.05\1.05CQYH\CQYH\Server',
 [string]$Logs='D:\1.05\server-runtime-ws\bin\log\2026_11_27',
 [string]$Output='D:\1.05\compat-audit-20261127\protocol-inventory'
)
$ErrorActionPreference='Stop'
New-Item -ItemType Directory -Path $Output -Force | Out-Null
$codec=Join-Path $Server 'NewServer\src\gateserver\ws_protocol.cpp'
$leaf=Join-Path $Server 'NewServer\src\gateserver\ws_ui_protocol.cpp'
$core=[IO.File]::ReadAllText($codec);$ui=[IO.File]::ReadAllText($leaf)
# Native generated size table supplies symbolic enum -> number, not compatibility.
$sizeText=[IO.File]::ReadAllText((Join-Path $Server 'Common\message\external_message_size.cpp'))
$nativeNames=@{};$nativeSymbols=@{}
foreach($direction in @('客户端','服务器')){
 $table=if($direction -eq '客户端'){'g_nC2SMessageSize'}else{'g_nS2CMessageSize'}
 $m=[regex]::Match($sizeText,'(?s)INT32\s+'+$table+'\[\]\s*=\s*\{(.*?)\};')
 foreach($r in [regex]::Matches($m.Groups[1].Value,'(?m)^\s*(-?\d+),\s*//\s*(\d+)\s+(\w+)')){
  $key=$direction+':'+$r.Groups[2].Value;$name=$r.Groups[3].Value
  $nativeNames[$key]=@{name=$name;length=[int]$r.Groups[1].Value};$nativeSymbols[$name.ToLowerInvariant()]=[int]$r.Groups[2].Value
 }
}
function Cases([string]$text,[string]$start,[string]$end){
 $at=$text.IndexOf($start);if($at -lt 0){return @()};$body=$text.Substring($at);if($end){$to=$body.IndexOf($end);if($to -ge 0){$body=$body.Substring(0,$to)}}
 @([regex]::Matches($body,'\bcase\s+(?:ExternalMessage::)?([\w]+)\s*:') | ForEach-Object {$_.Groups[1].Value})
}
$decodeCases=@(Cases $core 'Result DecodeInbound(' 'std::span<const std::uint8_t> ReferenceMessageSizeTable')
$encodeCases=@(Cases $core 'Result EncodeOutbound(std::span<const std::uint8_t> p,std::string_view user,const LoginAckSettings& cfg)' 'Result EncodeOutbound(std::span<const std::uint8_t> p,std::string_view user)')
$uiDecode=@(Cases $ui 'Result DecodeUiInbound(' 'Result EncodeUiOutbound(')
$uiEncode=@(Cases $ui 'Result EncodeUiOutbound(' '')
$framing=@{};foreach($m in [regex]::Matches($core.Substring($core.IndexOf('ClientPacketSize('),$core.IndexOf('Result DecodeCreateRole(')-$core.IndexOf('ClientPacketSize(')),'case\s+(\d+)\s*:\s*return\s+(\d+)')){$framing[[int]$m.Groups[1].Value]=[int]$m.Groups[2].Value}
# Explicit semantic mapping catalog; never derive wire compatibility from equal numbers.
$inMap=@{10=10;20=20;44=43;45=44;113=75;114=76;115=77;131=93;530=531;134=96;65=64;12=12;642=12;14=14;16=16;17=17;18=18;19=19;22=22;23=23;1002=1002;31=30;33=32;34=33;39=38;40=39;137=98}
$outTargets=@{1009=@(1009);92=@(93);93=@(94);94=@(95);95=@(96);96=@(97);97=@(98);98=@(99);175=@(179,541);536=@(179,541);538=@(543);139=@(142);9=@(9);1001=@(1001);1010=@(1010);33=@(33);14=@(14,77);15=@(15);17=@(17);35=@(35);45=@(45);46=@(46);47=@(47);48=@(48);50=@(50);60=@(60);61=@(60);62=@(62);64=@(64);65=@(65);18=@(18);19=@(19);1002=@(1002,1012);1003=@(1003);1004=@(1004);1005=@(1005);12=@(12);39=@(39);182=@(186);99=@(100);104=@(105)}
foreach($pair in @(@('g2c_sync_attr_change',77),@('g2c_sync_hp',78),@('g2c_sync_mp',79),@('g2c_sync_role_avatar',138))){if($nativeSymbols.ContainsKey($pair[0])){$outTargets[[int]$nativeSymbols[$pair[0]]]=@([int]$pair[1])}}
foreach($pair in @(@(117,'c2g_interact_with_npc'),@(119,'c2g_select_dialog_option'))){if($nativeSymbols.ContainsKey($pair[1])){$inMap[[int]$pair[0]]=[int]$nativeSymbols[$pair[1]]}}
foreach($pair in @(@('g2c_interact_result',167),@('g2c_role_level_up',74),@('g2c_exp_change',75),@('g2c_extra_exp_change',76))){if($nativeSymbols.ContainsKey($pair[0])){$outTargets[[int]$nativeSymbols[$pair[0]]]=@([int]$pair[1])}}
$featureSource=@{};$featureCases=@()
foreach($feature in @('chat','route','combat','shop')){$path=Join-Path $Server ('NewServer\src\gateserver\ws_'+$feature+'_protocol.cpp');if(Test-Path -LiteralPath $path){$content=[IO.File]::ReadAllText($path);$featureCases+=@(Cases $content ('Result Encode'+(Get-Culture).TextInfo.ToTitleCase($feature)+'Outbound(') '');$featureSource[$feature]=(Get-FileHash $path).Hash}}
$activeOut=@{};foreach($token in @($encodeCases+$uiEncode+$featureCases)){$id=0;if(![int]::TryParse($token,[ref]$id)){if(!$nativeSymbols.ContainsKey($token)){continue};$id=$nativeSymbols[$token]};if($id -notin @(181,183)){$activeOut[$id]=$true}}
$activeOut[139]=$true;$activeOut[538]=$true
foreach($pair in @(@(20,20),@(22,22),@(34,34),@(55,55),@(56,56),@(125,128),@(126,129),@(127,130),@(140,143),@(144,148),@(145,149),@(160,164),@(161,165),@(162,166),@(183,187))){$outTargets[$pair[0]]=@($pair[1]);$activeOut[$pair[0]]=$true}
$records=[Collections.Generic.List[object]]::new();$widths=@{byte=1;sbyte=1;bool=1;short=2;ushort=2;int=4;uint=4;long=8;ulong=8;Point=4}
foreach($file in Get-ChildItem -LiteralPath $Reference -Filter '*.cs' | Sort-Object Name){
 $text=[IO.File]::ReadAllText($file.FullName)
 $m=[regex]::Match($text,'(?s)\[封包信息描述\((?<a>.*?)\)\]\s*public\s+(?:(?:sealed|abstract|partial)\s+)*class\s+(?<name>\w+)')
 if(!$m.Success){continue};$a=$m.Groups['a'].Value
 $di=[regex]::Match($a,'来源\s*=\s*封包来源\.(\w+)');$id=[regex]::Match($a,'编号\s*=\s*(\d+)');$len=[regex]::Match($a,'长度\s*=\s*(\d+)');if(!$di.Success -or !$id.Success -or !$len.Success){continue}
 $direction=$di.Groups[1].Value;$ident=[int]$id.Groups[1].Value;$length=[int]$len.Groups[1].Value
 $ov=[regex]::Match($text,'override\s+ushort\s+封包编号\s*=>\s*(\d+)');$effective=if($ov.Success){[int]$ov.Groups[1].Value}else{$ident}
 $fields=@(foreach($f in [regex]::Matches($text,'(?s)\[封包字段描述\((?<a>.*?)\)\]\s*public\s+(?<type>[\w\[\]<>]+)\s+(?<name>\w+)')){
  $fa=$f.Groups['a'].Value;$off=[regex]::Match($fa,'下标\s*=\s*(\d+)');$fl=[regex]::Match($fa,'长度\s*=\s*(\d+)');$type=$f.Groups['type'].Value
  if(!$off.Success){continue};$decl=if($fl.Success){[int]$fl.Groups[1].Value}else{$null};$actual=if($widths.ContainsKey($type)){$widths[$type]}else{$decl}
  [pscustomobject]@{offset=[int]$off.Groups[1].Value;declared_width=$decl;serialized_scalar_width=$actual;type=$type;name=$f.Groups['name'].Value;line=1+([regex]::Matches($text.Substring(0,$f.Index),"`n")).Count;note=if($type -eq 'string' -or $type -eq 'byte[]'){'字符串/数组需结合serializer和producer；0宽度为变长'}elseif($null -ne $decl -and $decl -ne $actual){'声明宽度与标量写入宽度冲突，不能仅依属性长度判兼容'}else{''}}
 })
 $status='未适配';$mapped=@();$notes='尚无显式业务/格式转换，ID和长度相同不代表兼容';$evidence=''
 if($direction -eq '客户端'){
  if($inMap.ContainsKey($effective)){$status='显式转换/已审字段';$mapped=@($inMap[$effective]);$evidence='ws_protocol DecodeInbound 或 ws_ui_protocol DecodeUiInbound';$notes='仍受长度/槽范围/字段语义校验，不等于对应玩法全部实现'}
  if($effective -in @(1001,1006,1007,1013)){$status='Gate独立处理';$evidence='external_message_handler.cpp';$notes='账号票据/选角/删角/状态，需结合会话链路验收'}
  if($effective -eq 642){$status='已修复并实际验证';$notes='642场景完成转换native12；角色进入playing，HP/MP已实测恢复'}
 }else{
  $mapped=@($outTargets.Keys | Where-Object {$activeOut.ContainsKey($_) -and $outTargets[$_] -contains $effective} | Sort-Object)
  if($mapped.Count){$status='显式转换/已审字段';$evidence='ws_protocol EncodeOutbound 或 ws_ui_protocol EncodeUiOutbound';$notes='实际输出wireID已映射；未知字段/玩法不自动视为完整'}
  if($effective -in @(14,77,78,79)){$status='格式经Shipping二进制/探针验证';$notes='14→完整表+真实逐项77；78真实HP已用户验证；HP/MP已用户确认正常'}
  if($effective -eq 185){$status='未适配（主动冻结）';$mapped=@(181);$notes='native角色变量与WS索引语义未证明；不全量copy'}
  if($effective -eq 187){$status='部分任务命名空间支持';$mapped=@(183);$notes='只转换已证实的任务变量type4/击杀计数type6；其余角色/场景/menu变量仍拒绝'}
  if($effective -eq 186){$status='结构支持，设置语义待验';$notes='native182→WS186 128项；旧KeyManager/版本25存档不能直接当当前WS键位'}
  if($effective -eq 61){$status='替代实现/非61同格式';$mapped=@(61);$notes='native61拆成多条WS60实体生成，不产生参考WS61格式'}
  if($effective -eq 27){$notes='native27=SPIRIT不可同号透传；独立293→WS27叶编码已测但尚未接主codec/真实开关和RPC业务'}
 }
 if(($direction -eq '客户端' -and $effective -eq 40) -or ($direction -eq '服务器' -and $effective -eq 105)){$status='源码完成待部署';$notes='WS40→native39姿态切换，native104→WS105真实姿态同步；触发动作0遵循参考避免移动中动画；测试已通过，运行客户端退出后再部署验收'}
 if($effective -ne $ident){$notes+='；特性ID与overrideID冲突，注册/发送需分别核对'}
 $records.Add([pscustomobject]@{direction=$direction;attribute_id=$ident;effective_override_id=$effective;packet_kind=if($length){'定长'}else{'变长'};declared_length=$length;class_name=$m.Groups['name'].Value;fields=$fields;status=$status;mapped_native_ids=$mapped;framing_length=if($direction -eq '客户端' -and $framing.ContainsKey($ident)){$framing[$ident]}else{$null};evidence=$evidence;notes=$notes;source_path=$file.FullName;source_line=1+([regex]::Matches($text.Substring(0,$m.Index),"`n")).Count;source_sha256=(Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash})
}
$ordered=@($records | Sort-Object direction,attribute_id,class_name)
$ordered | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath (Join-Path $Output 'reference-protocols.json') -Encoding utf8
$gaps=@($ordered | Where-Object {$_.status -notin @('显式转换/已审字段','Gate独立处理','已修复并实际验证','格式经Shipping二进制/探针验证')})
$gaps | ForEach-Object {[pscustomobject]@{'方向'=$_.direction;'特性ID'=$_.attribute_id;'overrideID'=$_.effective_override_id;'类名'=$_.class_name;'状态'=$_.status;'说明'=$_.notes;'源码'=$_.source_path;'行'=$_.source_line}} | Export-Csv -LiteralPath (Join-Path $Output '全部待适配缺口.csv') -NoTypeInformation -Encoding utf8BOM
[pscustomobject]@{core_decode_cases=$decodeCases;core_encode_cases=$encodeCases;ui_decode_cases=$uiDecode;ui_encode_cases=$uiEncode;active_native_outbound_ids=@($activeOut.Keys | Sort-Object);inbound_explicit_mappings=@($inMap.Keys | Sort-Object | ForEach-Object {[pscustomobject]@{ws_id=$_;native_id=$inMap[$_]}});native_outbound_to_ws_mappings=@($outTargets.Keys | Sort-Object | ForEach-Object {[pscustomobject]@{native_id=$_;ws_ids=$outTargets[$_]}});frozen_native_outbound=@(181,183);note='这是源码case及显式映射索引，不是游戏功能已验收列表；181/183虽有case但return No，已排除active'} | ConvertTo-Json -Depth 9 | Set-Content -LiteralPath (Join-Path $Output 'current-codec-support.json') -Encoding utf8
$ordered | ForEach-Object {[pscustomobject]@{'方向'=$_.direction;'特性包号'=$_.attribute_id;'实际override包号'=$_.effective_override_id;'长度类型'=$_.packet_kind;'声明长度'=$_.declared_length;'类名'=$_.class_name;'字段偏移宽度'=($_.fields | ForEach-Object {"$($_.name):$($_.type)@$($_.offset)/声明$($_.declared_width)/标量$($_.serialized_scalar_width)"}) -join '; ';'适配状态'=$_.status;'原生映射ID'=$_.mapped_native_ids -join ',';'仅拆包表长度'=$_.framing_length;'说明'=$_.notes;'源码'=$_.source_path;'行号'=$_.source_line}} | Export-Csv -LiteralPath (Join-Path $Output '完整协议清单.csv') -NoTypeInformation -Encoding utf8BOM
$latest=Get-ChildItem -LiteralPath $Logs -Filter 'gate_server*.log' | Sort-Object LastWriteTime -Descending | Select-Object -First 1
$observed=@();if($latest){$fs=[IO.File]::Open($latest.FullName,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::ReadWrite);$reader=[IO.StreamReader]::new($fs);try{$text=$reader.ReadToEnd()}finally{$reader.Dispose()};$observed=@([regex]::Matches($text,'WS (outbound|inbound) message (\d+) (needs codec; suppressed|needs business adapter; ignored)') | Group-Object {$_.Groups[1].Value+':'+$_.Groups[2].Value} | ForEach-Object {$x=$_.Group[0];$dir=if($x.Groups[1].Value -eq 'outbound'){'服务器'}else{'客户端'};$id=[int]$x.Groups[2].Value;$meta=if($dir -eq '服务器'){$nativeNames[$dir+':'+$id]}else{$null};[pscustomobject]@{direction=$dir;logged_id=$id;id_namespace=if($dir -eq '服务器'){'native S2C'}else{'WS C2S'};native_name=if($meta){$meta.name}else{''};reference_classes=@($ordered | Where-Object {$_.direction -eq $dir -and $_.effective_override_id -in $(if($dir -eq '客户端'){@($id)}elseif($outTargets.ContainsKey($id)){$outTargets[$id]}else{@()})} | Select-Object -ExpandProperty class_name);native_declared_length=if($meta){$meta.length}else{$null};observations=$_.Count;current_source_support=if(($dir -eq '客户端' -and $id -eq 40) -or ($dir -eq '服务器' -and $id -eq 104)){'姿态转换源码/测试完成，尚未部署'}elseif($dir -eq '服务器' -and $activeOut.ContainsKey($id)){'源码当前有case；日志可能较旧/条件受限，不能据case声称已部署'}else{'当前未适配或主动冻结'};log_path=$latest.FullName}})}
$observed | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $Output 'latest-gate-unsupported.json') -Encoding utf8
$observed | ForEach-Object { $o=$_; [pscustomobject]@{方向=$o.direction;编号空间=$o.id_namespace;包号=$o.logged_id;原生名称=$o.native_name;原生长度=$o.native_declared_length;参考类及长度=(@($ordered | Where-Object {$_.direction -eq $o.direction -and $_.effective_override_id -in $(if($o.direction -eq '客户端'){@($o.logged_id)}elseif($outTargets.ContainsKey($o.logged_id)){$outTargets[$o.logged_id]}else{@()})} | ForEach-Object {"$($_.class_name)（$($_.packet_kind)/$($_.declared_length)B）"}) -join "; ");观测次数=$o.observations;状态=$o.current_source_support;日志=$o.log_path} } | Export-Csv -LiteralPath (Join-Path $Output '最新Gate实际缺口.csv') -NoTypeInformation -Encoding utf8BOM
$conflicts=@($ordered | Where-Object {$_.attribute_id -ne $_.effective_override_id})
$duplicates=@($ordered | Group-Object {$_.direction+':'+$_.attribute_id} | Where-Object Count -gt 1 | ForEach-Object {[pscustomobject]@{key=$_.Name;classes=@($_.Group.class_name)}})
$summary=[pscustomobject]@{generated_at=(Get-Date).ToString('o');total_classes=$ordered.Count;client_classes=@($ordered|Where-Object direction -eq '客户端').Count;server_classes=@($ordered|Where-Object direction -eq '服务器').Count;attribute_override_conflicts=$conflicts.Count;duplicate_attribute_groups=$duplicates.Count;latest_log=if($latest){$latest.FullName}else{''};observed_unsupported_ids=$observed.Count;codec_sha256=(Get-FileHash $codec).Hash;ui_codec_sha256=(Get-FileHash $leaf).Hash;warning='拆包长度表不是功能支持表；参考特性ID/override重复不自动选择；只能逐字段和真实会话验证兼容'}
$summary | ConvertTo-Json -Depth 6 | Set-Content (Join-Path $Output 'summary.json') -Encoding utf8
$conflicts | ConvertTo-Json -Depth 9 | Set-Content (Join-Path $Output 'attribute-override-conflicts.json') -Encoding utf8
$duplicates | ConvertTo-Json -Depth 6 | Set-Content (Join-Path $Output 'duplicate-packet-ids.json') -Encoding utf8
$md=[Collections.Generic.List[string]]::new();$md.Add('# 完整协议对比与当前实际缺口');$md.Add('');$md.Add("参考共 $($ordered.Count) 类：客户端 $($summary.client_classes)、服务端 $($summary.server_classes)。仅相同ID/长度绝不代表兼容。特性与override冲突 $($conflicts.Count) 项、重复特性组 $($duplicates.Count) 组均另存JSON。");$md.Add('');$md.Add('642进场已修复。1010心跳原生6B/无双14B错配已实证并修正，用户已确认跑步/NPC显示/背包交互恢复；HP/MP与双排快捷键此前也已确认。当前新增小退10/1009、NPC117/119/167、中文聊天131/179/541、线路530/134/543、战斗93..99和商店目录65/142的显式业务桥，新增详细属性20/34、装备44/128..130、任务20/113..115/164..166及有限任务进度187；独立测试账号结果见ws-functional-chain-probe.json与ws-combat-live-success.json，不代替真实GUI输入法、Shift动作及全部菜单验收。商店购买49待生成物品可编码预检、出售50因原生忽略数量而保持拒绝，未伪造第二线路。native181仍冻结；183仅放行已证明的任务type4/6，其他变量不全量拷贝。');$md.Add('');$md.Add('完整字段表见 完整协议清单.csv / reference-protocols.json；下面仅列最新Gate实际日志中的缺口。outbound编号是native空间，不能直接按同号参考WS包解释。');$md.Add('');$md.Add('|方向|日志ID空间|ID|原生名称|次数|当前状态|');$md.Add('|---|---|---:|---|---:|---|');foreach($o in $observed){$md.Add("|$($o.direction)|$($o.id_namespace)|$($o.logged_id)|$($o.native_name)|$($o.observations)|$($o.current_source_support)|")};$md.Add('');$md.Add('日志只输出方向/包号/计数及来源路径，未复制账号、票据、密钥、IP或原始会话payload。未出现的ID不代表功能已测；case存在也不等于所有分支/物品/槽位均支持。');$md | Set-Content -LiteralPath (Join-Path $Output '缺口说明.md') -Encoding utf8
$summary | Format-List
