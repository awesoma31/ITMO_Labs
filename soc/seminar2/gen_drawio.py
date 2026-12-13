"""Генератор diagrams.drawio (SysML-нотация) для семинара 2, вариант 3.
Запуск:  python gen_drawio.py   ->  diagrams.drawio  (открыть на app.diagrams.net)
"""
from xml.sax.saxutils import quoteattr
import os

# ======================================================================
# базовые примитивы
# ======================================================================

def tw(text, size=12):
    """примерная ширина строки в пикселях"""
    return int(len(text) * size * 0.58) + 16


class Page:
    def __init__(self, name):
        self.name = name
        self.cells = []
        self.n = 1

    def _id(self):
        self.n += 1
        return f"c{self.n}"

    def v(self, label, x, y, w, h, style):
        i = self._id()
        self.cells.append(
            f'<mxCell id="{i}" value={quoteattr(label)} style={quoteattr(style)} vertex="1" parent="1">'
            f'<mxGeometry x="{x}" y="{y}" width="{w}" height="{h}" as="geometry"/></mxCell>')
        return i

    def e(self, src, tgt, label="", style="endArrow=open;html=1;", pts=None, off=None, pos=None):
        """off=(dx,dy) — сдвиг подписи в пикселях, pos — положение подписи вдоль линии (-1..1)"""
        i = self._id()
        p = ""
        if pts:
            p = '<Array as="points">' + "".join(f'<mxPoint x="{a}" y="{b}"/>' for a, b in pts) + "</Array>"
        if off:
            p += f'<mxPoint x="{off[0]}" y="{off[1]}" as="offset"/>'
        gx = f' x="{pos}"' if pos is not None else ""
        self.cells.append(
            f'<mxCell id="{i}" value={quoteattr(label)} style={quoteattr(style)} edge="1" parent="1" '
            f'source="{src}" target="{tgt}"><mxGeometry{gx} relative="1" as="geometry">{p}</mxGeometry></mxCell>')
        return i

    def line(self, x1, y1, x2, y2, label="", style="endArrow=block;endFill=1;html=1;"):
        """свободная линия (для сообщений на sequence)"""
        i = self._id()
        self.cells.append(
            f'<mxCell id="{i}" value={quoteattr(label)} style={quoteattr(style)} edge="1" parent="1">'
            f'<mxGeometry relative="1" as="geometry">'
            f'<mxPoint x="{x1}" y="{y1}" as="sourcePoint"/><mxPoint x="{x2}" y="{y2}" as="targetPoint"/>'
            f'</mxGeometry></mxCell>')
        return i

    def frame(self, tag, x, y, w, h):
        return self.v(tag, x, y, w, h,
                      f"shape=umlFrame;whiteSpace=wrap;html=1;width={tw(tag, 13) + 20};height=28;"
                      "fontSize=13;align=left;spacingLeft=6;verticalAlign=top;fillColor=none;")

    def xml(self, idx):
        body = "".join(self.cells)
        return (f'<diagram name={quoteattr(self.name)} id="p{idx}"><mxGraphModel dx="1400" dy="900" grid="1" '
                f'gridSize="10" guides="1" tooltips="1" connect="1" arrows="1" fold="1" page="0" pageScale="1" '
                f'math="0" shadow="0"><root><mxCell id="0"/><mxCell id="1" parent="0"/>{body}</root>'
                f'</mxGraphModel></diagram>')


S_ACTOR = "shape=umlActor;verticalLabelPosition=bottom;verticalAlign=top;html=1;outlineConnect=0;"
S_UC = "ellipse;whiteSpace=wrap;html=1;"
S_ASSOC = "endArrow=none;html=1;"
S_DEP = "endArrow=open;dashed=1;html=1;endSize=10;"
S_BOX = "rounded=0;whiteSpace=wrap;html=1;verticalAlign=top;align=center;"
S_CONTAIN = "endArrow=none;startArrow=circlePlus;startFill=0;startSize=12;html=1;"
S_COMPOSE = "endArrow=none;startArrow=diamondThin;startFill=1;startSize=16;html=1;edgeStyle=orthogonalEdgeStyle;rounded=0;"


def box_label(stereo, name, *sections):
    s = f"«{stereo}»<br><b>{name}</b>"
    for sec in sections:
        if sec:
            s += "<hr style='margin:2px 0'><div style='text-align:left'>" + "<br>".join(sec) + "</div>"
    return s


def box_size(name, sections, minw=140):
    lines = [name] + [l for sec in sections if sec for l in sec]
    w = max(minw, max(tw(l, 11) for l in lines))
    h = 40 + sum(len(sec) * 16 + 10 for sec in sections if sec)
    return w, h


pages = []

# ======================================================================
# 1. USE CASE
# ======================================================================
p = Page("1 Варианты использования")
RH = 70                      # шаг строк
BX, BY = 200, 60
C0, C1 = 30, 400             # колонки внутри границы системы
p.frame("Варианты использования СнК видеонаблюдения", 0, 0, 1260, BY + 50 + 13 * RH + 60)

ext = [("sensor", "Видеосенсор", 0), ("operator", "Оператор", 6.6), ("vms", "Сервер видео-<br>наблюдения", 8.4),
       ("installer", "Инсталлятор", 10.6)]
ucs = [
    ("uc1", "Видеонаблюдение"),
    ("uc2", "Приём видео с сенсора"), ("uc3", "Обработка изображения"),
    ("uc4", "Распознавание людей"), ("uc5", "Трекинг людей"), ("uc6", "Анализ зон и линий"),
    ("uc7", "Наложение рамок и ID"), ("uc8", "Кодирование видео"), ("uc9", "Трансляция видео"),
    ("uc10", "Оповещение о тревоге"), ("uc11", "Запись фрагмента в архив"),
    ("uc12", "Настройка камеры"), ("uc13", "Обновление прошивки"), ("uc14", "Защищённая загрузка"),
]
# главный use case — слева, остальные — одной колонкой справа (линии не проходят сквозь эллипсы)
ucpos = {"uc1": (C0, 4.5), "uc2": (C1, 0), "uc3": (C1, 1), "uc4": (C1, 2), "uc5": (C1, 3), "uc6": (C1, 4),
         "uc10": (C1, 5), "uc11": (C1, 6), "uc7": (C1, 7), "uc8": (C1, 8), "uc9": (C1, 9),
         "uc12": (C1, 10), "uc13": (C1, 11), "uc14": (C1, 12)}
