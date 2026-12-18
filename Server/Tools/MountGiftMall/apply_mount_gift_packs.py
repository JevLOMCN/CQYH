# -*- coding: utf-8 -*-
"""Apply five treasure-mall mount gift packs (config + lua)."""
from __future__ import annotations

import shutil
import sys
from pathlib import Path

ROOT = Path(r"D:/1.05/1.05CQYH/CQYH")
RUNTIME = Path(r"D:/1.05/server-runtime-ws")
sys.path.insert(0, str(ROOT / "Server/Tools/WsSettingsSync"))
from ws_settings_sync import decode_text  # noqa: E402

GIFT_IDS = [19990001, 19990002, 19990003, 19990004, 19990005]
GIFT_FUNCS = [
    "MountGiftQiCheng",
    "MountGiftZhenShou",
    "MountGiftZhengZhan",
    "MountGiftHongHuang",
    "MountGiftZhiZun",
]
GIFT_NAMES = [
    "御兽启程礼包",
    "玛法珍兽礼包",
    "征战灵兽礼包",
    "洪荒圣兽礼包",
    "至尊神兽礼包",
]
GIFT_PRICES = [38, 98, 198, 348, 598]
GIFT_COLORS = [1, 2, 3, 4, 5]
GIFT_ICONS = [
    "Texture2D'MMO_ItemIcon_Supplies.gift01'",
    "Texture2D'MMO_ItemIcon_Supplies.gift02'",
    "Texture2D'MMO_ItemIcon_Supplies.gift03'",
    "Texture2D'MMO_ItemIcon_Supplies.gift04'",
    "Texture2D'MMO_ItemIcon_Supplies.gift04'",
]
OPEN_VARS = [246, 247, 248, 249, 250]
BUY_VARS = [241, 242, 243, 244, 245]

# name -> verified mount item id
PACKS: list[list[tuple[str, int]]] = [
    [
        ("追风", 39102),
        ("踏风隼", 39109),
        ("长牙", 39113),
        ("机关木鼠", 39115),
        ("三尾", 39120),
        ("踏云", 39122),
        ("利爪", 39125),
        ("苍狼", 39132),
        ("丰禄", 39137),
        ("彤云踏雪", 3920053),
        ("覆甲獠牙", 39112),
        ("驯鹿", 39104),
        ("血牙", 39119),
    ],
    [
        ("玛法之魂", 39103),
        ("琉璃鹿", 39105),
        ("剑齿虎", 39106),
        ("军机魔蝎", 39124),
        ("军机戎车", 39127),
        ("军机冰鳞", 39128),
        ("军机苍鹿", 39129),
        ("青尾", 39110),
        ("军机铠马", 3920100),
        ("啸月霜狼", 3920101),
        ("风火轮", 39167),
        ("王者战狼", 39169),
        ("军机三首蛟", 39170),
        ("蛮牛", 39118),
        ("驼驼", 39162),
        ("飞天魔毯", 39163),
        ("闻古剑", 39165),
        ("军机战象", 3920055),
        ("星空之魂蓝", 39141),
        ("星空之魂红", 39142),
        ("星空之魂紫", 39143),
    ],
    [
        ("白泽·幼", 39101),
        ("奔雷兽", 39107),
        ("龙髯", 39111),
        ("偃甲灵鼠", 39114),
        ("熔火龙蜥", 39116),
        ("牛魔", 39117),
        ("玄虎", 39121),
        ("灵兔", 39123),
        ("金蛇云辇", 39144),
        ("破魔战车", 39138),
        ("紫晶蝎", 39140),
        ("清波逐浪", 3920056),
    ],
    [
        ("巅峰战熊", 39126),
        ("苍龙", 39130),
        ("熔锋", 39134),
        ("炎息", 39135),
        ("腾蛇", 39171),
        ("龙裔霸主", 39166),
        ("玄螭", 39139),
        ("天马", 39164),
    ],
    [
        ("白泽", 39108),
        ("上古青龙", 39168),
        ("上古朱雀", 39161),
        ("上古白虎", 39155),
    ],
]

EXTRA_MOUNT_ITEMS = [
    {
        "id": 3920100,
        "name": "军机铠马",
        "mount": 31,
        "color": 2,
        "icon": "Texture2D'MMO_ItemIcon_Supplies.Mount_MechaHorse_01'",
        "desc": "双击使用，永久激活坐骑【军机铠马】。",
    },
    {
        "id": 3920101,
        "name": "啸月霜狼",
        "mount": 32,
        "color": 2,
        "icon": "Texture2D'MMO_ItemIcon_Supplies.Mount_Wolf_02'",
        "desc": "双击使用，永久激活坐骑【啸月霜狼】。",
    },
]


