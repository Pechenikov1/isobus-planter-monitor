#!/usr/bin/env python3
"""Генерира ISOBUS VT object pool (ISO 11783-6, VT версия 3) за монитора на редовата сеялка.

Изход (в main/pool/ и main/):
  object_pool_<bg|en>_<N>.iop  – пул за N реда (N = 6, 8, 12, 16, 24); при RowCount между тях се взема
                                 следващият по-голям вариант, а излишните колони се скриват
  pool_table.hpp               – таблица на вградените пулове за C++
  vt_ids.hpp                   – номерата на обектите и дължините на текстовете за C++

Маска 480x480 px, софтуерни бутони 80x80 px – AgIsoStack++ мащабира към терминала.
Стартиране от папката firmware:  python tools/gen_pool.py
"""
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PARAMS_HPP = ROOT / "main" / "logic" / "params.hpp"
POOL_DIR = ROOT / "main" / "pool"

MASK_PX = 480
KEY_PX = 80
VARIANTS = [6, 8, 12, 16, 24]
LANGS = ["bg", "en"]
DETAIL_ROWS_MAX = 12  # до толкова реда на основния екран има и пропуски/дублажи под стълбчето
TABLE_ROWS_PER_PAGE = 12

# ---------------------------------------------------------------- палитра (стандартна VT)
BLACK, WHITE, GREEN, TEAL, MAROON, PURPLE, OLIVE, SILVER, GREY, BLUE, LIME, CYAN, RED, MAGENTA, YELLOW, NAVY = range(16)
COLOUR_OK, COLOUR_WARN, COLOUR_ALARM, COLOUR_OFF = LIME, YELLOW, RED, GREY

# ---------------------------------------------------------------- шрифтове
F6x8, F8x8, F8x12, F12x16, F16x16, F16x24, F24x32 = 0, 1, 2, 3, 4, 5, 6
FONT_PX = {F6x8: (6, 8), F8x8: (8, 8), F8x12: (8, 12), F12x16: (12, 16), F16x16: (16, 16), F16x24: (16, 24), F24x32: (24, 32)}

# ---------------------------------------------------------------- типове обекти
T_WORKING_SET, T_DATA_MASK, T_ALARM_MASK, T_CONTAINER, T_SOFT_KEY_MASK, T_KEY = 0, 1, 2, 3, 4, 5
T_INPUT_BOOLEAN, T_INPUT_NUMBER, T_OUTPUT_STRING, T_OUTPUT_NUMBER = 7, 9, 11, 12
T_OUTPUT_LINE, T_OUTPUT_RECTANGLE = 13, 14
T_LINEAR_BAR_GRAPH = 18
T_FONT_ATTRIBUTES, T_LINE_ATTRIBUTES, T_FILL_ATTRIBUTES = 23, 24, 25
NULL_ID = 0xFFFF
ALARM_PRIORITY_HIGH = 0
ACOUSTIC_HIGHEST = 0

# Опции на стълбчето: рамка, линия на нормата, расте нагоре (вертикално)
BAR_OPTIONS = 0x01 | 0x02 | 0x20
BAR_HEIGHT = 180

# ---------------------------------------------------------------- номера на обектите (еднакви във всички варианти)
IDS = {}


def oid(name, value):
    IDS[name] = value
    return value


WORKING_SET = oid("WORKING_SET", 0)
MASK_MAIN = oid("MASK_MAIN", 1000)
MASK_TABLE = oid("MASK_TABLE", 1010)
MASK_TABLE2 = oid("MASK_TABLE2", 1011)
MASK_SETTINGS = oid("MASK_SETTINGS", 1100)
MASK_SETTINGS2 = oid("MASK_SETTINGS2", 1101)
MASK_ALARM = oid("MASK_ALARM", 1200)
SKM_MAIN = oid("SKM_MAIN", 2000)
SKM_TABLE = oid("SKM_TABLE", 2050)
SKM_SETTINGS = oid("SKM_SETTINGS", 2100)
SKM_SETTINGS2 = oid("SKM_SETTINGS2", 2150)
SKM_ALARM = oid("SKM_ALARM", 2200)
for name, num in [("KEY_TABLE", 2001), ("KEY_RESET", 2002), ("KEY_SETTINGS", 2003), ("KEY_BACK", 2101), ("KEY_PAGE2", 2102),
                  ("KEY_PAGE1", 2151), ("KEY_TABLE_PAGE", 2051), ("KEY_ACK", 2201)]:
    oid(name, num)

FONT_BIG = oid("FONT_BIG", 3001)  # 16x24 бял
FONT_MED = oid("FONT_MED", 3002)  # 12x16 бял
FONT_SMALL = oid("FONT_SMALL", 3003)  # 8x12 бял
FONT_TINY = oid("FONT_TINY", 3004)  # 6x8 бял
FONT_KEY = oid("FONT_KEY", 3005)  # 8x12 бял
FONT_INPUT = oid("FONT_INPUT", 3006)  # 12x16 черен
FONT_TITLE = oid("FONT_TITLE", 3007)  # 16x24 жълт
FONT_MED_YELLOW = oid("FONT_MED_YELLOW", 3008)  # 12x16 жълт
FONT_SMALL_GREY = oid("FONT_SMALL_GREY", 3009)  # 8x12 сребрист (етикети)
LINE_GREY = oid("LINE_GREY", 3101)