BW = C1 + 230 + 30
p.v("СнК видеонаблюдения", BX, BY, BW, 50 + 13 * RH,
    "rounded=0;whiteSpace=wrap;html=1;fillColor=none;verticalAlign=top;fontStyle=1;")
U = {}
for key, name in ucs:
    c, r = ucpos[key]
    U[key] = p.v(name, BX + c, BY + 40 + r * RH, 230, 50, S_UC)

A = {}
for key, name, row in ext:
    A[key] = p.v(name, 80, BY + 35 + row * RH, 30, 56, S_ACTOR)
XA, XB = BX + BW + 110, BX + BW + 260
mods = [("csi", "Приёмник видео<br>(MIPI CSI-2)", 0, XA), ("isp", "Обработчик<br>изображения", 1, XB), ("npu", "Нейро-<br>процессор", 2, XA),
        ("cpu", "Процессор", 3.4, XB), ("gpio", "Выход тревоги<br>(GPIO)", 4.8, XA),
        ("sdc", "Контроллер<br>microSD", 5.9, XB), ("g2d", "Блок наложения<br>рамок", 6.9, XA), ("eth", "Контроллер<br>Ethernet", 8.3, XB),
        ("vpu", "Видеокодер", 8.8, XA), ("qspi", "Контроллер<br>Flash-памяти", 10.9, XA), ("sec", "Блок<br>безопасности", 11.8, XB)]
M = {}
for key, name, row, x in mods:
    M[key] = p.v(name, x, BY + 35 + row * RH, 30, 56,
                 S_ACTOR + "fillColor=#dae8fc;strokeColor=#6c8ebf;")

for a, u in [("sensor", "uc2"), ("operator", "uc9"), ("operator", "uc10"), ("vms", "uc9"), ("vms", "uc10"),
             ("vms", "uc11"), ("installer", "uc12"), ("installer", "uc13")]:
    p.e(A[a], U[u], style=S_ASSOC)
for u, m in [("uc2", "csi"), ("uc3", "isp"), ("uc4", "npu"), ("uc5", "cpu"), ("uc6", "cpu"), ("uc12", "cpu"),
             ("uc7", "g2d"), ("uc8", "vpu"), ("uc9", "eth"), ("uc10", "eth"), ("uc10", "gpio"),
             ("uc11", "sdc"), ("uc13", "qspi"), ("uc13", "sec"), ("uc14", "sec")]:
    if (u, m) == ("uc12", "cpu"):   # обход эллипсов справа
        p.e(U[u], M[m], style=S_ASSOC + "exitX=1;exitY=0.5;",
            pts=[(BX + BW + 50, BY + 40 + 10 * RH + 25)])
    else:
        p.e(U[u], M[m], style=S_ASSOC)
for s_, t, lab in [("uc1", "uc2", "«include»"), ("uc1", "uc3", "«include»"), ("uc1", "uc4", "«include»"),
                   ("uc1", "uc8", "«include»"), ("uc1", "uc9", "«include»"), ("uc4", "uc5", "«include»"),
                   ("uc5", "uc6", "«include»"), ("uc7", "uc8", "«extend»"), ("uc10", "uc6", "«extend»"),
                   ("uc11", "uc10", "«extend»"), ("uc13", "uc14", "«include»")]:
    p.e(U[s_], U[t], lab, S_DEP)
pages.append(p)

# ======================================================================
# 2. REQUIREMENTS: иерархия
# ======================================================================
REQ = {
    "R0": ("R0 СнК видеонаблюдения", "Однокристальная система камеры: распознавание и трекинг людей в реальном времени"),
    "RF": ("RF Функциональные", ""), "RP": ("RP Производительность", ""), "RN": ("RN Физические и безопасность", ""),
    "F1": ("F1 Приём видео", "MIPI CSI-2, 4 линии, 4 Мп (2688x1520) @ 30 кадр/с"),
    "F2": ("F2 Обработка изображения", "восстановление цвета, шумоподавление, расширенный диапазон 120 дБ"),
    "F3": ("F3 Распознавание людей", "точность ≥ 90 % (mAP), дистанция до 30 м"),
    "F4": ("F4 Трекинг", "до 32 человек, ID сохраняется при перекрытии до 2 с"),
    "F5": ("F5 Анализ зон", "до 8 зон и 4 линий"),
    "F6": ("F6 Кодирование", "H.265/H.264: 4 Мп@30 + доп. поток 720p@30"),
    "F7": ("F7 Тревога", "событие ONVIF/MQTT + выход GPIO на реле"),
    "F8": ("F8 Архив", "microSD до 256 ГБ, предзапись 5 с"),
    "P1": ("P1 Скорость детекции", "≥ 15 кадр/с на 4 Мп"),
    "P2": ("P2 Задержка тревоги", "кадр → событие ≤ 200 мс"),
    "P3": ("P3 Задержка видео", "≤ 150 мс"),
    "N1": ("N1 Потребление", "СнК ≤ 3 Вт (PoE 802.3af)"),
    "N2": ("N2 Температура", "−40 … +85 °C"),
    "N3": ("N3 Безопасность", "защищённая загрузка, шифрование AES-256, TLS 1.3"),
    "D1": ("D1 Производительность нейропроцессора", "≥ 2 трлн операций/с (TOPS)"),
    "D2": ("D2 Скорость обработки изображения", "≥ 120 Мпикс/с"),
    "D3": ("D3 Пропускная способность памяти", "LPDDR4 ≥ 6,4 ГБ/с"),
    "D4": ("D4 Аппаратный видеокодер", "кодирование без загрузки процессора"),
    "D5": ("D5 Аппаратная криптография", "шифрование, хеширование и генератор случайных чисел на кристалле"),
}