def rich_desc(idx: int) -> str:
    names = "、".join(n for n, _ in PACKS[idx])
    if idx == 0:
        return (
            f"<font color='#e5a122'>{GIFT_NAMES[idx]}</font><br>"
            f"<font color='#ffffff'>内含坐骑道具：</font><br>"
            f"<font color='#eec591'>{names}</font><br>"
            f"<font color='#ffffff'>御兽之力合计</font><font color='#e5a122'>+22</font><br>"
            f"<font color='#ffffff'>最高基础移速</font><font color='#e5a122'>+15%</font><br>"
            f"<font color='#ff6a6a'>每角色限购一次</font><br>"
            f"<font color='#ffffff'>双击开启后一次性获得全部坐骑道具。</font>"
        )
    if idx == 1:
        return (
            f"<font color='#e5a122'>{GIFT_NAMES[idx]}</font><br>"
            f"<font color='#ffffff'>内含坐骑道具：</font><br>"
            f"<font color='#eec591'>{names}</font><br>"
            f"<font color='#ffffff'>御兽之力合计</font><font color='#e5a122'>+63</font><br>"
            f"<font color='#ffffff'>最高基础移速</font><font color='#e5a122'>+15%</font><br>"
            f"<font color='#ffffff'>专属技能：军机巧械座驾与星空之魂系列均带专属骑乘加成，"
            f"风火轮/王者战狼/军机三首蛟等可于坐骑界面查看详细技能。</font><br>"
            f"<font color='#ff6a6a'>每角色限购一次</font><br>"
            f"<font color='#ffffff'>双击开启后一次性获得全部坐骑道具。</font>"
        )
    if idx == 2:
        return (
            f"<font color='#e5a122'>{GIFT_NAMES[idx]}</font><br>"
            f"<font color='#ffffff'>内含坐骑道具：</font><br>"
            f"<font color='#eec591'>{names}</font><br>"
            f"<font color='#ffffff'>御兽之力合计</font><font color='#e5a122'>+60</font><br>"
            f"<font color='#ffffff'>最高基础移速</font><font color='#e5a122'>+20%</font><br>"
            f"<font color='#ffffff'>技能说明：白泽巡狩、灵蕴雷殛、浪影随行等征战灵兽专属技能，"
            f"具体效果以坐骑界面为准。</font><br>"
            f"<font color='#ff6a6a'>每角色限购一次</font><br>"
            f"<font color='#ffffff'>双击开启后一次性获得全部坐骑道具。</font>"
        )
    if idx == 3:
        return (
            f"<font color='#e5a122'>{GIFT_NAMES[idx]}</font><br>"
            f"<font color='#ffffff'>内含坐骑道具：</font><br>"
            f"<font color='#eec591'>{names}</font><br>"
            f"<font color='#ffffff'>御兽之力合计</font><font color='#e5a122'>+30</font><br>"
            f"<font color='#ffffff'>最高基础移速</font><font color='#e5a122'>+20%</font><br>"
            f"<font color='#ffffff'>技能/沙巴克说明：厚土庇佑、行云布雨、销锋融镝、炎息煅体、万顷泽国、"
            f"极峰冰嚎、玄螭之誓、天马行空；龙裔霸主为巅峰沙巴克胜出象征。</font><br>"
            f"<font color='#ff6a6a'>每角色限购一次</font><br>"
            f"<font color='#ffffff'>双击开启后一次性获得全部坐骑道具。</font>"
        )
    return (
        f"<font color='#e5a122'>{GIFT_NAMES[idx]}</font><br>"
        f"<font color='#ffffff'>内含坐骑道具：</font><br>"
        f"<font color='#eec591'>{names}</font><br>"
        f"<font color='#ffffff'>御兽之力合计</font><font color='#e5a122'>+40</font><br>"
        f"<font color='#ffffff'>最高基础移速</font><font color='#e5a122'>+20%</font><br>"
        f"<font color='#ffffff'>八大神技：白泽巡狩、白泽恣游、众妙之门、冰原万里、"
        f"不熄之焰、南极离火、虎御风行、白虎控金。</font><br>"
        f"<font color='#ff6a6a'>每角色限购一次</font><br>"
        f"<font color='#ffffff'>双击开启后一次性获得全部坐骑道具。</font>"
    )


