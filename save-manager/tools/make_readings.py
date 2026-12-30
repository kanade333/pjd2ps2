"""Makes src/Core/readings.gz, the table with which kanji are read, from two free dictionaries of the EDRDG:
  python -I -X utf8 tools/make_readings.py JMdict_e.gz kanjidic2.xml.gz        (https://www.edrdg.org, licence CC BY-SA 4.0: see EDRDG.txt)
One line for each word: word <tab> its readings, the most usual one first, separated by "/" <tab> 1, 5 or i if it changes its end (verbs, adjectives).
One line for each kanji: "=" kanji <tab> how it is read inside a word <tab> how it is read alone."""
import collections, gzip, re, sys, xml.etree.ElementTree as X
KANJI = re.compile("[\u3400-\u4dbf\u4e00-\u9fff\uf900-\ufaff\u3005\u3006]"); MAX = 8
def hira(t): return "".join(chr(ord(c) - 0x60) if "\u30a1" <= c <= "\u30f6" else c for c in t)
def rang(l):                                                     # the smaller, the more usual
    r = 99
    for p in l:
        r = min(r, int(p[2:]) if p.startswith("nf") else {"ichi1": 20, "news1": 24, "spec1": 24, "gai1": 24, "ichi2": 50, "news2": 50, "spec2": 50, "gai2": 50}.get(p, 99))
    return r
def genre(sens):
    for p in sens:
        if "ichidan" in p.lower(): return "1"
        if "godan" in p.lower() and "aru" not in p.lower(): return "5"
        if p.startswith("adjective (keiyoushi)"): return "i"
    return ""
mots = collections.defaultdict(list)
for _, e in X.iterparse(gzip.open(sys.argv[1])):
    if e.tag != "entry": continue
    sens = [p.text or "" for p in e.iter("pos")]; g = genre(sens[:3]); lit = []
    for r in e.findall("r_ele"):
        inf = " ".join(i.text or "" for i in r.findall("re_inf"))
        if r.find("re_nokanji") is not None or "outdated" in inf or "irregular" in inf or "search" in inf: continue
        lit.append((r.findtext("reb"), {x.text for x in r.findall("re_restr")}, rang([p.text for p in r.findall("re_pri")])))
    for k in e.findall("k_ele"):
        m = k.findtext("keb"); inf = " ".join(i.text or "" for i in k.findall("ke_inf"))
        if not KANJI.search(m) or len(m) > MAX or "search" in inf or "irregular" in inf: continue
        kr = rang([p.text for p in k.findall("ke_pri")]) + (30 if "rare" in inf or "outdated" in inf else 0)
        for n, (b, seul, rr) in enumerate(lit):
            if seul and m not in seul: continue
            mots[m].append((min(kr, 99) + min(rr, 99) + n * 3, hira(b), g))
    e.clear()
L = []
for m, l in mots.items():
    l.sort(); vus, g = [], ""
    for s, b, x in l:
        if b in vus: continue
        if vus and (s > l[0][0] + 60 or len(vus) == 3): break
        if not vus: g = x
        vus.append(b)
    L.append((m, "/".join(vus), g))
C = []
for _, e in X.iterparse(gzip.open(sys.argv[2])):
    if e.tag != "character": continue
    k = e.findtext("literal"); on = [hira(r.text) for r in e.iter("reading") if r.get("r_type") == "ja_on"]; kun = [r.text.strip("-").split(".")[0] for r in e.iter("reading") if r.get("r_type") == "ja_kun"]
    if on or kun: C.append((k, (on or kun)[0].strip("-"), (kun or on)[0].strip("-")))
    e.clear()
t = "\n".join(["\t".join(x).rstrip("\t") for x in sorted(L)] + ["=" + "\t".join(x) for x in sorted(C)]) + "\n"
with open("src/Core/readings.gz", "wb") as f:
    with gzip.GzipFile(filename="", fileobj=f, mode="wb", compresslevel=9, mtime=0) as z: z.write(t.encode("utf-8"))
print(len(L), "words,", len(C), "kanji,", len(t.encode()), "bytes,", len(open("src/Core/readings.gz", "rb").read()), "compressed")