DYN_STRINGS = [  # (име, номер, дължина в знаци)
    ("STR_SPEED", 4001, 15),
    ("STR_STATUS", 4002, 22),
    ("STR_VACUUM", 4003, 14),
    ("STR_MESSAGE", 4004, 38),
    ("STR_ALARM1", 4011, 26),
    ("STR_ALARM2", 4012, 26),
    ("STR_ALARM3", 4013, 26),
    ("STR_TABLE_TITLE", 4020, 30),
]
for _name, _num, _ in DYN_STRINGS:
    oid(_name, _num)
DYN_LEN = {n: l for n, _, l in DYN_STRINGS}
ROW_STATUS_LEN = 8

# Обобщени числа на основния екран
for name, num in [("NUM_AVG_POP", 5001), ("NUM_AVG_PLANTS", 5002), ("NUM_AVG_SKIP", 5003), ("NUM_AVG_DOUBLE", 5004),
                  ("NUM_AVG_SING", 5005), ("NUM_TARGET", 5006), ("NUM_SPACING", 5007), ("NUM_AREA", 5008), ("NUM_SEEDS", 5009)]:
    oid(name, num)

# Обекти на ред i (i = 0..23): база + i
ROW_BASES = {  # 10000 + 100 * вид + ред
    "COL": 10000,
    "BAR": 10100,
    "POP": 10200,
    "SKIP": 10300,
    "DBL": 10400,
    "TROW": 10500,
    "TPOP": 10600,
    "TPLANTS": 10700,
    "TSKIP": 10800,
    "TDBL": 10900,
    "TSING": 11000,
    "TFILL": 11100,
    "TSTAT": 11200,
}
MAX_ROWS = 24


# ---------------------------------------------------------------- параметри (от params.hpp)
def read_param_defs():
    text = PARAMS_HPP.read_text(encoding="utf-8")
    enum_body = re.search(r"enum class ParamId[^{]*\{(.*?)\};", text, re.S).group(1)
    names = [n for n in re.findall(r"^\s*(\w+)(?:\s*=\s*0)?,", enum_body, re.M) if n != "Count"]
    defs_body = re.search(r"PARAM_DEFS = \{ \{(.*?)\} \};", text, re.S).group(1)
    defs = re.findall(r"\{\s*\"(\w+)\",\s*(-?\d+),\s*(-?\d+),\s*(-?\d+)\s*\}", defs_body)
    if len(names) != len(defs):
        sys.exit("params.hpp: броят на ParamId и PARAM_DEFS се различава")
    return {n: {"key": d[0], "def": int(d[1]), "min": int(d[2]), "max": int(d[3])} for n, d in zip(names, defs)}


# (ParamId, етикет БГ, етикет EN, единица БГ, EN, мащаб, десетични); мащаб None = отметка
SETTINGS_PAGE1 = [
    ("RowCount", "Брой редове *", "Number of rows *", "", "", 1.0, 0),
    ("RowSpacingMm", "Междуредие *", "Row spacing *", "cm", "cm", 0.1, 0),
    ("TargetPerDa", "Сеитбена норма", "Target rate", "бр/дка", "/daa", 1.0, 0),
    ("GerminationPct", "Полска кълняемост", "Field emergence", "%", "%", 1.0, 0),
    ("DiscHoles", "Отвори на диска", "Disc holes", "", "", 1.0, 0),
    ("ShaftPulsesPerDiscRev10", "Имп. вал/об. диск", "Shaft pulses/disc", "", "", 0.1, 1),
    ("OffsetXMm", "Отместване X *", "Offset X *", "m", "m", 0.001, 2),
    ("SpeedSource", "Скорост 0-4", "Speed source 0-4", "", "", 1.0, 0),
    ("Language", "Език 0=БГ 1=EN *", "Lang 0=BG 1=EN *", "", "", 1.0, 0),
    ("SimMode", "Симулация", "Simulation", "", "", None, 0),
]
SETTINGS_PAGE2 = [
    ("SkipAlarmCount", "Аларма пропуски X", "Skip alarm X", "бр", "pcs", 1.0, 0),
    ("SkipLimitPct", "Пропуск над", "Skip above", "%", "%", 1.0, 0),
    ("DoubleLimitPct", "Дублаж под", "Double below", "%", "%", 1.0, 0),
    ("AlarmWindowSeeds", "...в последните", "...in last", "сем.", "seeds", 1.0, 0),
    ("PopTolPct", "Допуск гъстота", "Rate tolerance", "%", "%", 1.0, 0),
    ("BlockedMs", "Няма семе след", "No seed after", "s", "s", 0.001, 1),
    ("MinSpeedKmh10", "Следене над", "Monitor above", "км/ч", "km/h", 0.1, 1),
    ("MinGapUs", "Филтър импулси", "Pulse filter", "ms", "ms", 0.001, 1),
    ("SensorActiveHigh", "Сензор PNP (скок)", "Sensor active high", "", "", None, 0),
    ("VacuumMinPa", "Мин. вакуум (0=изкл)", "Min vacuum (0=off)", "kPa", "kPa", 0.001, 1),
    ("VacuumFullScalePa", "Вакуум при 4.5 V", "Vacuum at 4.5 V", "kPa", "kPa", 0.001, 1),
]