def read_item_text(path: Path) -> tuple[str, str]:
    raw = path.read_bytes()
    if path.name.lower() == "item.txt" and raw.startswith(b"\xff\xfe"):
        return raw.decode("utf-16"), "utf-16"
    text, enc = decode_text(raw)
    return text, enc


def write_text(path: Path, text: str, enc: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    if enc == "utf-16":
        path.write_bytes(text.encode("utf-16"))
    else:
        # preserve utf-8 / decoded plain
        path.write_text(text, encoding="utf-8", newline="\n")


def upsert_item_rows(text: str, rows: dict[int, str]) -> str:
    lines = text.splitlines()
    if not lines:
        raise RuntimeError("empty item.txt")
    out: list[str] = []
    seen: set[int] = set()
    for line in lines:
        if not line.strip():
            out.append(line)
            continue
        cols = line.split("\t")
        if cols and cols[0].isdigit():
            tid = int(cols[0])
            if tid in rows:
                out.append(rows[tid])
                seen.add(tid)
                continue
        out.append(line)
    # append missing before trailing empties
    missing = [rows[i] for i in sorted(rows) if i not in seen]
    if missing:
        while out and not out[-1].strip():
            out.pop()
        out.extend(missing)
        out.append("")
    return "\n".join(out) + ("\n" if text.endswith("\n") else "")


def clone_row(template: str, **overrides: object) -> str:
    cols = template.split("\t")
    hdr_map = {
        "ID": 0,
        "Name": 1,
        "Type": 2,
        "SubType": 3,
        "RequireLevel": 4,
        "RequireClass": 5,
        "MaxOwn": 8,
        "Color": 9,
        "BindType": 10,
        "DurType": 11,
        "Dur": 12,
        "Weight": 13,
        "CanDrop": 22,
        "Storage": 23,
        "Script": 24,
        "DisplayIcon": 25,
        "Description": 26,
        "CanSell": 32,
        "Log": 44,
        "Stat": 45,
        "Expensive": 46,
        "Auction": 51,
        "ShopTypeSell": 61,
    }
    for key, value in overrides.items():
        cols[hdr_map[key]] = str(value)
    # pad to template width
    return "\t".join(cols)


def pick_template(lines: list[str], tid: int) -> str:
    key = f"{tid}\t"
    for line in lines[2:]:
        if line.startswith(key):
            return line
    raise KeyError(tid)


def patch_real_money_shop(path: Path) -> None:
    text, enc = read_item_text(path) if False else (path.read_text(encoding="utf-8"), "utf-8")
    # file is plain utf-8 in repo/runtime
    raw = path.read_bytes()
    text, enc = decode_text(raw)
    lines = [ln for ln in text.splitlines() if ln.strip()]
    # drop old gift rows if re-run
    keep = []
    for ln in lines:
        cols = ln.split("\t")
        if cols and cols[0].isdigit() and int(cols[0]) in GIFT_IDS:
            continue
        keep.append(ln)
    # insert gifts at top of data (page1 hot), after header/type rows
    header, types = keep[0], keep[1]
    body = keep[2:]
    gift_rows = []
    for i, gid in enumerate(GIFT_IDS):
        # ItemID ItemCount Page Flag CurrentPrice OriginalPrice RenQi ShowPos ShowPic HotIndex
        gift_rows.append(
            f"{gid}\t1\t1\t1\t{GIFT_PRICES[i]}\t{GIFT_PRICES[i]}\t1\t{i}\t0\t{i+1}"
        )
    new_text = "\n".join([header, types] + gift_rows + body) + "\n"
    path.write_text(new_text, encoding="utf-8", newline="\n")


def patch_mount_wing(path: Path) -> None:
    text = path.read_text(encoding="utf-8")
    marker = "-- mount gift mall verified extensions"
    block = (
        f"\n{marker}\n"
        "MOUNT_VERIFIED_ITEM_TO_ID[39135] = 35  -- 炎息/焱息\n"
        "MOUNT_VERIFIED_ITEM_TO_ID[39144] = 43  -- 金蛇云辇\n"
        "MOUNT_VERIFIED_ITEM_TO_ID[3920100] = 31 -- 军机铠马\n"
        "MOUNT_VERIFIED_ITEM_TO_ID[3920101] = 32 -- 啸月霜狼\n"
        "for itemID, mountID in pairs({[39135]=35,[39144]=43,[3920100]=31,[3920101]=32}) do\n"
        "\tMOUNT_ITEM_TO_ID[itemID] = mountID\n"
        "end\n"
    )
    if marker in text:
        start = text.index(marker)
        # drop previous extension block through the following blank line before client-only ids / activate
        next_keep = text.find("\nMOUNT_CLIENT_ONLY_IDS", start)
        if next_keep < 0:
            next_keep = text.find("\nlocal function _ActivateMountByID", start)
        text = text[:start].rstrip() + "\n" + text[next_keep:]
    anchor = "for itemID, mountID in pairs(MOUNT_VERIFIED_ITEM_TO_ID) do MOUNT_ITEM_TO_ID[itemID] = mountID end"
    if anchor not in text:
        raise RuntimeError("mount_wing anchor missing")
    text = text.replace(anchor, anchor + "\n" + block, 1)
    path.write_text(text, encoding="utf-8", newline="\n")


def patch_package_lua(path: Path) -> None:
    text = path.read_text(encoding="utf-8")
    marker = "--==== Mount treasure-mall gift packs"
    pack_block_lines = [marker, ""]
    for i, _gid in enumerate(GIFT_IDS):
        items = PACKS[i]
        pack_block_lines.append("\t{")
        pack_block_lines.append(f"\t\tfunc = '{GIFT_FUNCS[i]}',")
        pack_block_lines.append(f"\t\tmaxitemcount = {len(items)},")
        pack_block_lines.append(f"\t\topentimesvariable = {OPEN_VARS[i]},")
        pack_block_lines.append("\t\tmaxopentimes = 1,")
        pack_block_lines.append(
            "\t\tbagfullmsg = '包裹空间不足，请清理包裹后再开启礼包。',"
        )
        for name, iid in items:
            pack_block_lines.append(
                f"\t\t{{ itemid = {iid}, itemcount = 1 }}, -- {name}"
            )
        pack_block_lines.append("\t},")
        pack_block_lines.append("")
    pack_block = "\n".join(pack_block_lines) + "\n"

    end_anchor = "------------------------Custom gift packs end"
    if end_anchor not in text:
        raise RuntimeError("PACKAGE_TABLE end anchor not found")
    if marker in text:
        start = text.index(marker)
        end = text.index(end_anchor, start)
        text = text[:start] + text[end:]
    text = text.replace(end_anchor, pack_block + end_anchor, 1)

    # patch generic opener for bagfullmsg + defer open counter
    old = """\t\tif (free_slot_count < p.maxitemcount) then
\t\t\treturn errItemBagFull;
\t\tend

\t\tif (p.checkvariable and p.waittime) then
\t\t\tif (pRole:GetTotalOnlineTime() - pRole:GetVariable(p.checkvariable) < p.waittime) then
\t\t\t\treturn errItemOpenPackageEarly;
\t\t\tend
\t\tend

\t\tif (p.opentimesvariable and p.maxopentimes) then
\t\t\tlocal open_times = pRole:GetVariable(p.opentimesvariable);
\t\t\tif (open_times >= p.maxopentimes) then
\t\t\t\treturn errItemOpenPackageTooMany;
\t\t\telse
\t\t\t\tpRole:SetVariable(p.opentimesvariable, open_times+1);
\t\t\tend
\t\tend
		
\t\tfor _,v in ipairs(p) do
\t\t\tif type(v) == 'table' then
\t\t\t\t_award(v, class, sex, itembag, pRole, itemid);
\t\t\tend
\t\tend

\t\treturn errSuccess;"""
    new = """\t\tif (free_slot_count < p.maxitemcount) then
\t\t\tif p.bagfullmsg then
\t\t\t\tpRole:Say(pRole:GetObjID(), cltNormal, p.bagfullmsg);
\t\t\t\treturn errItemNoConsumeUse;
\t\t\tend
\t\t\treturn errItemBagFull;
\t\tend

\t\tif (p.checkvariable and p.waittime) then
\t\t\tif (pRole:GetTotalOnlineTime() - pRole:GetVariable(p.checkvariable) < p.waittime) then
\t\t\t\treturn errItemOpenPackageEarly;
\t\t\tend
\t\tend

\t\tlocal open_times = 0;
\t\tif (p.opentimesvariable and p.maxopentimes) then
\t\t\topen_times = pRole:GetVariable(p.opentimesvariable);
\t\t\tif (open_times >= p.maxopentimes) then
\t\t\t\treturn errItemOpenPackageTooMany;
\t\t\tend
\t\tend
		
\t\tfor _,v in ipairs(p) do
\t\t\tif type(v) == 'table' then
\t\t\t\t_award(v, class, sex, itembag, pRole, itemid);
\t\t\tend
\t\tend

\t\tif (p.opentimesvariable and p.maxopentimes) then
\t\t\tpRole:SetVariable(p.opentimesvariable, open_times+1);
\t\tend

\t\treturn errSuccess;"""
    if old not in text:
        if "bagfullmsg" not in text or "open_times+1" not in text:
            raise RuntimeError("package opener block not found for patch")
    else:
        text = text.replace(old, new, 1)
    path.write_text(text, encoding="utf-8", newline="\n")


def build_item_rows(template_mount: str, template_gift: str) -> dict[int, str]:
    rows: dict[int, str] = {}
    for extra in EXTRA_MOUNT_ITEMS:
        rows[extra["id"]] = clone_row(
            template_mount,
            ID=extra["id"],
            Name=extra["name"],
            RequireLevel=30,
            MaxOwn=99999,
            Color=extra["color"],
            BindType=0,
            DurType="DURTYPE_STACK",
            Dur=1,
            Weight=1,
            CanDrop=1,
            Storage=1,
            Script="ActivateMountCommon",
            DisplayIcon=extra["icon"],
            Description=extra["desc"],
            CanSell=1,
            Log=1,
            Stat=1,
            Expensive=1,
            Auction=1,
            ShopTypeSell=2,
        )
    # ensure 炎息 item name matches mount (keep id 39135)
    # gift packs
    for i, gid in enumerate(GIFT_IDS):
        rows[gid] = clone_row(
            template_gift,
            ID=gid,
            Name=GIFT_NAMES[i],
            RequireLevel=1,
            MaxOwn=1,
            Color=GIFT_COLORS[i],
            BindType=3,
            DurType="DURTYPE_STACK",
            Dur=1,
            Weight=0,
            CanDrop=0,
            Storage=1,
            Script=GIFT_FUNCS[i],
            DisplayIcon=GIFT_ICONS[i],
            Description=rich_desc(i),
            CanSell=0,
            Log=1,
            Stat=1,
            Expensive=1,
            Auction=0,
            ShopTypeSell=2,
        )
    # rename 39135 to 炎息 if present in apply targets via separate optional
    return rows


def patch_item_file(path: Path, rows: dict[int, str], rename_yanxi: bool = True) -> None:
    text, enc = read_item_text(path)
    lines = text.splitlines()
    if rename_yanxi:
        key = "39135\t"
        for i, line in enumerate(lines):
            if line.startswith(key):
                cols = line.split("\t")
                cols[1] = "炎息"
                if len(cols) > 26 and "焱息" in cols[26]:
                    cols[26] = cols[26].replace("焱息", "炎息")
                # ensure script activates correctly via verified map
                if len(cols) > 24 and cols[24] in ("ActivateMount26", "ActivateMountCommon", ""):
                    cols[24] = "ActivateMountCommon"
                lines[i] = "\t".join(cols)
                break
    text = "\n".join(lines)
    if text and not text.endswith("\n") and path.read_bytes().endswith(b"\n"):
        pass
    text = upsert_item_rows(text, rows)
    write_text(path, text if text.endswith("\n") else text + "\n", enc)


def sync_copy(src: Path, dst: Path) -> None:
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dst)


