#!/usr/bin/env python3
"""Проверява и рисува VT пул (.iop): чете бинарния файл обект по обект (ISO 11783-6),
проверява дължините, повторените номера и препратките, и рисува маските като PNG.

  python tools/preview_pool.py main/pool/object_pool_bg_6.iop [--demo] [--out docs/preview]

--demo попълва примерни стойности (гъстота, пропуски, цветове), за да се види екранът „в работа“.
Нужен е Pillow.
"""
import argparse
import struct
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gen_pool as G  # noqa: E402

PALETTE16 = [(0, 0, 0), (255, 255, 255), (0, 153, 0), (0, 153, 153), (153, 0, 0), (153, 0, 153), (153, 153, 0), (204, 204, 204),
             (153, 153, 153), (0, 0, 255), (0, 255, 0), (0, 255, 255), (255, 0, 0), (255, 0, 255), (255, 255, 0), (0, 0, 153)]


def colour(index):
    if index < 16:
        return PALETTE16[index]
    if index < 232:
        v = index - 16
        return (v // 36 * 51, (v // 6) % 6 * 51, v % 6 * 51)
    return (128, 128, 128)


def u16(b, o):
    return struct.unpack_from("<H", b, o)[0]


def parse(data):
    """Връща {id: обект}. Хвърля ValueError при неправилна структура."""
    objs = {}
    o = 0
    while o < len(data):
        oid, typ = u16(data, o), data[o + 2]
        d = {"id": oid, "type": typ}
        if typ == 0:
            d.update(bg=data[o + 3], mask=u16(data, o + 5))
            n, m, nl = data[o + 7], data[o + 8], data[o + 9]
            hdr = 10
        elif typ == 1:
            d.update(bg=data[o + 3], skm=u16(data, o + 4))
            n, m, hdr = data[o + 6], data[o + 7], 8
        elif typ == 2:
            d.update(bg=data[o + 3], skm=u16(data, o + 4))
            n, m, hdr = data[o + 8], data[o + 9], 10
        elif typ == 3:
            d.update(w=u16(data, o + 3), h=u16(data, o + 5), hidden=data[o + 7])
            n, m, hdr = data[o + 8], data[o + 9], 10
        elif typ == 4:
            k, m = data[o + 4], data[o + 5]
            d.update(bg=data[o + 3], keys=[u16(data, o + 6 + 2 * i) for i in range(k)])
            size = 6 + 2 * k + 2 * m
        elif typ == 5:
            d.update(bg=data[o + 3], code=data[o + 4])
            n, m, hdr = data[o + 5], data[o + 6], 7
        elif typ == 7:
            d.update(bg=data[o + 3], w=u16(data, o + 4), font=u16(data, o + 6), value=data[o + 10])
            size = 13 + 2 * data[o + 12]
        elif typ == 9:
            d.update(w=u16(data, o + 3), h=u16(data, o + 5), bg=data[o + 7], font=u16(data, o + 8),
                     value=struct.unpack_from("<I", data, o + 13)[0], offset=struct.unpack_from("<i", data, o + 25)[0],
                     scale=struct.unpack_from("<f", data, o + 29)[0], dec=data[o + 33], just=data[o + 35])
            size = 38 + 2 * data[o + 37]
        elif typ == 11:
            length = u16(data, o + 14)
            d.update(w=u16(data, o + 3), h=u16(data, o + 5), bg=data[o + 7], font=u16(data, o + 8), transparent=data[o + 10] & 1,
                     just=data[o + 13], raw=bytes(data[o + 16:o + 16 + length]))
            size = 17 + length + 2 * data[o + 16 + length]
        elif typ == 12:
            d.update(w=u16(data, o + 3), h=u16(data, o + 5), bg=data[o + 7], font=u16(data, o + 8), transparent=data[o + 10] & 1,
                     value=struct.unpack_from("<I", data, o + 13)[0], offset=struct.unpack_from("<i", data, o + 17)[0],
                     scale=struct.unpack_from("<f", data, o + 21)[0], dec=data[o + 25], just=data[o + 27])
            size = 29 + 2 * data[o + 28]
        elif typ == 13:
            d.update(line=u16(data, o + 3), w=u16(data, o + 5), h=u16(data, o + 7))
            size = 11 + 2 * data[o + 10]
        elif typ == 14:
            d.update(line=u16(data, o + 3), w=u16(data, o + 5), h=u16(data, o + 7), fill=u16(data, o + 10))
            size = 13 + 2 * data[o + 12]
        elif typ == 18:
            d.update(w=u16(data, o + 3), h=u16(data, o + 5), colour=data[o + 7], tcolour=data[o + 8], options=data[o + 9],
                     vmin=u16(data, o + 11), vmax=u16(data, o + 13), value=u16(data, o + 17), target=u16(data, o + 21))
            size = 24 + 2 * data[o + 23]
        elif typ == 23:
            d.update(colour=data[o + 3], size=data[o + 4], ftype=data[o + 5])
            size = 8 + 2 * data[o + 7]
        elif typ == 24:
            d.update(colour=data[o + 3], width=data[o + 4])
            size = 8 + 2 * data[o + 7]
        elif typ == 25:
            d.update(colour=data[o + 4])
            size = 8 + 2 * data[o + 7]
        else:
            raise ValueError(f"обект {oid}: непознат тип {typ} при отместване {o}")
        if typ in (0, 1, 2, 3, 5):
            d["children"] = [(u16(data, o + hdr + 6 * i), struct.unpack_from("<h", data, o + hdr + 6 * i + 2)[0],
                              struct.unpack_from("<h", data, o + hdr + 6 * i + 4)[0]) for i in range(n)]
            size = hdr + 6 * n + 2 * m + (2 * nl if typ == 0 else 0)
        if oid in objs:
            raise ValueError(f"повторен номер {oid}")
        if o + size > len(data):
            raise ValueError(f"обект {oid}: излиза извън файла")
        objs[oid] = d
        o += size
    return objs


def validate(objs):
    errors = []
    for oid, d in objs.items():
        refs = [c for c, _, _ in d.get("children", [])]
        refs += d.get("keys", [])
        for k in ("skm", "mask", "font", "line", "fill"):
            if k in d and d[k] != 0xFFFF:
                refs.append(d[k])
        for r in refs:
            if r not in objs:
                errors.append(f"{oid}: липсва обект {r}")
        if d["type"] == 3:
            for c, x, y in d["children"]:
                cw, ch = size_of(objs, c)
                if x < 0 or y < 0 or x + cw > d["w"] or y + ch > d["h"]:
                    errors.append(f"контейнер {oid}: обект {c} ({x},{y} {cw}x{ch}) излиза от {d['w']}x{d['h']}")
        if d["type"] in (1, 2):
            for c, x, y in d["children"]:
                cw, ch = size_of(objs, c)
                if x < 0 or y < 0 or x + cw > G.MASK_PX or y + ch > G.MASK_PX:
                    errors.append(f"маска {oid}: обект {c} ({x},{y} {cw}x{ch}) излиза от маската")
    return errors


def size_of(objs, oid):
    d = objs[oid]
    if d["type"] == 7:
        return d["w"], d["w"]
    return d.get("w", 0), d.get("h", 0)


_fonts = {}


def font(px_h):
    if px_h not in _fonts:
        for name in ("consola.ttf", "cour.ttf", "DejaVuSansMono.ttf"):
            try:
                _fonts[px_h] = ImageFont.truetype(name, int(px_h * 1.05))
                break
            except OSError:
                continue
        else:
            _fonts[px_h] = ImageFont.load_default()
    return _fonts[px_h]


def render(objs, mask_id, enc, scale=2, overrides=None):
    overrides = overrides or {}
    keys_w = G.KEY_PX
    img = Image.new("RGB", ((G.MASK_PX + keys_w + 8) * scale, G.MASK_PX * scale), (40, 40, 40))
    dr = ImageDraw.Draw(img)
    mask = objs[mask_id]
    dr.rectangle([0, 0, G.MASK_PX * scale - 1, G.MASK_PX * scale - 1], fill=colour(mask["bg"]))

    def text_in(x, y, w, h, s, font_id, just):
        f = objs[font_id]
        fw, fh = G.FONT_PX[f["size"]]
        tf = font(fh * scale)
        tw = dr.textlength(s, font=tf)
        tx = x if just % 4 == 0 else (x + (w * scale - tw) / 2 if just % 4 == 1 else x + w * scale - tw)
        dr.text((tx, y), s, font=tf, fill=colour(f["colour"]))

    def draw(oid, x, y):
        d = dict(objs[oid])
        d.update(overrides.get(oid, {}))
        t = d["type"]
        X, Y = x * scale, y * scale
        if t == 3:
            if d.get("hidden"):
                return
            for c, cx, cy in d["children"]:
                draw(c, x + cx, y + cy)
        elif t == 5:
            dr.rectangle([X, Y, X + G.KEY_PX * scale - 1, Y + G.KEY_PX * scale - 1], fill=colour(d["bg"]), outline=(90, 90, 90))
            for c, cx, cy in d["children"]:
                draw(c, x + cx, y + cy)
        elif t == 11:
            if not d["transparent"]:
                dr.rectangle([X, Y, X + d["w"] * scale - 1, Y + d["h"] * scale - 1], fill=colour(d["bg"]))
            s = d["raw"].decode(enc, errors="replace").rstrip() if "text" not in d else d["text"]
            text_in(X, Y, d["w"], d["h"], s, d["font"], d["just"])
        elif t in (12, 9):
            if t == 9:
                dr.rectangle([X, Y, X + d["w"] * scale - 1, Y + d["h"] * scale - 1], fill=colour(d["bg"]), outline=(0, 0, 0))
            v = (d["value"] + d["offset"]) * d["scale"]
            s = f"{v:.{d['dec']}f}"
            text_in(X + 2 * scale, Y, d["w"] - 4, d["h"], s, d["font"], d["just"])
        elif t == 7:
            dr.rectangle([X, Y, X + d["w"] * scale - 1, Y + d["w"] * scale - 1], fill=colour(d["bg"]), outline=(0, 0, 0))
            if d["value"]:
                dr.line([X + 4 * scale, Y + d["w"] * scale // 2, X + d["w"] * scale // 2, Y + d["w"] * scale - 5 * scale,
                         X + d["w"] * scale - 4 * scale, Y + 4 * scale], fill=(0, 0, 0), width=3 * scale)
        elif t == 13:
            la = objs[d["line"]]
            dr.line([X, Y, X + d["w"] * scale, Y], fill=colour(la["colour"]), width=max(1, scale))
        elif t == 18:
            w, h = d["w"] * scale, d["h"] * scale
            frac = 0 if d["vmax"] == d["vmin"] else max(0.0, min(1.0, (d["value"] - d["vmin"]) / (d["vmax"] - d["vmin"])))
            if int(frac * h) > 0:
                dr.rectangle([X, Y + h - int(frac * h), X + w - 1, Y + h - 1], fill=colour(d["colour"]))
            if d["options"] & 0x01:
                dr.rectangle([X, Y, X + w - 1, Y + h - 1], outline=colour(d["colour"]), width=max(1, scale))
            if d["options"] & 0x02:
                ft = (d["target"] - d["vmin"]) / max(1, d["vmax"] - d["vmin"])
                ty = Y + h - int(ft * h)
                dr.line([X - 2 * scale, ty, X + w + 2 * scale, ty], fill=colour(d["tcolour"]), width=2 * scale)

    for c, cx, cy in mask["children"]:
        draw(c, cx, cy)
    skm = objs.get(mask.get("skm"))
    if skm:
        for i, k in enumerate(skm["keys"]):
            draw(k, G.MASK_PX + 8, i * (G.KEY_PX + 4))
    return img


def demo_overrides(objs, rows, lang):
    """Примерни стойности: ред 3 – пропуски (червен), ред 5 – без семе, ред 4 – дублажи, ред 6 – рядко."""
    import random
    random.seed(3)
    bg = lang == "bg"
    o = {}

    def s(name_or_id, text_):
        oid = G.IDS[name_or_id] if isinstance(name_or_id, str) else name_or_id
        o[oid] = {"text": text_}

    s("STR_SPEED", "8.4 км/ч GBSD" if bg else "8.4 km/h GBSD")
    s("STR_STATUS", "TC: ДА  РАБОТИ" if bg else "TC: OK  WORKING")
    s("STR_VACUUM", "Вак. 4.5 kPa" if bg else "Vac. 4.5 kPa")
    s("STR_MESSAGE", "")
    target = 7000
    pops = []
    for i in range(rows):
        pop, skip, dbl, col = target + random.randint(-250, 250), random.randint(5, 18), random.randint(5, 15), G.COLOUR_OK
        if i == 2:
            pop, skip, col = 6380, 82, G.COLOUR_ALARM
        if i == 3:
            pop, dbl = 7420, 61
        if i == 4:
            pop, col = 2100, G.COLOUR_ALARM
        if i == 5 % rows and rows > 5:
            pop, col = 5900, G.COLOUR_WARN
        pops.append(pop)
        o[G.ROW_BASES["BAR"] + i] = {"value": pop, "colour": col}
        o[G.ROW_BASES["POP"] + i] = {"value": pop}
        o[G.ROW_BASES["SKIP"] + i] = {"value": skip}
        o[G.ROW_BASES["DBL"] + i] = {"value": dbl}
        for k, v in (("TPOP", pop), ("TPLANTS", pop * 95 // 100), ("TSKIP", skip), ("TDBL", dbl), ("TSING", 1000 - skip - dbl), ("TFILL", 985)):
            o[G.ROW_BASES[k] + i] = {"value": v}
        status = ("ПРОПУСКИ" if bg else "SKIPS") if i == 2 else ("БЕЗ СЕМЕ" if bg else "NO SEED") if i == 4 else ("РЯДКО" if bg else "LOW") if i == 5 else "OK"
        s(G.ROW_BASES["TSTAT"] + i, status)
    for name, v in (("NUM_AVG_POP", sum(pops) // rows), ("NUM_AVG_PLANTS", sum(pops) // rows * 95 // 100), ("NUM_AVG_SKIP", 24),
                    ("NUM_AVG_DOUBLE", 18), ("NUM_AVG_SING", 958), ("NUM_TARGET", target), ("NUM_SPACING", 204), ("NUM_AREA", 125),
                    ("NUM_SEEDS", 87542)):
        o[G.IDS[name]] = {"value": v}
    s("STR_TABLE_TITLE", "РЕДОВЕ 1-12" if bg else "ROWS 1-12")
    s("STR_ALARM1", "РЕД 3: ПРОПУСКИ 8/100" if bg else "ROW 3: SKIPS 8/100")
    s("STR_ALARM2", "РЕД 5: НЯМА СЕМЕ" if bg else "ROW 5: NO SEED")
    s("STR_ALARM3", "")
    return o


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("pool")
    ap.add_argument("--demo", action="store_true")
    ap.add_argument("--out", default=None)
    args = ap.parse_args()
    path = Path(args.pool)
    data = path.read_bytes()
    objs = parse(data)
    errors = validate(objs)
    lang = "bg" if "_bg_" in path.name else "en"
    rows = int(path.stem.rsplit("_", 1)[1])
    enc = "iso8859_5" if lang == "bg" else "latin-1"
    G.main.__globals__["IDS"]  # гарантира, че модулът е зареден
    params = G.read_param_defs()
    for i, name in enumerate(params):
        G.IDS.setdefault("IN_" + name, 6001 + i)
    print(f"{path.name}: {len(objs)} обекта, {len(data)} B, грешки: {len(errors)}")
    for e in errors[:30]:
        print("  ", e)
    out = Path(args.out) if args.out else path.parent.parent.parent / "docs" / "preview"
    out.mkdir(parents=True, exist_ok=True)
    overrides = demo_overrides(objs, rows, lang) if args.demo else {}
    suffix = "_demo" if args.demo else ""
    for name in ("MASK_MAIN", "MASK_TABLE", "MASK_SETTINGS", "MASK_SETTINGS2", "MASK_ALARM"):
        img = render(objs, G.IDS[name], enc, overrides=overrides)
        img.save(out / f"{path.stem}_{name.lower()}{suffix}.png")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