TEXT = {
    "bg": {
        "ws": "СЕИТБА", "title": "МОНИТОР СЕИТБА", "row": "Ред", "pop_unit": "бр/дка", "k_unit": "x1000",
        "skip_short": "Пр%", "dbl_short": "Дб%",
        "avg_pop": "Гъстота:", "plants": "Растения:", "skip": "Пропуски:", "double": "Дублажи:", "sing": "Единични:",
        "target": "Норма:", "spacing": "Разстояние:", "area": "Площ:", "seeds": "Семена:", "cm": "cm", "da": "дка", "pct": "%",
        "speed_none": "--- км/ч", "settings1": "НАСТРОЙКИ 1/2", "settings2": "НАСТРОЙКИ 2/2", "restart": "* важи след рестарт",
        "alarm_title": "АЛАРМА", "alarm_hint": "Натиснете ПОТВЪРДИ",
        "table_cols": ["Ред", "бр/дка", "Раст.", "Проп%", "Дубл%", "Ед.%", "Вал%", "Статус"],
        "keys": {"KEY_TABLE": ["ТАБЛИЦА"], "KEY_RESET": ["НУЛИРАЙ", "БРОЯЧ"], "KEY_SETTINGS": ["НАСТРОЙ-", "КИ"],
                 "KEY_BACK": ["НАЗАД"], "KEY_PAGE2": ["СТР. 2", ">>"], "KEY_PAGE1": ["<<", "СТР. 1"],
                 "KEY_TABLE_PAGE": ["РЕДОВЕ", "13-24"], "KEY_ACK": ["ПОТВЪР-", "ДИ"]},
    },
    "en": {
        "ws": "PLANTER", "title": "PLANTER MONITOR", "row": "Row", "pop_unit": "/daa", "k_unit": "x1000",
        "skip_short": "Sk%", "dbl_short": "Db%",
        "avg_pop": "Population:", "plants": "Plants:", "skip": "Skips:", "double": "Doubles:", "sing": "Singulation:",
        "target": "Target:", "spacing": "Spacing:", "area": "Area:", "seeds": "Seeds:", "cm": "cm", "da": "daa", "pct": "%",
        "speed_none": "--- km/h", "settings1": "SETTINGS 1/2", "settings2": "SETTINGS 2/2", "restart": "* applies after restart",
        "alarm_title": "ALARM", "alarm_hint": "Press ACK",
        "table_cols": ["Row", "/daa", "Plants", "Skip%", "Dbl%", "Sing%", "Shft%", "Status"],
        "keys": {"KEY_TABLE": ["TABLE"], "KEY_RESET": ["RESET", "COUNTER"], "KEY_SETTINGS": ["SETUP"],
                 "KEY_BACK": ["BACK"], "KEY_PAGE2": ["PAGE 2", ">>"], "KEY_PAGE1": ["<<", "PAGE 1"],
                 "KEY_TABLE_PAGE": ["ROWS", "13-24"], "KEY_ACK": ["ACK"]},
    },
}


# ---------------------------------------------------------------- кодиране
def u8(v):
    return struct.pack("<B", v)


def u16(v):
    return struct.pack("<H", v)


def i16(v):
    return struct.pack("<h", v)


def u32(v):
    return struct.pack("<I", v & 0xFFFFFFFF)


def i32(v):
    return struct.pack("<i", v)


def f32(v):
    return struct.pack("<f", v)


def children6(children):
    return b"".join(u16(c) + i16(x) + i16(y) for c, x, y in children)