def patch_encrypted_client_item(path: Path, rows: dict[int, str]) -> None:
    from ws_settings_sync import load_tables, source_text, decrypt

    key_path = Path(r"D:/客户端加解密/keys/ws_pos_tables.bin")
    keys = load_tables(key_path, None)
    inverse = [bytes(t.index(i) for i in range(256)) for t in keys]
    raw = path.read_bytes()
    text, enc, kind = source_text(raw, keys)
    assert kind == "ws-positional", kind
    # work on decoded text then re-encrypt
    lines = text.splitlines()
    # rename 炎息
    for i, line in enumerate(lines):
        if line.startswith("39135\t"):
            cols = line.split("\t")
            cols[1] = "炎息"
            if len(cols) > 26:
                cols[26] = cols[26].replace("焱息", "炎息")
            if len(cols) > 24:
                cols[24] = "ActivateMountCommon"
            lines[i] = "\t".join(cols)
            break
    text2 = upsert_item_rows("\n".join(lines) + "\n", rows)
    # preserve utf-16 encoding used by live client
    payload = text2.encode(enc)
    encrypted = decrypt(payload, inverse)
    # backup once
    bak = path.with_suffix(path.suffix + ".bak-mountgift")
    if not bak.exists():
        bak.write_bytes(raw)
    path.write_bytes(encrypted)
    # verify roundtrip
    verify, _, kind2 = source_text(path.read_bytes(), keys)
    assert kind2 == "ws-positional"
    for gid in GIFT_IDS:
        assert str(gid) in verify
    assert "3920100" in verify and "军机铠马" in verify