def req(p, key, x, y, w=210):
    name, text = REQ[key]
    lab = f"«requirement»<br><b>{name}</b><hr style='margin:2px 0'><div style='text-align:left'>id = \"{key}\"" + \
          (f"<br>text = \"{text}\"" if text else "") + "</div>"
    h = 62 + (len(text) // 26 + 1) * 15 if text else 62
    return p.v(lab, x, y, w, h, S_BOX + "fontSize=11;")


def req_h(key):
    text = REQ[key][1]
    return 62 + (len(text) // 26 + 1) * 15 if text else 62


p = Page("2 Требования: иерархия")
p.frame("Требования к СнК: иерархия", 0, 0, 1440, 960)
R = {}
R["R0"] = req(p, "R0", 560, 50, 260)
GY = 220
R["RF"] = req(p, "RF", 260, GY)
R["RP"] = req(p, "RP", 790, GY)
R["RN"] = req(p, "RN", 1100, GY)
S_BUS = S_CONTAIN + "edgeStyle=orthogonalEdgeStyle;rounded=0;"


def stack(keys, x, y0, grp, ex, en):
    """колонка дочерних требований, подключённых к группе «шиной» сбоку"""
    y = y0
    for k in keys:
        R[k] = req(p, k, x, y)
        p.e(R[grp], R[k], "", S_BUS + f"exitX={ex};exitY=1;entryX={en};entryY=0.5;")
        y += req_h(k) + 28


stack(["F1", "F3", "F5", "F7"], 20, GY + 120, "RF", 0.08, 1)
stack(["F2", "F4", "F6", "F8"], 500, GY + 120, "RF", 0.92, 0)
stack(["P1", "P2", "P3"], 830, GY + 120, "RP", 0.08, 0)
stack(["N1", "N2", "N3"], 1140, GY + 120, "RN", 0.08, 0)
for g in ["RF", "RP", "RN"]:
    p.e(R["R0"], R[g], "", S_CONTAIN)
pages.append(p)

# ======================================================================
# 3. REQUIREMENTS: трассировка
# ======================================================================
p = Page("3 Требования: трассировка")
p.frame("Требования к СнК: связь с блоками и тестами", 0, 0, 1720, 860)
R = {}
for i, k in enumerate(["F3", "P1", "F1", "F6", "N1", "N3", "F4", "F7", "P2"]):
    R[k] = req(p, k, 30 + i * 186, 60, 176)
for k, x in [("D1", 120), ("D2", 400), ("D3", 590), ("D4", 780), ("D5", 1000)]:
    R[k] = req(p, k, x, 320, 190)
S_BLK = S_BOX + "fillColor=#f5f5f5;"
B = {}
for k, name, x in [("npu", "Нейропроцессор", 140), ("isp", "Обработчик изображения", 400), ("ddrc", "Контроллер памяти", 590),
                   ("vpu", "Видеокодер", 790), ("sec", "Блок безопасности", 1000), ("cpu", "Процессор", 1150),
                   ("eth", "Контроллер Ethernet", 1340), ("pmu", "Управление питанием", 1530)]:
    B[k] = p.v(f"«block»<br><b>{name}</b>", x, 560, 160, 50, S_BLK)
T = {}
for k, name, txt, x in [("t1", "Тест детекции", "эталонный видеонабор", 20),
                        ("t2", "Тест задержки", "метка кадра → событие", 1530),
                        ("t3", "Тест мощности", "замер при полной нагрузке", 780)]:
    T[k] = p.v(f"«testCase»<br><b>{name}</b><br>{txt}", x, 720 if k != "t2" else 320, 170, 64,
               S_BOX + "dashed=1;")
for d, s_ in [("D1", "F3"), ("D1", "P1"), ("D2", "F1"), ("D3", "F1"), ("D3", "F6"), ("D4", "F6"),
              ("D4", "N1"), ("D5", "N3")]:
    p.e(R[d], R[s_], "«deriveReqt»", S_DEP)
for b, r in [("npu", "D1"), ("isp", "D2"), ("ddrc", "D3"), ("vpu", "D4"), ("sec", "D5"),
             ("cpu", "F4"), ("eth", "F7"), ("pmu", "N1")]:
    p.e(B[b], R[r], "«satisfy»", S_DEP)
for t, r in [("t1", "F3"), ("t2", "P2"), ("t3", "N1")]:
    p.e(T[t], R[r], "«verify»", S_DEP)
pages.append(p)

# ======================================================================
# 4. BDD
# ======================================================================
p = Page("4 Структура: блоки")
SUBS = [
    ("Процессорная подсистема", [
        ("Процессор", ["ядра = 4 x ARM Cortex-A55", "частота = 1,6 ГГц", "кэш = 512 КБ"],
         ["трекинг людей", "анализ зон", "настройка"]),
        ("Контроллер прерываний", ["прерывания и таймеры"], ["обработка прерываний"])]),
    ("Видеоподсистема", [
        ("Приёмник видео MIPI CSI-2", ["линии = 4 x 1,5 Гбит/с"], ["приём кадра"]),
        ("Обработчик изображения", ["120 Мпикс/с", "диапазон = 120 дБ"], ["обработка кадра"]),
        ("Блок наложения рамок", [], ["рисование рамок и ID"]),
        ("Видеокодер", ["H.265 / H.264", "потоков = 2"], ["кодирование видео"])]),
    ("Подсистема ИИ", [
        ("Нейропроцессор", ["2 трлн операций/с"], ["поиск людей"]),
        ("Память нейропроцессора", ["объём = 1 МБ"], [])]),
    ("Подсистема памяти", [
        ("Контроллер памяти", ["LPDDR4, 32 бит", "6,4 ГБ/с"], ["чтение и запись"]),
        ("Контроллер Flash-памяти", ["интерфейс QSPI"], ["чтение прошивки"]),
        ("Внутренняя память", ["объём = 256 КБ"], []),
        ("Загрузочное ПЗУ", ["объём = 64 КБ"], [])]),
    ("Подсистема интерфейсов", [
        ("Контроллер Ethernet", ["1 Гбит/с"], ["передача видео"]),
        ("Контроллер microSD", [], ["запись архива"]),
        ("Контроллер I2C", [], ["настройка сенсора"]),
        ("Выход тревоги (GPIO)", [], ["управление реле"]),
        ("Отладочный порт (UART)", [], ["консоль"])]),
    ("Системная подсистема", [
        ("Системная шина", ["AXI4"], ["обмен данными"]),
        ("Управление питанием", ["частота, напряжение,", "домены питания"], ["перевод в режимы"]),
        ("Блок безопасности", ["AES-256, SHA-256"], ["проверка подписи"]),
        ("Блок тактирования", ["генераторы частоты"], [])]),
]
colw = 250
p.frame("Структура СнК: подсистемы и блоки", 0, 0, 40 + colw * len(SUBS), 1080)
root = p.v(box_label("block", "СнК видеонаблюдения", ["техпроцесс = 12 нм", "питание = 0,8 / 1,8 / 3,3 В"]),
           colw * len(SUBS) / 2 - 100, 50, 220, 90, S_BOX)
for ci, (sname, leaves) in enumerate(SUBS):
    x = 30 + ci * colw
    sid = p.v(box_label("block", sname), x, 200, 210, 44, S_BOX)
    p.e(root, sid, "", S_COMPOSE + "exitX=0.5;exitY=1;entryX=0.5;entryY=0;")
    y = 290
    for (lname, vals, ops) in leaves:
        secs = [["<i>параметры</i>"] + vals if vals else None, ["<i>операции</i>"] + ops if ops else None]
        w, h = box_size(lname, secs, 180)
        w = min(w, 200)
        lid = p.v(box_label("block", lname, *secs), x + 30, y, 200, h, S_BOX + "fontSize=11;")
        p.e(sid, lid, "", S_COMPOSE + "exitX=0.08;exitY=1;entryX=0;entryY=0.5;")
        y += h + 22
pages.append(p)

# ======================================================================
# 5. IBD
# ======================================================================
p = Page("5 Структура: связи модулей")
SX, SY = 40, 150
COLW, PW, PH = 200, 150, 54
SW = 30 + 6 * COLW + PW + 30
ROW1, NOCY, ROW2, ROW3 = 70, 230, 330, 450
SH = ROW3 + PH + 40
p.frame("Внутренняя структура СнК: связи модулей", 0, 0, SX + SW + 230, SY + SH + 130)
p.v("«block»<br><b>СнК видеонаблюдения</b>", SX, SY, SW, SH,
    "rounded=0;whiteSpace=wrap;html=1;fillColor=none;verticalAlign=top;")
P, PX = {}, {}
S_PART = "rounded=0;whiteSpace=wrap;html=1;fillColor=#ffffff;fontSize=11;"


def part(key, label, col, y):
    x = SX + 30 + col * COLW
    P[key] = p.v(label, x, SY + y, PW, PH, S_PART)
    PX[key] = (x, SY + y)


# верхний ряд — видеотракт, нижний — вычисления, память и периферия
part("i2c", "Контроллер I2C<br>(настройка сенсора)", 0, ROW1)
part("csi", "Приёмник видео<br>(MIPI CSI-2)", 1, ROW1)
part("isp", "Обработчик<br>изображения", 2, ROW1)
part("g2d", "Блок наложения<br>рамок", 3, ROW1)
part("vpu", "Видеокодер<br>H.265", 4, ROW1)
part("eth", "Контроллер<br>Ethernet", 6, ROW1)
part("ddrc", "Контроллер<br>памяти", 0, ROW2)
part("npu", "Нейропроцессор", 1, ROW2)
part("cpu", "Процессор<br>(4 ядра)", 2, ROW2)
part("gpio", "Выход тревоги<br>(GPIO)", 3, ROW2)
part("sec", "Блок<br>безопасности", 4, ROW2)
part("qspi", "Контроллер<br>Flash-памяти", 5, ROW2)
part("sdc", "Контроллер<br>microSD", 6, ROW2)
part("pmu", "Управление<br>питанием", 1, ROW3)
NX, NW = SX + 30, SW - 60
P["noc"] = p.v("Системная шина AXI4", NX, SY + NOCY, NW, 44,
               "rounded=1;whiteSpace=wrap;html=1;fillColor=#666666;fontColor=#ffffff;fontStyle=1;")

S_CONN = "endArrow=none;html=1;fontSize=10;labelBackgroundColor=#ffffff;"
S_FLOW = "endArrow=block;endFill=1;html=1;dashed=1;fontSize=10;labelBackgroundColor=#ffffff;"
# коннекторы к NoC — строго вертикальные, с подписью передаваемых данных
for k, lab in [("i2c", ""), ("csi", "RAW"), ("isp", "RAW / кадр"), ("g2d", "кадр"), ("vpu", "кадр / H.265"),
               ("eth", "видео, события"), ("ddrc", "все данные"), ("npu", "кадр 640×640 / рамки"),
               ("cpu", "команды, регистры"), ("gpio", ""), ("sec", "проверка подписи"), ("qspi", "прошивка, нейросеть"),
               ("sdc", "H.265")]:
    x, y = PX[k]
    ex = (x + PW / 2 - NX) / NW
    if y < SY + NOCY:
        st = S_CONN + f"exitX=0.5;exitY=1;entryX={ex:.4f};entryY=0;"
    else:
        st = S_CONN + f"exitX=0.5;exitY=0;entryX={ex:.4f};entryY=1;"
    p.e(P[k], P["noc"], lab, st)

# логические потоки (item flows) между соседними модулями
for s_, t, lab in [("csi", "isp", "RAW"), ("isp", "g2d", "кадр"), ("g2d", "vpu", "кадр"),
                   ("vpu", "eth", "H.265"), ("npu", "cpu", "рамки"), ("cpu", "gpio", "тревога")]:
    p.e(P[s_], P[t], lab, S_FLOW + "exitX=1;exitY=0.3;entryX=0;entryY=0.3;", off=(0, -10))
p.e(P["pmu"], P["npu"], "питание", S_FLOW + "exitX=0.5;exitY=0;entryX=0.5;entryY=1;")
p.e(P["pmu"], P["cpu"], "частота", S_FLOW + "exitX=1;exitY=0.5;entryX=0.5;entryY=1;edgeStyle=orthogonalEdgeStyle;")

# порты на границе кристалла и внешние объекты
S_PORT = "rounded=0;whiteSpace=wrap;html=1;fillColor=#ffffff;"
S_EXT = "rounded=0;whiteSpace=wrap;html=1;dashed=1;fillColor=#f9f9f9;"


def port_top(key, name):
    x, _ = PX[key]
    pid = p.v("", x + PW / 2 - 8, SY - 8, 16, 16, S_PORT)
    p.e(pid, P[key], name, S_CONN + "exitX=0.5;exitY=1;entryX=0.5;entryY=0;")
    return pid


def port_bottom(key, name, ext):
    x, _ = PX[key]
    pid = p.v("", x + PW / 2 - 8, SY + SH - 8, 16, 16, S_PORT)
    p.e(P[key], pid, name, S_CONN + "exitX=0.5;exitY=1;entryX=0.5;entryY=0;")
    eid = p.v(ext, x, SY + SH + 50, PW, 44, S_EXT)
    p.e(pid, eid, "", S_CONN + "exitX=0.5;exitY=1;entryX=0.5;entryY=0;")


sens = p.v("Видеосенсор", SX + 30, 40, COLW + PW, 44, S_EXT)
for k, name in [("i2c", "I2C"), ("csi", "MIPI CSI-2")]:
    pid = port_top(k, name)
    p.e(sens, pid, "", S_CONN + f"exitX={(PX[k][0] + PW / 2 - SX - 30) / (COLW + PW):.4f};exitY=1;"
                             "entryX=0.5;entryY=0;")
x, y = PX["eth"]
pr = p.v("", SX + SW - 8, y + PH / 2 - 8, 16, 16, S_PORT)
p.e(P["eth"], pr, "RGMII", S_CONN + "exitX=1;exitY=0.5;entryX=0;entryY=0.5;")
phy = p.v("Сетевой порт<br>(Ethernet PHY)", SX + SW + 50, y + PH / 2 - 22, 150, 44, S_EXT)
p.e(pr, phy, "", S_CONN + "exitX=1;exitY=0.5;entryX=0;entryY=0.5;")
port_bottom("ddrc", "LPDDR4", "Оперативная память<br>LPDDR4")
port_bottom("gpio", "GPIO", "Реле тревоги")
port_bottom("qspi", "QSPI", "Flash-память")
port_bottom("sdc", "SD", "Карта microSD")
pages.append(p)

# ======================================================================
# 6-12. STATE MACHINES
# ======================================================================
S_STATE = "rounded=1;arcSize=18;whiteSpace=wrap;html=1;verticalAlign=top;"
S_TR = "endArrow=open;html=1;endSize=10;fontSize=11;labelBackgroundColor=#ffffff;"


def stm(name, tag, states, trans, size=(900, 700), composites=()):
    p = Page(name)
    p.frame(tag, 0, 0, *size)
    ids, geo = {}, {}
    for comp in composites:          # (key, label, x, y, w, h)
        ck, cl, cx, cy, cw, ch = comp
        ids[ck] = p.v(f"<b>{cl}</b>", cx, cy, cw, ch, S_STATE + "fillColor=none;")
        geo[ck] = (cx, cy, cw, ch)
    for key, (title, acts, x, y) in states.items():
        if key.startswith("init"):
            ids[key] = p.v("", x, y, 22, 22, "ellipse;html=1;fillColor=#000000;")
            geo[key] = (x, y, 22, 22)
        elif key.startswith("final"):
            ids[key] = p.v("", x, y, 26, 26, "ellipse;html=1;shape=endState;fillColor=#000000;")
            geo[key] = (x, y, 26, 26)
        else:
            lab = f"<b>{title}</b>"
            if acts:
                lab += "<hr style='margin:2px 0'><div style='text-align:left'>" + "<br>".join(acts) + "</div>"
            w = max(150, max([tw(title, 12)] + [tw(a, 11) for a in acts]))
            h = 36 + len(acts) * 16
            ids[key] = p.v(lab, x, y, w, h, S_STATE)
            geo[key] = (x, y, w, h)
    pairs = {(a, b) for a, b, _ in trans}
    for s_, t, lab in trans:
        st = S_TR
        lw = max(tw(l, 11) for l in lab.split("<br>")) if lab else 0
        lh = 15 * (lab.count("<br>") + 1)
        off, pts = None, None
        if s_ == t:
            x, y, w, h = geo[s_]
            st += "exitX=1;exitY=0.3;entryX=1;entryY=0.7;"
            pts = [(x + w + 30, y + h * 0.3), (x + w + 30, y + h * 0.7)]
            off = (lw / 2 + 8, 0)
        elif (t, s_) in pairs:
            # пара встречных переходов — разносим концы и подписи
            sx, sy, sw, sh = geo[s_]
            tx, ty, tw_, th = geo[t]
            dx = (tx + tw_ / 2) - (sx + sw / 2)
            dy = (ty + th / 2) - (sy + sh / 2)
            k = 0.3 if (s_, t) < (t, s_) else 0.7
            if abs(dy) >= abs(dx):
                st += f"exitX={k};exitY={1 if dy > 0 else 0};entryX={k};entryY={0 if dy > 0 else 1};"
                off = ((-1 if k < 0.5 else 1) * (lw / 2 + 6), 0)
            else:
                st += f"exitY={k};exitX={1 if dx > 0 else 0};entryY={k};entryX={0 if dx > 0 else 1};"
                off = (0, (-1 if k < 0.5 else 1) * (lh / 2 + 4))
        p.e(ids[s_], ids[t], lab, st, pts=pts, off=off)
    pages.append(p)


stm("6 Состояния: система", "Состояния СнК в целом", {
    "init": ("", [], 80, 60),
    "off": ("Выключено", [], 40, 120),
    "boot": ("Защищённая загрузка", ["entry / проверка Boot ROM", "do / загрузка ОС и нейросети"], 300, 110),
    "fault": ("Ошибка", ["do / безопасный режим"], 720, 110),
    "ready": ("Готовность", [], 320, 270),
    "upd": ("Обновление", ["do / запись во Flash"], 720, 260),
    "cfg": ("Настройка", ["entry / применить параметры"], 720, 380),
    "init2": ("", [], 200, 480),
    "idle": ("Ожидание", ["do / детекция 5 кадр/с, стрим"], 150, 540),
    "trk": ("Трекинг", ["do / детекция 15 кадр/с, трекинг"], 150, 700),
    "alm": ("Тревога", ["entry / событие + реле", "do / запись фрагмента"], 500, 700),
    "hot": ("Перегрев", ["entry / снизить частоту"], 750, 640),
}, [
    ("init", "off", ""), ("off", "boot", "питание"), ("boot", "ready", "загрузка завершена<br>[подписи верны]"),
    ("boot", "fault", "подпись неверна"), ("fault", "boot", "сброс"), ("ready", "upd", "новая прошивка"),
    ("upd", "boot", "записано"), ("ready", "cfg", "команда настройки"), ("ready", "mon", "старт"),
    ("init2", "idle", ""), ("idle", "trk", "человек обнаружен"), ("trk", "idle", "людей нет 5 с"),
    ("trk", "alm", "человек в зоне<br>[зона активна]"), ("alm", "trk", "подтверждено"),
    ("cfg", "mon", "применено"), ("mon", "hot", "T > 95 °C"), ("hot", "mon", "T < 85 °C"),
], size=(1000, 840), composites=[("mon", "Мониторинг", 40, 450, 640, 360)])

stm("7 Состояния: видеовход", "Состояния приёмника видео и обработчика изображения", {
    "init": ("", [], 60, 70),
    "off": ("Выключен", [], 30, 130),
    "cfg": ("Настройка сенсора", ["entry / настройка сенсора по I2C"], 280, 120),
    "run": ("Захват и обработка", ["do / восстановление цвета, шумоподавление,", "масштабирование",
                                   "exit / кадр в память, прерывание"], 260, 300),
    "aaa": ("Автоподстройка", ["do / экспозиция, баланс белого, фокус"], 700, 300),
    "ovf": ("Переполнение", [], 300, 500),
}, [("init", "off", ""), ("off", "cfg", "включение"), ("cfg", "run", "сенсор готов"),
    ("run", "aaa", "изменилось освещение"), ("aaa", "run", "параметры применены"),
    ("run", "ovf", "буфер в памяти занят"), ("ovf", "run", "кадр пропущен"), ("run", "off", "стоп")],
    size=(1000, 600))

stm("8 Состояния: нейропроцессор", "Состояния нейропроцессора", {
    "init": ("", [], 60, 70),
    "off": ("Питание отключено", [], 30, 130),
    "load": ("Загрузка модели", ["do / копирование нейросети во внутреннюю память"], 300, 120),
    "ready": ("Готов", [], 330, 300),
    "inf": ("Инференс", ["do / расчёт нейросети", "exit / рамки людей в память"], 680, 290),
    "err": ("Ошибка", [], 710, 120),
}, [("init", "off", ""), ("off", "load", "подано питание"), ("load", "ready", "нейросеть загружена"),
    ("ready", "inf", "новый кадр"), ("inf", "ready", "результат готов<br>/ сигнал процессору"),
    ("ready", "off", "простой > 1 с"), ("inf", "err", "таймаут"), ("err", "load", "сброс")],
    size=(960, 460))

stm("9 Состояния: трек", "Состояния трека человека в процессоре", {
    "init": ("", [], 60, 80),
    "new": ("Новый", [], 30, 150),
    "act": ("Подтверждён", ["do / проверка зон и линий"], 360, 140),
    "lost": ("Потерян", ["do / прогноз положения"], 360, 360),
    "del": ("Удалён", [], 30, 370),
    "final": ("", [], 92, 490),
}, [("init", "new", "новая детекция"), ("new", "act", "найден 3 кадра подряд"), ("new", "del", "пропал"),
    ("act", "act", "найден снова /<br>уточнить положение"), ("act", "lost", "нет детекции"),
    ("lost", "act", "сопоставлен"), ("lost", "del", "нет детекции > 2 с"), ("del", "final", "")],
    size=(860, 560))

stm("10 Состояния: видеокодер", "Состояния видеокодера", {
    "init": ("", [], 60, 70),
    "idle": ("Простой", [], 30, 130),
    "setup": ("Инициализация", ["entry / кодек, битрейт"], 300, 120),
    "enc": ("Кодирование", ["do / сжатие кадров H.265"], 300, 300),
    "ifr": ("Опорный кадр", [], 620, 300),
    "drop": ("Пропуск кадра", [], 320, 480),
}, [("init", "idle", ""), ("idle", "setup", "открыть поток"), ("setup", "enc", "параметры заданы"),
    ("enc", "ifr", "раз в 2 с / запрос"), ("ifr", "enc", "опорный кадр готов"), ("enc", "drop", "выходной буфер полон"),
    ("drop", "enc", "буфер освобождён"), ("enc", "idle", "закрыть поток")], size=(860, 580))

stm("11 Состояния: Ethernet", "Состояния контроллера Ethernet", {
    "init": ("", [], 60, 70),
    "down": ("Нет связи", [], 30, 130),
    "neg": ("Согласование", ["do / согласование скорости"], 330, 120),
    "init2": ("", [], 300, 300),
    "i": ("Ожидание", [], 340, 340),
    "tx": ("Передача", [], 680, 340),
    "rx": ("Приём", [], 340, 500),
}, [("init", "down", ""), ("down", "neg", "кабель подключён"), ("neg", "i", "скорость согласована"),
    ("init2", "i", ""), ("i", "tx", "пакет в очереди"), ("tx", "i", "отправлен / прерывание"),
    ("i", "rx", "пакет из сети"), ("rx", "i", "в память / прерывание"), ("lnk", "down", "кабель отключён")],
    size=(920, 640), composites=[("lnk", "Связь есть", 270, 260, 600, 340)])

stm("12 Состояния: питание", "Состояния блока управления питанием", {
    "init": ("", [], 60, 70),
    "norm": ("Нормальный режим", ["do / процессор 1,6 ГГц, нейропроцессор включён"], 30, 130),
    "low": ("Энергосбережение", ["do / анализ 5 кадр/с, 2 ядра процессора"], 420, 130),
    "thr": ("Троттлинг", ["do / частоты снижены на 30 %"], 40, 340),
    "sleep": ("Сон", ["do / всё отключено, кроме блока питания"], 420, 340),
}, [("init", "norm", ""), ("norm", "low", "людей нет"), ("low", "norm", "человек обнаружен"),
    ("norm", "thr", "T > 95 °C"), ("thr", "norm", "T < 85 °C"), ("low", "sleep", "команда сна"),
    ("sleep", "norm", "пробуждение")], size=(800, 460))

# ======================================================================
# 13-16. SEQUENCE
# ======================================================================
S_LL = ("shape=umlLifeline;perimeter=lifelinePerimeter;whiteSpace=wrap;html=1;container=0;collapsible=0;"
        "recursiveResize=0;outlineConnect=0;size=46;fontSize=11;")
S_LLA = S_LL + "participant=umlActor;verticalAlign=top;"
S_MSG = "html=1;verticalAlign=bottom;endArrow=block;endFill=1;fontSize=11;"
S_SIG = "html=1;verticalAlign=bottom;endArrow=open;dashed=1;fontSize=11;"
S_FRAG = "shape=umlFrame;whiteSpace=wrap;html=1;width=50;height=20;fontSize=11;fillColor=none;"


def seq(name, tag, parts, steps, gap=150):
    """parts: [(key, label, is_actor)]; steps: ('m'|'s'|'self', a, b, text) | ('frag', kind, guard, [k1,k2]) |
    ('sep', guard) | ('end',)"""
    p = Page(name)
    x0 = 30
    X = {k: x0 + 90 + i * gap for i, (k, _, _) in enumerate(parts)}
    y = 145
    rows = []
    stack = []

    def span(f, depth):
        _, _, _, (k1, k2) = f
        return min(X[k1], X[k2]) - 75 + depth * 8, max(X[k1], X[k2]) + 75 - depth * 8

    for st in steps:
        if st[0] in ("m", "s"):
            rows.append((st, y)); y += 36
        elif st[0] == "self":
            rows.append((st, y)); y += 46
        elif st[0] == "frag":
            stack.append((st, y)); y += 46
        elif st[0] == "sep":
            f, _ = stack[-1]
            rows.append((("sep", st[1], span(f, len(stack) - 1)), y + 6)); y += 46
        elif st[0] == "end":
            f, fy = stack.pop()
            rows.append((("fragbox", f, fy, y + 4, len(stack)), y)); y += 26
    H = y + 30
    W = max(X.values()) + 75 + 40
    p.frame(tag, 0, 0, W, H)
    for k, label, actor in parts:
        if actor:
            # актор: фигурка с именем снизу + пунктирная линия жизни
            p.v(label, X[k] - 12, 40, 24, 40, S_ACTOR + "fontSize=11;")
            p.line(X[k], 108, X[k], H - 10, "", "endArrow=none;dashed=1;html=1;")
        else:
            p.v(label, X[k] - 65, 50, 130, H - 60, S_LL)
    for st, yy in rows:
        kind = st[0]
        if kind in ("m", "s"):
            _, a, b, text = st
            sty = S_MSG if kind == "m" else S_SIG
            x1, x2 = X[a], X[b]
            x1 += 4 if x2 > x1 else -4
            p.line(x1, yy, x2, yy, text, sty)
        elif kind == "self":
            _, a, _, text = st
            i = p._id()
            p.cells.append(
                f'<mxCell id="{i}" value={quoteattr(text)} style={quoteattr(S_MSG + "align=left;spacingLeft=6;")} '
                f'edge="1" parent="1"><mxGeometry relative="1" as="geometry">'
                f'<mxPoint x="{X[a] + 4}" y="{yy}" as="sourcePoint"/><mxPoint x="{X[a] + 4}" y="{yy + 22}" '
                f'as="targetPoint"/><Array as="points"><mxPoint x="{X[a] + 40}" y="{yy}"/>'
                f'<mxPoint x="{X[a] + 40}" y="{yy + 22}"/></Array></mxGeometry></mxCell>')
        elif kind == "sep":
            _, guard, (fx1, fx2) = st
            p.line(fx1, yy - 14, fx2, yy - 14, "", "endArrow=none;dashed=1;html=1;")
            p.v(guard, fx1 + 8, yy - 12, 200, 18, "text;html=1;fontSize=11;align=left;fontStyle=2;")
        elif kind == "fragbox":
            _, f, fy, ey, depth = st
            _, fk, guard, _ = f
            fx1, fx2 = span(f, depth)
            p.v(fk, fx1, fy, fx2 - fx1, ey - fy, S_FRAG)
            p.v(f"[{guard}]", fx1 + 56, fy, 220, 20, "text;html=1;fontSize=11;align=left;fontStyle=2;")
    pages.append(p)


parts = [("sensor", "Видеосенсор", True), ("csi", "Приёмник<br>видео", False),
         ("ddrc", "Контроллер<br>памяти", False), ("isp", "Обработчик<br>изображения", False), ("npu", "Нейро-<br>процессор", False),
         ("cpu", "Процессор", False), ("g2d", "Блок наложения<br>рамок", False),
         ("vpu", "Видеокодер", False), ("eth", "Контроллер<br>Ethernet", False),
         ("vms", "Сервер видео-<br>наблюдения", True)]
GAP = 150
X0 = 70
seq("13 Последовательность: кадр", "Последовательность обработки одного кадра", parts, [
    ("frag", "loop", "каждый кадр, раз в 33 мс", ["sensor", "vms"]),
    ("m", "sensor", "csi", "RAW-кадр (MIPI)"),
    ("m", "csi", "ddrc", "запись RAW"),
    ("s", "csi", "isp", "прерывание «кадр принят»"),
    ("m", "isp", "ddrc", "чтение RAW"),
    ("m", "isp", "ddrc", "запись кадра 4 Мп и копии 640x640"),
    ("frag", "par", "детекция", ["isp", "vms"]),
    ("s", "isp", "npu", "кадр готов"),
    ("m", "npu", "ddrc", "чтение кадра 640x640"),
    ("m", "npu", "ddrc", "запись рамок людей"),
    ("s", "npu", "cpu", "прерывание «люди найдены»"),
    ("self", "cpu", None, "трекинг, анализ зон"),
    ("m", "cpu", "g2d", "рамки и ID"),
    ("sep", "[видео]"),
    ("m", "g2d", "ddrc", "рамки поверх кадра"),
    ("s", "isp", "vpu", "кадр готов"),
    ("m", "vpu", "ddrc", "чтение кадра / запись H.265"),
    ("s", "vpu", "eth", "поток готов"),
    ("m", "eth", "ddrc", "чтение H.265"),
    ("m", "eth", "vms", "видеопоток (RTSP)"),
    ("end",),
    ("end",),
], gap=GAP)

seq("14 Последовательность: тревога", "Последовательность действий при тревоге", [
    ("cpu", "Процессор", False), ("gpio", "Выход тревоги<br>(GPIO)", False),
    ("eth", "Контроллер<br>Ethernet", False), ("ddrc", "Контроллер<br>памяти", False),
    ("sdc", "Контроллер<br>microSD", False), ("vms", "Сервер видео-<br>наблюдения", True), ("op", "Оператор", True)], [
    ("self", "cpu", None, "человек в зоне [зона активна]"),
    ("frag", "par", "реле", ["cpu", "op"]),
    ("m", "cpu", "gpio", "включить реле"),
    ("sep", "[событие]"),
    ("m", "cpu", "eth", "событие ONVIF/MQTT"),
    ("m", "eth", "vms", "событие тревоги"),
    ("m", "vms", "op", "уведомление"),
    ("sep", "[архив]"),
    ("m", "cpu", "sdc", "записать предзапись 5 с"),
    ("m", "sdc", "ddrc", "чтение буфера H.265"),
    ("self", "sdc", None, "запись на microSD"),
    ("end",),
    ("m", "op", "vms", "подтверждение"),
    ("m", "vms", "eth", "подтверждение"),
    ("s", "eth", "cpu", "прерывание"),
    ("m", "cpu", "gpio", "выключить реле"),
])

seq("15 Последовательность: загрузка", "Последовательность защищённой загрузки", [
    ("rom", "Загрузочное<br>ПЗУ", False), ("sec", "Блок<br>безопасности", False),
    ("qspi", "Контроллер<br>Flash-памяти", False), ("ddrc", "Контроллер<br>памяти", False),
    ("cpu", "Процессор", False), ("npu", "Нейро-<br>процессор", False),
    ("i2c", "Контроллер<br>I2C", False), ("eth", "Контроллер<br>Ethernet", False)], [
    ("m", "rom", "qspi", "чтение загрузчика"),
    ("m", "rom", "sec", "проверить подпись"),
    ("frag", "alt", "подпись верна", ["rom", "eth"]),
    ("s", "sec", "rom", "OK"),
    ("m", "rom", "ddrc", "инициализация LPDDR4"),
    ("m", "rom", "cpu", "старт загрузчика"),
    ("m", "cpu", "qspi", "чтение ОС и нейросети"),
    ("m", "cpu", "sec", "проверить подписи"),
    ("s", "sec", "cpu", "OK"),
    ("m", "cpu", "npu", "загрузить нейросеть"),
    ("m", "cpu", "i2c", "настроить сенсор"),
    ("m", "cpu", "eth", "поднять сеть"),
    ("sep", "[подпись неверна]"),
    ("s", "sec", "rom", "ошибка"),
    ("self", "rom", None, "безопасный режим"),
    ("end",),
])

seq("16 Последовательность: настройка", "Последовательность настройки зон", [
    ("u", "Инсталлятор", True), ("eth", "Контроллер<br>Ethernet", False),
    ("cpu", "Процессор", False), ("npu", "Нейро-<br>процессор", False), ("isp", "Обработчик<br>изображения", False),
    ("qspi", "Контроллер<br>Flash-памяти", False)], [
    ("m", "u", "eth", "HTTPS: зоны, линии, порог"),
    ("s", "eth", "cpu", "прерывание"),
    ("self", "cpu", None, "проверка параметров"),
    ("frag", "alt", "параметры верны", ["u", "qspi"]),
    ("m", "cpu", "npu", "порог уверенности"),
    ("m", "cpu", "isp", "параметры изображения"),
    ("m", "cpu", "qspi", "сохранить во Flash"),
    ("m", "cpu", "eth", "OK"),
    ("m", "eth", "u", "OK"),
    ("sep", "[ошибка]"),
    ("m", "cpu", "eth", "ошибка"),
    ("m", "eth", "u", "ошибка"),
    ("end",),
])

# ======================================================================
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "diagrams.drawio")
with open(out, "w", encoding="utf-8") as f:
    f.write('<mxfile host="app.diagrams.net">' + "".join(pg.xml(i) for i, pg in enumerate(pages)) + "</mxfile>")
print("written", out, "pages:", len(pages))