class Pool:
    def __init__(self, lang):
        self.lang = lang
        self.encoding = "iso8859_5" if lang == "bg" else "latin-1"
        self.font_type = 5 if lang == "bg" else 0  # 5 = ISO 8859-5, 0 = ISO 8859-1
        self.objects = {}
        self.auto_id = 7000
        self.font_px = {}

    def new_id(self):
        self.auto_id += 1
        return self.auto_id

    def add(self, object_id, data):
        if object_id in self.objects:
            raise ValueError(f"повторен номер на обект {object_id}")
        self.objects[object_id] = data
        return object_id

    def enc(self, text):
        return text.encode(self.encoding)

    def working_set(self, object_id, bg, active_mask, children, languages):
        data = u16(object_id) + u8(T_WORKING_SET) + u8(bg) + u8(1) + u16(active_mask) + u8(len(children)) + u8(0) + u8(len(languages))
        data += children6(children) + b"".join(l.encode("ascii") for l in languages)
        return self.add(object_id, data)

    def data_mask(self, object_id, bg, skm, children):
        return self.add(object_id, u16(object_id) + u8(T_DATA_MASK) + u8(bg) + u16(skm) + u8(len(children)) + u8(0) + children6(children))

    def alarm_mask(self, object_id, bg, skm, priority, acoustic, children):
        data = u16(object_id) + u8(T_ALARM_MASK) + u8(bg) + u16(skm) + u8(priority) + u8(acoustic) + u8(len(children)) + u8(0)
        return self.add(object_id, data + children6(children))

    def soft_key_mask(self, object_id, bg, keys):
        return self.add(object_id, u16(object_id) + u8(T_SOFT_KEY_MASK) + u8(bg) + u8(len(keys)) + u8(0) + b"".join(u16(k) for k in keys))

    def key(self, object_id, bg, key_code, children):
        return self.add(object_id, u16(object_id) + u8(T_KEY) + u8(bg) + u8(key_code) + u8(len(children)) + u8(0) + children6(children))

    def container(self, object_id, width, height, children, hidden=False):
        data = u16(object_id) + u8(T_CONTAINER) + u16(width) + u16(height) + u8(1 if hidden else 0) + u8(len(children)) + u8(0)
        return self.add(object_id, data + children6(children))

    def line_attributes(self, object_id, colour, width=1):
        return self.add(object_id, u16(object_id) + u8(T_LINE_ATTRIBUTES) + u8(colour) + u8(width) + u16(0xFFFF) + u8(0))

    def line(self, width, height, line_attr):
        oid_ = self.new_id()
        return self.add(oid_, u16(oid_) + u8(T_OUTPUT_LINE) + u16(line_attr) + u16(width) + u16(height) + u8(0) + u8(0))

    def font(self, object_id, colour, size):
        self.font_px[object_id] = FONT_PX[size]
        return self.add(object_id, u16(object_id) + u8(T_FONT_ATTRIBUTES) + u8(colour) + u8(size) + u8(self.font_type) + u8(0) + u8(0))

    def string(self, object_id, width, height, bg, font_id, text, length=None, transparent=True, justification=0):
        raw = self.enc(text)
        length = len(raw) if length is None else length
        if len(raw) > length:
            raise ValueError(f"текстът '{text}' е по-дълъг от {length}")
        raw += b" " * (length - len(raw))
        data = (u16(object_id) + u8(T_OUTPUT_STRING) + u16(width) + u16(height) + u8(bg) + u16(font_id) + u8(0x01 if transparent else 0) +
                u16(NULL_ID) + u8(justification) + u16(length) + raw + u8(0))
        return self.add(object_id, data)

    def label(self, text, font_id, width=None, justification=0):
        fw, fh = self.font_px[font_id]
        width = width or max(fw, len(self.enc(text)) * fw)
        return self.string(self.new_id(), width, fh, BLACK, font_id, text, justification=justification)

    def output_number(self, object_id, width, height, font_id, value=0, scale=1.0, decimals=0, justification=2, bg=BLACK, transparent=True):
        data = (u16(object_id) + u8(T_OUTPUT_NUMBER) + u16(width) + u16(height) + u8(bg) + u16(font_id) + u8(0x01 if transparent else 0) +
                u16(NULL_ID) + u32(value) + i32(0) + f32(scale) + u8(decimals) + u8(0) + u8(justification) + u8(0))
        return self.add(object_id, data)

    def input_number(self, object_id, width, height, font_id, value, vmin, vmax, offset, scale, decimals):
        data = (u16(object_id) + u8(T_INPUT_NUMBER) + u16(width) + u16(height) + u8(WHITE) + u16(font_id) + u8(0) + u16(NULL_ID) +
                u32(value) + u32(vmin) + u32(vmax) + i32(offset) + f32(scale) + u8(decimals) + u8(0) + u8(2) + u8(0x01) + u8(0))
        return self.add(object_id, data)

    def input_boolean(self, object_id, width, font_id, value):
        data = u16(object_id) + u8(T_INPUT_BOOLEAN) + u8(WHITE) + u16(width) + u16(font_id) + u16(NULL_ID) + u8(1 if value else 0) + u8(1) + u8(0)
        return self.add(object_id, data)

    def bar_graph(self, object_id, width, height, colour, target_colour, vmin, vmax, value, target):
        data = (u16(object_id) + u8(T_LINEAR_BAR_GRAPH) + u16(width) + u16(height) + u8(colour) + u8(target_colour) + u8(BAR_OPTIONS) + u8(0) +
                u16(vmin) + u16(vmax) + u16(NULL_ID) + u16(value) + u16(NULL_ID) + u16(target) + u8(0))
        return self.add(object_id, data)

    def binary(self):
        return b"".join(self.objects[i] for i in sorted(self.objects))


def row_id(kind, i):
    return ROW_BASES[kind] + i


def bar_max(target):
    return min(65000, int(round(target * 1.5)))


