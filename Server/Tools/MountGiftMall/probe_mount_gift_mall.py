# -*- coding: utf-8 -*-
"""WS probe: treasure-mall mount gift buy / open / bag-full / buy-once."""
from __future__ import annotations

import json
import secrets
import struct
import sys
import traceback
from pathlib import Path

RUNTIME = Path(r"D:/1.05/server-runtime-ws")
sys.path.insert(0, str(RUNTIME))

from probe_ws_basics import balances, gm  # noqa: E402
from probe_ws_functional_chain import Client  # noqa: E402

GIFT_IDS = [19990001, 19990002, 19990003, 19990004, 19990005]
GIFT_PRICES = [38, 98, 198, 348, 598]
PACK0_ITEMS = [39102, 39109, 39113, 3920053, 39104]
OUT = Path(__file__).with_name("probe-mount-gift-live.json")


def u16(p, at):
    return struct.unpack_from("<H", p, at)[0]


def u32(p, at):
    return struct.unpack_from("<I", p, at)[0]


def records(p, at):
    found = []
    while at < len(p):
        begin = at
        assert p[at] == 15
        item = {
            "template": u32(p, at + 9),
            "container": p[at + 13],
            "slot": p[at + 14],
            "dur": u32(p, at + 15),
            "guid_hex": p[at + 1 : at + 9].hex(),
        }
        mask = u16(p, at + 24)
        bits = u32(p, at + 26)
        at += 34
        if bits & 1:
            at += 1
        for i in range(4):
            if bits & (2 << i):
                at += 2
        for group in range(8):
            if mask & (0x100 << group):
                runemask = u16(p, at)
                at += 6
                for i in range(6):
                    if runemask & (1 << i):
                        at += 2
        if bits & 0x800:
            at += 1
        if bits & 0x1000:
            at += 11
        if bits & 0x2000:
            at += 4
        for i in range(3):
            if bits & (0x4000 << i):
                at += 4
        if bits & 0x80000:
            at += 4
        assert begin < at <= len(p)
        found.append(item)
    return found


def inventory(events):
    items = {}
    for k, p in events:
        if k in (17, 35, 128):
            for row in records(p, 10 if k == 17 else 41 if k == 35 else 4):
                items[row["container"], row["slot"]] = row
        elif k == 130:
            items.pop((p[2], p[3]), None)
        elif k == 129:
            a, b = (p[2], p[3]), (p[4], p[5])
            left, right = items.pop(a, None), items.pop(b, None)
            for item, key in ((left, b), (right, a)):
                if item is not None:
                    item = dict(item)
                    item.update(container=key[0], slot=key[1])
                    items[key] = item
    return list(items.values())


def send(c, payload, reply=None, seconds=2.0):
    mark = len(c.received)
    c.game.send(payload)
    c.drain(seconds)
    frames = c.received[mark:]
    if reply is not None:
        matches = [p for k, p in frames if k == reply]
        if not matches:
            delayed = c.wait(reply, seconds=5)
            if delayed is not None:
                matches = [delayed]
        assert matches, ("missing reply", reply, [k for k, p in frames], c.errors[-5:])
        return matches[-1]
    return frames


def mall_catalog(c):
    p = send(c, struct.pack("<HI", 599, 0), 658, seconds=3)
    count = struct.unpack_from("<I", p, 8)[0]
    rows = []
    for at in range(12, len(p), 67):
        if at + 19 > len(p):
            break
        rows.append(
            {
                "id": struct.unpack_from("<I", p, at)[0],
                "quantity": struct.unpack_from("<I", p, at + 4)[0],
                "price": struct.unpack_from("<I", p, at + 15)[0],
            }
        )
    return rows, count


def buy(c, item_id, count=1):
    request = struct.pack("<HII", 600, item_id, count) + bytes(32)
    return send(c, request, 659, seconds=3)


def use_item(c, item):
    payload = struct.pack("<HBB", 45, item["container"], item["slot"])
    mark = len(c.received)
    c.game.send(payload)
    c.drain(3.0)
    return c.received[mark:]


def count_templates(inv, tids):
    return {tid: sum(1 for x in inv if x.get("template") == tid) for tid in tids}


def bag_used(c, container=1):
    return sum(1 for x in inventory(c.received) if x.get("container") == container)


def fill_bag_slots(c, leave_free=5, container=1):
    # Default bag is 64 slots; leave fewer free than the smallest gift needs.
    templates = [
        2201,
        80003,
        80201,
        80202,
        80203,
        21001,
        21002,
        21003,
        381,
        382,
        383,
        720,
        721,
        801,
        421,
        1500201,
        1500204,
        1500206,
        1500210,
        1500211,
        1800009,
        1800011,
        91102,
        90217,
        90218,
        90219,
        2800003,
        2800004,
        2800005,
        2800018,
        1800019,
        1800033,
        99920022,
        2000030,
        2000039,
        1500076,
        90504,
        90506,
        90500,
        91208,
        1500202,
        1500203,
        1500205,
        1500207,
        1500208,
        1500209,
        1800001,
        1800002,
        1800003,
        1800004,
        1800005,
        1800006,
        1800007,
        1800008,
        1800010,
        1800012,
        90220,
        90221,
        90222,
        2800006,
        2800007,
        2800008,
        2800009,
        2800010,
        90501,
        90502,
        90503,
        90505,
        91209,
        91210,
    ]
    # Bag capacity is 64; keep adding until free slots are low.
    for tid in templates:
        if bag_used(c, container) >= 64 - leave_free:
            break
        gm(c, f"additem {tid} 1")
        c.drain(0.2)
    c.drain(1.0)