def main() -> None:
    # uniqueness checks
    all_names = [n for pack in PACKS for n, _ in pack]
    assert len(all_names) == 58 and len(set(all_names)) == 58, (len(all_names), len(set(all_names)))
    assert sum(GIFT_PRICES) == 1280

    repo_item = ROOT / "Server/NewServer/bin/commonconfig/setting/item.txt"
    repo_shop = ROOT / "Server/NewServer/bin/commonconfig/setting/real_money_shop.txt"
    repo_pkg = ROOT / "Server/NewServer/bin/commonconfig/script/item/package.lua"
    repo_mount = ROOT / "Server/NewServer/bin/commonconfig/script/item/mount_wing.lua"
    client_item = ROOT / "Client/client/UE3/MMOGame/Config/item.txt"
    live_item = Path(r"D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/item.txt")
    live_fast = Path(r"D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/item_fast.txt")
    assets_item = ROOT / "Client Assets/NewServer/bin/commonconfig/setting/item.txt"
    assets_shop = ROOT / "Client Assets/NewServer/bin/commonconfig/setting/real_money_shop.txt"

    text, _ = read_item_text(repo_item)
    lines = text.splitlines()
    template_mount = pick_template(lines, 3920053)
    template_gift = pick_template(lines, 1410139)
    rows = build_item_rows(template_mount, template_gift)

    patch_item_file(repo_item, rows)
    patch_real_money_shop(repo_shop)
    patch_package_lua(repo_pkg)
    patch_mount_wing(repo_mount)
    patch_item_file(client_item, rows)
    for optional_item in (assets_item,):
        if optional_item.exists():
            try:
                patch_item_file(optional_item, rows)
            except PermissionError as exc:
                print("skip", optional_item, exc)
    if assets_shop.exists():
        try:
            patch_real_money_shop(assets_shop)
        except Exception as exc:
            print("skip", assets_shop, exc)
    if live_item.exists():
        patch_encrypted_client_item(live_item, rows)
    if live_fast.exists():
        try:
            patch_encrypted_client_item(live_fast, rows)
        except Exception as exc:
            print("skip item_fast", exc)

    # runtime copies
    rt_setting = RUNTIME / "bin/commonconfig/setting"
    rt_script = RUNTIME / "bin/commonconfig/script/item"
    sync_copy(repo_item, rt_setting / "item.txt")
    sync_copy(repo_shop, rt_setting / "real_money_shop.txt")
    sync_copy(repo_pkg, rt_script / "package.lua")
    sync_copy(repo_mount, rt_script / "mount_wing.lua")
    cache_setting = RUNTIME / "bin/cache/commonconfig/setting"
    if cache_setting.exists():
        sync_copy(repo_item, cache_setting / "item.txt")
        sync_copy(repo_shop, cache_setting / "real_money_shop.txt")
    repo_cache = ROOT / "Server/NewServer/bin/cache/commonconfig/setting"
    if repo_cache.exists():
        sync_copy(repo_item, repo_cache / "item.txt")
        sync_copy(repo_shop, repo_cache / "real_money_shop.txt")

    report = {
        "gifts": [
            {
                "id": GIFT_IDS[i],
                "name": GIFT_NAMES[i],
                "price": GIFT_PRICES[i],
                "func": GIFT_FUNCS[i],
                "open_var": OPEN_VARS[i],
                "buy_var": BUY_VARS[i],
                "mount_count": len(PACKS[i]),
                "items": [{"name": n, "id": iid} for n, iid in PACKS[i]],
            }
            for i in range(5)
        ],
        "extra_mount_items": EXTRA_MOUNT_ITEMS,
        "total_mounts": 58,
        "total_price": 1280,
    }
    out = ROOT / "Server/Tools/MountGiftMall/APPLY_RESULT.json"
    out.write_text(
        __import__("json").dumps(report, ensure_ascii=False, indent=2), encoding="utf-8"
    )
    print(out)
    print("OK gifts", GIFT_IDS, "prices", GIFT_PRICES)


if __name__ == "__main__":
    main()