# ---------------------------------------------------------------- екрани
def build_keys(p, t):
    def make_key(name, code):
        lines = t["keys"][name]
        y0 = (KEY_PX - len(lines) * 14) // 2
        kids = [(p.string(p.new_id(), KEY_PX, 12, BLACK, FONT_KEY, line, justification=1), 0, y0 + i * 14) for i, line in enumerate(lines)]
        p.key(IDS[name], GREY, code, kids)

    for code, name in enumerate(["KEY_TABLE", "KEY_RESET", "KEY_SETTINGS", "KEY_BACK", "KEY_PAGE2", "KEY_PAGE1", "KEY_TABLE_PAGE", "KEY_ACK"], 1):
        make_key(name, code)
    p.soft_key_mask(SKM_MAIN, BLACK, [IDS["KEY_TABLE"], IDS["KEY_RESET"], IDS["KEY_SETTINGS"]])
    p.soft_key_mask(SKM_SETTINGS, BLACK, [IDS["KEY_BACK"], IDS["KEY_PAGE2"]])
    p.soft_key_mask(SKM_SETTINGS2, BLACK, [IDS["KEY_BACK"], IDS["KEY_PAGE1"]])
    p.soft_key_mask(SKM_ALARM, BLACK, [IDS["KEY_ACK"]])