def main():
    report = {
        "success": False,
        "gui_verified": False,
        "gifts": GIFT_IDS,
        "prices": GIFT_PRICES,
    }
    sha_path = Path(
        r"D:/1.05/1.05CQYH/CQYH/Server/Tools/MountGiftMall/deployment-20261201/after.sha256"
    )
    if sha_path.exists():
        raw = sha_path.read_bytes()
        report["gs_sha256"] = raw.decode("utf-16", errors="ignore").strip() or raw.decode(
            "utf-8", errors="ignore"
        ).strip()
    c = None
    original = secrets.token_hex
    secrets.token_hex = (
        lambda n: ("%06d" % secrets.randbelow(1000000)) if n == 3 else original(n)
    )
    try:
        c = Client("mg", class_id=6)
        report["role"] = c.role
        gm(c, "level 40")
        gm(c, "addmoney 3 5000")
        c.drain(1)

        rows, count = mall_catalog(c)
        gift_rows = [r for r in rows if r["id"] in GIFT_IDS]
        report["catalog_count"] = count
        report["catalog_gift_rows"] = gift_rows
        assert len(gift_rows) == 5, gift_rows
        by_id = {r["id"]: r for r in gift_rows}
        for gid, price in zip(GIFT_IDS, GIFT_PRICES):
            assert by_id[gid]["price"] == price, (gid, by_id[gid])

        before = balances(c)
        before_cnt = count_templates(inventory(c.received), [GIFT_IDS[0]])
        ack = buy(c, GIFT_IDS[0], 1)
        assert struct.unpack_from("<II", ack, 2)[0] == GIFT_IDS[0]
        after = balances(c)
        assert before.get(3, 0) - after.get(3, 0) == GIFT_PRICES[0], (before, after)
        after_cnt = count_templates(inventory(c.received), [GIFT_IDS[0]])
        assert after_cnt[GIFT_IDS[0]] == before_cnt[GIFT_IDS[0]] + 1
        report["buy_38"] = {
            "before_yuanbao": before.get(3),
            "after_yuanbao": after.get(3),
            "delivered": True,
        }

        gift_item = next(x for x in inventory(c.received) if x.get("template") == GIFT_IDS[0])
        fill_bag_slots(c, leave_free=5)
        used = bag_used(c, 1)
        use_item(c, gift_item)
        still = any(x.get("template") == GIFT_IDS[0] for x in inventory(c.received))
        report["bag_full_open"] = {
            "bag_used_before_open": used,
            "gift_still_present": still,
        }
        assert used >= 59, ("bag not full enough for negative test", used)
        assert still, "gift consumed despite insufficient bag space"

        # Fresh disposable role path for successful open: buy again on new character
        c.close()
        c = Client("m2", class_id=6)
        report["role_open"] = c.role
        gm(c, "level 40")
        gm(c, "addmoney 3 5000")
        c.drain(1)
        buy(c, GIFT_IDS[0], 1)
        gift_item = next(x for x in inventory(c.received) if x.get("template") == GIFT_IDS[0])
        before_mounts = count_templates(inventory(c.received), PACK0_ITEMS)
        use_item(c, gift_item)
        after_mounts = count_templates(inventory(c.received), PACK0_ITEMS)
        gift_left = any(x.get("template") == GIFT_IDS[0] for x in inventory(c.received))
        gained = {tid: after_mounts[tid] - before_mounts[tid] for tid in PACK0_ITEMS}
        report["open_38"] = {"gift_consumed": not gift_left, "sample_gains": gained}
        assert not gift_left, "gift not consumed after successful open"
        assert all(v >= 1 for v in gained.values()), gained

        before2 = balances(c)
        try:
            buy(c, GIFT_IDS[0], 1)
        except Exception as exc:
            report["rebuy_exception"] = str(exc)
        after2 = balances(c)
        rebuy_charged = after2.get(3, 0) < before2.get(3, 0)
        report["rebuy_38"] = {
            "yuanbao_unchanged": after2.get(3) == before2.get(3),
            "rebuy_charged": rebuy_charged,
        }
        assert not rebuy_charged, "second purchase of same gift should be blocked"

        before3 = balances(c)
        buy(c, GIFT_IDS[1], 1)
        after3 = balances(c)
        assert before3.get(3, 0) - after3.get(3, 0) == GIFT_PRICES[1]
        assert any(x.get("template") == GIFT_IDS[1] for x in inventory(c.received))
        report["buy_98_independent"] = True

        report["success"] = True
        report["errors"] = c.errors[-10:]
    except Exception as exc:
        report["error"] = str(exc)
        report["traceback"] = traceback.format_exc()
        if c is not None:
            report["errors"] = getattr(c, "errors", [])[-10:]
    finally:
        secrets.token_hex = original
        if c is not None:
            try:
                c.close()
            except Exception:
                pass
        OUT.write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding="utf-8")
        print(json.dumps(report, ensure_ascii=False, indent=2))


if __name__ == "__main__":
    main()