def build_main(p, t, rows, target):
    """Основен екран: стълбче за гъстотата на всеки ред, под него числата, отдолу – обобщение."""
    kids = [
        (p.label(t["title"], FONT_TITLE), 6, 4),
        (p.string(IDS["STR_SPEED"], DYN_LEN["STR_SPEED"] * 12, 16, BLACK, FONT_MED, t["speed_none"], DYN_LEN["STR_SPEED"], justification=2),
         MASK_PX - DYN_LEN["STR_SPEED"] * 12 - 6, 8),
        (p.string(IDS["STR_STATUS"], DYN_LEN["STR_STATUS"] * 12, 16, BLACK, FONT_MED_YELLOW, "", DYN_LEN["STR_STATUS"]), 6, 34),
        (p.string(IDS["STR_VACUUM"], DYN_LEN["STR_VACUUM"] * 12, 16, BLACK, FONT_MED, "", DYN_LEN["STR_VACUUM"], justification=2),
         MASK_PX - DYN_LEN["STR_VACUUM"] * 12 - 6, 34),
    ]

    margin = 44  # лява колона с етикетите
    col_w = (MASK_PX - margin - 4) // rows
    detail = rows <= DETAIL_ROWS_MAX
    if col_w >= 48:
        num_font, row_font = FONT_MED, FONT_MED
    elif col_w >= 32:
        num_font, row_font = FONT_SMALL, FONT_SMALL
    else:
        num_font, row_font = FONT_TINY, FONT_SMALL if col_w >= 16 else FONT_TINY
    pop_in_thousands = col_w < 26  # тясна колона: гъстота в хиляди, напр. 7.1
    nfw, nfh = p.font_px[num_font]
    rfw, rfh = p.font_px[row_font]

    y_row = 60
    y_bar = y_row + rfh + 4
    y_pop = y_bar + BAR_HEIGHT + 4
    y_skip = y_pop + nfh + 4
    y_dbl = y_skip + nfh + 2
    col_h = (y_dbl + nfh if detail else y_pop + nfh) - y_row

    # етикети вляво
    kids.append((p.label(t["row"], FONT_SMALL_GREY), 2, y_row + 2))
    kids.append((p.label(t["k_unit"] if pop_in_thousands else t["pop_unit"], FONT_TINY), 2, y_pop + 2))
    if detail:
        kids.append((p.label(t["skip_short"], FONT_SMALL_GREY), 2, y_skip))
        kids.append((p.label(t["dbl_short"], FONT_SMALL_GREY), 2, y_dbl))

    bar_w = max(6, int(col_w * 0.62))
    for i in range(rows):
        ck = []
        ck.append((p.string(p.new_id(), col_w, rfh, BLACK, row_font, str(i + 1), justification=1), 0, 0))
        p.bar_graph(row_id("BAR", i), bar_w, BAR_HEIGHT, COLOUR_OK, WHITE, 0, bar_max(target), 0, target)
        ck.append((row_id("BAR", i), (col_w - bar_w) // 2, y_bar - y_row))
        if pop_in_thousands:
            p.output_number(row_id("POP", i), col_w, nfh, num_font, 0, 0.001, 1, justification=1)
        else:
            p.output_number(row_id("POP", i), col_w, nfh, num_font, 0, 1.0, 0, justification=1)
        ck.append((row_id("POP", i), 0, y_pop - y_row))
        p.output_number(row_id("SKIP", i), col_w, nfh, num_font, 0, 0.1, 1, justification=1)
        p.output_number(row_id("DBL", i), col_w, nfh, num_font, 0, 0.1, 1, justification=1)
        if detail:
            ck.append((row_id("SKIP", i), 0, y_skip - y_row))
            ck.append((row_id("DBL", i), 0, y_dbl - y_row))
        p.container(row_id("COL", i), col_w, col_h, ck)
        kids.append((row_id("COL", i), margin + i * col_w, y_row))

    # обобщение
    y = y_row + col_h + 14
    kids.append((p.line(MASK_PX - 12, 1, LINE_GREY), 6, y - 7))
    left_x, left_v, right_x, right_v = 6, 150, 250, 380
    rows_info = [
        (t["avg_pop"], "NUM_AVG_POP", 1.0, 0, t["pop_unit"], t["skip"], "NUM_AVG_SKIP", 0.1, 1, t["pct"]),
        (t["plants"], "NUM_AVG_PLANTS", 1.0, 0, t["pop_unit"], t["double"], "NUM_AVG_DOUBLE", 0.1, 1, t["pct"]),
        (t["target"], "NUM_TARGET", 1.0, 0, t["pop_unit"], t["sing"], "NUM_AVG_SING", 0.1, 1, t["pct"]),
        (t["spacing"], "NUM_SPACING", 0.1, 1, t["cm"], t["area"], "NUM_AREA", 0.1, 1, t["da"]),
    ]
    for l1, n1, s1, d1, u1, l2, n2, s2, d2, u2 in rows_info:
        kids.append((p.label(l1, FONT_SMALL_GREY), left_x, y + 2))
        p.output_number(IDS[n1], 6 * 12, 16, FONT_MED, 0, s1, d1)
        kids.append((IDS[n1], left_v - 72 + 20, y))
        kids.append((p.label(u1, FONT_TINY), left_v + 24, y + 6))
        kids.append((p.label(l2, FONT_SMALL_GREY), right_x, y + 2))
        p.output_number(IDS[n2], 5 * 12, 16, FONT_MED, 0, s2, d2)
        kids.append((IDS[n2], right_v - 60 + 30, y))
        kids.append((p.label(u2, FONT_TINY), right_v + 34, y + 6))
        y += 22
    p.output_number(IDS["NUM_SEEDS"], 10 * 8, 12, FONT_SMALL, 0)  # общо семена – в таблицата
    kids.append((p.string(IDS["STR_MESSAGE"], DYN_LEN["STR_MESSAGE"] * 12, 16, BLACK, FONT_MED_YELLOW, "", DYN_LEN["STR_MESSAGE"]), 6, y + 4))
    assert y + 20 <= MASK_PX, f"основният екран за {rows} реда не се побира ({y + 20})"
    p.data_mask(MASK_MAIN, BLACK, SKM_MAIN, kids)


def build_tables(p, t, rows):
    """Таблица по редове: до 12 реда на страница."""
    cols = t["table_cols"]
    xs = [6, 44, 112, 176, 236, 296, 352, 408]
    widths = [36, 64, 60, 56, 56, 52, 52, 70]
    pages = [range(0, min(rows, TABLE_ROWS_PER_PAGE))]
    if rows > TABLE_ROWS_PER_PAGE:
        pages.append(range(TABLE_ROWS_PER_PAGE, rows))
    p.soft_key_mask(SKM_TABLE, BLACK, [IDS["KEY_BACK"]] + ([IDS["KEY_TABLE_PAGE"]] if len(pages) > 1 else []))
    for page_index, page in enumerate(pages):
        kids = [(p.string(IDS["STR_TABLE_TITLE"] if page_index == 0 else p.new_id(), 30 * 12, 16, BLACK, FONT_MED_YELLOW,
                          "", DYN_LEN["STR_TABLE_TITLE"]), 6, 6)]
        for c, (x, w) in enumerate(zip(xs, widths)):
            kids.append((p.string(p.new_id(), w, 12, BLACK, FONT_SMALL_GREY, cols[c], justification=0 if c in (0, 7) else 2), x, 32))
        kids.append((p.line(MASK_PX - 12, 1, LINE_GREY), 6, 47))
        y = 52
        for i in page:
            rk = [(p.string(p.new_id(), widths[0], 16, BLACK, FONT_MED, str(i + 1)), 0, 0)]
            for kind, scale, dec, c in [("TPOP", 1.0, 0, 1), ("TPLANTS", 1.0, 0, 2), ("TSKIP", 0.1, 1, 3), ("TDBL", 0.1, 1, 4),
                                        ("TSING", 0.1, 1, 5), ("TFILL", 0.1, 0, 6)]:
                p.output_number(row_id(kind, i), widths[c], 16, FONT_MED, 0, scale, dec)
                rk.append((row_id(kind, i), xs[c] - xs[0], 0))
            p.string(row_id("TSTAT", i), ROW_STATUS_LEN * 8, 12, BLACK, FONT_SMALL, "", ROW_STATUS_LEN)
            rk.append((row_id("TSTAT", i), xs[7] - xs[0], 2))
            p.container(row_id("TROW", i), MASK_PX - 12, 16, rk)
            kids.append((row_id("TROW", i), xs[0], y))
            y += 28
        kids.append((p.label(t["seeds"], FONT_SMALL_GREY), 6, y + 8))
        if page_index == 0:
            kids.append((IDS["NUM_SEEDS"], 100, y + 8))
        p.data_mask(MASK_TABLE if page_index == 0 else MASK_TABLE2, BLACK, SKM_TABLE, kids)
    if len(pages) == 1:
        p.data_mask(MASK_TABLE2, BLACK, SKM_TABLE, [])  # празна – за еднакви номера във всички варианти


def build_settings(p, t, params):
    def page(mask_id, skm_id, title, items):
        kids = [(p.label(title, FONT_TITLE), 6, 4)]
        y = 38
        for pid, lbl_bg, lbl_en, unit_bg, unit_en, scale, decimals in items:
            d = params[pid]
            kids.append((p.label(lbl_bg if p.lang == "bg" else lbl_en, FONT_MED), 6, y + 5))
            if scale is None:
                p.input_boolean(IDS["IN_" + pid], 26, FONT_INPUT, d["def"])
            else:
                offset = d["min"] if d["min"] < 0 else 0
                p.input_number(IDS["IN_" + pid], 112, 26, FONT_INPUT, d["def"] - offset, d["min"] - offset, d["max"] - offset, offset, scale, decimals)
            kids.append((IDS["IN_" + pid], 288, y))
            unit = unit_bg if p.lang == "bg" else unit_en
            if unit:
                kids.append((p.label(unit, FONT_MED), 406, y + 5))
            y += 32
        kids.append((p.label(t["restart"], FONT_SMALL_GREY), 6, MASK_PX - 18))
        assert y <= MASK_PX - 20, "настройките не се побират"
        p.data_mask(mask_id, BLACK, skm_id, kids)

    page(MASK_SETTINGS, SKM_SETTINGS, t["settings1"], SETTINGS_PAGE1)
    page(MASK_SETTINGS2, SKM_SETTINGS2, t["settings2"], SETTINGS_PAGE2)


def build_alarm(p, t):
    kids = [(p.string(p.new_id(), MASK_PX - 16, 24, BLACK, FONT_BIG, t["alarm_title"], justification=1), 8, 40)]
    for k, y in (("STR_ALARM1", 150), ("STR_ALARM2", 200), ("STR_ALARM3", 250)):
        kids.append((p.string(IDS[k], MASK_PX - 16, 24, BLACK, FONT_BIG, "", DYN_LEN[k], justification=1), 8, y))
    kids.append((p.string(p.new_id(), MASK_PX - 16, 16, BLACK, FONT_MED, t["alarm_hint"], justification=1), 8, 400))
    p.alarm_mask(MASK_ALARM, RED, SKM_ALARM, ALARM_PRIORITY_HIGH, ACOUSTIC_HIGHEST, kids)


def build(lang, rows, params):
    t = TEXT[lang]
    p = Pool(lang)
    target = params["TargetPerDa"]["def"]
    p.font(FONT_BIG, WHITE, F16x24)
    p.font(FONT_MED, WHITE, F12x16)
    p.font(FONT_SMALL, WHITE, F8x12)
    p.font(FONT_TINY, WHITE, F6x8)
    p.font(FONT_KEY, WHITE, F8x12)
    p.font(FONT_INPUT, BLACK, F12x16)
    p.font(FONT_TITLE, YELLOW, F16x24)
    p.font(FONT_MED_YELLOW, YELLOW, F12x16)
    p.font(FONT_SMALL_GREY, SILVER, F8x12)
    p.line_attributes(LINE_GREY, GREY)
    build_keys(p, t)
    build_main(p, t, rows, target)
    build_tables(p, t, rows)
    build_settings(p, t, params)
    build_alarm(p, t)
    ws_label = p.string(p.new_id(), 80, 40, BLACK, FONT_SMALL, t["ws"], transparent=False, justification=1)
    p.working_set(WORKING_SET, BLACK, MASK_MAIN, [(ws_label, 0, 20)], [lang])
    return p


# ---------------------------------------------------------------- C++ заглавни файлове
def write_ids_header(params, path):
    order = list(params)
    lines = ["// ГЕНЕРИРАН ФАЙЛ – не редактирайте. Източник: tools/gen_pool.py", "#pragma once", "",
             "#include \"logic/params.hpp\"", "", "#include <array>", "#include <cstdint>", "", "namespace vt_ids", "{",
             f"\tconstexpr std::uint16_t DESIGN_MASK_PX = {MASK_PX};", f"\tconstexpr std::uint16_t DESIGN_KEY_PX = {KEY_PX};",
             f"\tconstexpr std::uint8_t DETAIL_ROWS_MAX = {DETAIL_ROWS_MAX};", f"\tconstexpr std::uint8_t TABLE_ROWS_PER_PAGE = {TABLE_ROWS_PER_PAGE};",
             f"\tconstexpr std::uint8_t ROW_STATUS_LEN = {ROW_STATUS_LEN};",
             f"\tconstexpr std::uint8_t COLOUR_OK = {COLOUR_OK};", f"\tconstexpr std::uint8_t COLOUR_WARN = {COLOUR_WARN};",
             f"\tconstexpr std::uint8_t COLOUR_ALARM = {COLOUR_ALARM};", f"\tconstexpr std::uint8_t COLOUR_OFF = {COLOUR_OFF};", ""]
    for name, value in sorted(IDS.items(), key=lambda kv: kv[1]):
        if not name.startswith("IN_"):
            lines.append(f"\tconstexpr std::uint16_t {name} = {value};")
    lines.append("")
    for kind, base in ROW_BASES.items():
        lines.append(f"\tconstexpr std::uint16_t row_{kind.lower()}(std::uint8_t row) {{ return static_cast<std::uint16_t>({base} + row); }}")
    lines.append("")
    for name, _, length in DYN_STRINGS:
        lines.append(f"\tconstexpr std::size_t LEN_{name[4:]} = {length};")
    lines += ["", "\t/// Поле за въвеждане на всеки параметър (0 = няма в менюто) и неговото отместване (за отрицателни стойности)",
              "\tstruct ParamField", "\t{", "\t\tstd::uint16_t objectId;", "\t\tstd::int32_t offset;", "\t};",
              "\tconstexpr std::array<ParamField, monitor::PARAM_COUNT> PARAM_FIELDS = { {"]
    in_menu = {row[0] for row in SETTINGS_PAGE1 + SETTINGS_PAGE2}
    for name in order:
        d = params[name]
        offset = d["min"] if d["min"] < 0 else 0
        lines.append(f"\t  {{ {IDS['IN_' + name] if name in in_menu else 0}, {offset} }}, // {name}")
    lines += ["\t} };", "", "\t/// Параметрите – отметки (Input Boolean)",
              "\tconstexpr bool param_is_boolean(monitor::ParamId id)", "\t{",
              "\t\treturn " + " || ".join(f"(monitor::ParamId::{r[0]} == id)" for r in SETTINGS_PAGE1 + SETTINGS_PAGE2 if r[5] is None) + ";",
              "\t}", "} // namespace vt_ids", ""]
    path.write_text("\n".join(lines), encoding="utf-8")


def write_pool_table(path):
    lines = ["// ГЕНЕРИРАН ФАЙЛ – не редактирайте. Източник: tools/gen_pool.py", "#pragma once", "", "#include <cstddef>",
             "#include <cstdint>", ""]
    for lang in LANGS:
        for rows in VARIANTS:
            sym = f"object_pool_{lang}_{rows}_iop"
            lines.append(f"extern \"C\" const std::uint8_t {sym}_start[] asm(\"_binary_{sym}_start\");")
            lines.append(f"extern \"C\" const std::uint8_t {sym}_end[] asm(\"_binary_{sym}_end\");")
    lines += ["", "namespace pool_table", "{", "\tstruct Entry", "\t{", "\t\tbool bg;", "\t\tstd::uint8_t rows;",
              "\t\tconst std::uint8_t *start;", "\t\tconst std::uint8_t *end;", "\t};", "",
              f"\tconstexpr Entry ENTRIES[] = {{"]
    for lang in LANGS:
        for rows in VARIANTS:
            sym = f"object_pool_{lang}_{rows}_iop"
            lines.append(f"\t  {{ {'true' if lang == 'bg' else 'false'}, {rows}, {sym}_start, {sym}_end }},")
    lines += ["\t};", "", "\t/// Най-малкият вариант с поне `rows` колони на дадения език",
              "\tinline const Entry &select(bool bg, std::uint8_t rows)", "\t{",
              "\t\tconst Entry *best = nullptr;", "\t\tfor (const Entry &e : ENTRIES)", "\t\t{",
              "\t\t\tif ((e.bg == bg) && (e.rows >= rows) && ((nullptr == best) || (e.rows < best->rows)))", "\t\t\t{",
              "\t\t\t\tbest = &e;", "\t\t\t}", "\t\t}", "\t\treturn (nullptr != best) ? *best : ENTRIES[0];", "\t}",
              "} // namespace pool_table", ""]
    path.write_text("\n".join(lines), encoding="utf-8")


def main():
    params = read_param_defs()
    for i, name in enumerate(params):
        oid("IN_" + name, 6001 + i)
    POOL_DIR.mkdir(parents=True, exist_ok=True)
    sizes = {}
    for lang in LANGS:
        for rows in VARIANTS:
            pool = build(lang, rows, params)
            data = pool.binary()
            (POOL_DIR / f"object_pool_{lang}_{rows}.iop").write_bytes(data)
            sizes[f"{lang}_{rows}"] = (len(pool.objects), len(data))
    write_ids_header(params, ROOT / "main" / "vt_ids.hpp")
    write_pool_table(POOL_DIR / "pool_table.hpp")
    for k, (n, size) in sizes.items():
        print(f"{k:6s}: {n:4d} обекта, {size:6d} B")


if __name__ == "__main__":
    main()
