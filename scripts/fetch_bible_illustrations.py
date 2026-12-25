#!/usr/bin/env python3
import io
import json
import os
import sys
import time
import urllib.parse
import urllib.request
from concurrent.futures import ThreadPoolExecutor, as_completed
from PIL import Image, ImageOps

ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(ROOT_DIR, "os", "usr", "share", "bible", "illus")
HEADER_PATH = os.path.join(ROOT_DIR, "ui", "bible_illus.h")
UA = "PocketOS-Bible/1.0 (https://github.com/pocketos; public-domain-wood-engravings)"

PLATES = [
    ("File:001.The Creation of Light.jpg", "The Creation of Light", "Gustave Dore, 1866", 0, 1, 1),
    ("File:002.The Creation of Eve.jpg", "The Creation of Eve", "Gustave Dore, 1866", 0, 2, 2),
    ("File:003.Adam and Eve Are Driven out of Eden.jpg", "Driven Out of Eden", "Gustave Dore, 1866", 0, 3, 3),
    ("File:004.Cain and Abel Offer Their Sacrifices.jpg", "Cain and Abel", "Gustave Dore, 1866", 0, 4, 5),
    ("File:007.The Great Flood.jpg", "The Great Flood", "Gustave Dore, 1866", 0, 6, 7),
    ("File:008.A Dove Is Sent Forth from the Ark.jpg", "The Dove Sent from the Ark", "Gustave Dore, 1866", 0, 8, 10),
    ("File:010.The Tower of Babel.jpg", "The Tower of Babel", "Gustave Dore, 1866", 0, 11, 11),
    ("File:011.Abraham Goes to the Land of Canaan.jpg", "Abraham Journeys to Canaan", "Gustave Dore, 1866", 0, 12, 17),
    ("File:012.Abraham and the Three Angels.jpg", "Abraham and the Three Angels", "Gustave Dore, 1866", 0, 18, 21),
    ("File:016.The Testing of Abraham's Faith.jpg", "The Trial of Abraham's Faith", "Gustave Dore, 1866", 0, 22, 27),
    ("File:021.Jacob's Dream.jpg", "Jacob's Dream at Bethel", "Gustave Dore, 1866", 0, 28, 31),
    ("File:024.Jacob Wrestles with the Angel.jpg", "Jacob Wrestles with the Angel", "Gustave Dore, 1866", 0, 32, 36),
    ("File:026.Joseph Is Sold by His Brothers.jpg", "Joseph Sold by His Brothers", "Gustave Dore, 1866", 0, 37, 40),
    ("File:027.Joseph Interprets Pharaoh's Dream.jpg", "Joseph Before Pharaoh", "Gustave Dore, 1866", 0, 41, 50),
    ("File:031.The Finding of Moses.jpg", "The Finding of Moses", "Gustave Dore, 1866", 1, 1, 6),
    ("File:032.Moses and Aaron Appear before Pharaoh.jpg", "Moses and Aaron Before Pharaoh", "Gustave Dore, 1866", 1, 7, 13),
    ("File:037.The Egyptians Drown in the Sea.jpg", "Crossing of the Red Sea", "Gustave Dore, 1866", 1, 14, 16),
    ("File:041.Moses Strikes the Rock at Horeb.jpg", "Moses Strikes the Rock", "Gustave Dore, 1866", 1, 17, 18),
    ("File:038.The Giving of the Law on Mount Sinai.jpg", "The Law on Mount Sinai", "Gustave Dore, 1866", 1, 19, 31),
    ("File:039.Moses Comes Down from Mount Sinai.jpg", "Moses Descending Mount Sinai", "Gustave Dore, 1866", 1, 32, 40),
    ("File:042.The Bronze Serpent.jpg", "The Bronze Serpent", "Gustave Dore, 1866", 3, 1, 36),
    ("File:044. The Israelites Cross the Jordan River.jpg", "Crossing the Jordan River", "Gustave Dore, 1866", 5, 1, 5),
    ("File:046.The Walls of Jericho Fall Down.jpg", "The Walls of Jericho", "Gustave Dore, 1866", 5, 6, 24),
    ("File:054.Gideon Chooses 300 Soldiers.jpg", "Gideon Chooses 300 Men", "Gustave Dore, 1866", 6, 1, 12),
    ("File:060.Samson Slays a Lion.jpg", "Samson and the Lion", "Gustave Dore, 1866", 6, 13, 21),
    ("File:069.Ruth and Boaz.jpg", "Ruth and Boaz", "Gustave Dore, 1866", 7, 1, 4),
    ("File:071A.David Slays Goliath.jpg", "David and Goliath", "Gustave Dore, 1866", 8, 1, 17),
    ("File:073A.David and Jonathan.jpg", "David and Jonathan", "Gustave Dore, 1866", 8, 18, 31),
    ("File:081.David Mourns the Death of Absalom.jpg", "David Mourns Absalom", "Gustave Dore, 1866", 9, 1, 24),
    ("File:084.The Judgment of Solomon.jpg", "The Judgment of Solomon", "Gustave Dore, 1866", 10, 1, 16),
    ("File:091.Elijah Is Nourished by an Angel.jpg", "Elijah Fed by an Angel", "Gustave Dore, 1866", 10, 17, 22),
    ("File:095.Elijah Ascends to Heaven in a Chariot of Fire.jpg", "Elijah's Chariot of Fire", "Gustave Dore, 1866", 11, 1, 25),
    ("File:085.Cedars Are Cut Down for the Jerusalem Temple.jpg", "Building the Temple", "Gustave Dore, 1866", 12, 1, 29),
    ("File:086.Solomon Receives the Queen of Sheba.jpg", "Solomon and the Queen of Sheba", "Gustave Dore, 1866", 13, 1, 36),
    ("File:107.Ezra Kneels in Prayer.jpg", "Ezra in Prayer", "Gustave Dore, 1866", 14, 1, 10),
    ("File:108.Nehemiah Views the Ruins of Jerusalem's Walls.jpg", "Nehemiah Views Jerusalem", "Gustave Dore, 1866", 15, 1, 13),
    ("File:115.Esther Before the King.jpg", "Esther Before the King", "Gustave Dore, 1866", 16, 1, 10),
    ("File:119.Job Speaks with His Friends.jpg", "Job and His Friends", "Gustave Dore, 1866", 17, 1, 42),
    ("File:023.Jacob Prays for Protection.jpg", "A Psalm of Prayer and Trust", "Gustave Dore, 1866", 18, 1, 150),
    ("File:087.King Solomon in Old Age.jpg", "The Wisdom of Solomon", "Gustave Dore, 1866", 19, 1, 31),
    ("File:120.The Prophet Isaiah.jpg", "The Prophet Isaiah", "Gustave Dore, 1866", 22, 1, 66),
    ("File:123.The Prophet Jeremiah.jpg", "The Prophet Jeremiah", "Gustave Dore, 1866", 23, 1, 52),
    ("File:124.People Mourn over the Destruction of Jerusalem.jpg", "Lament over Jerusalem", "Gustave Dore, 1866", 24, 1, 5),
    ("File:127.Ezekiel’s Vision of the Valley of Dry Bones.jpg", "The Valley of Dry Bones", "Gustave Dore, 1866", 25, 1, 48),
    ("File:129.Shadrach, Meshach and Abednego in the Furnace.jpg", "The Fiery Furnace", "Gustave Dore, 1866", 26, 1, 4),
    ("File:130.Daniel Interprets the Writing on the Wall.jpg", "The Writing on the Wall", "Gustave Dore, 1866", 26, 5, 5),
    ("File:131.Daniel in the Lions' Den.jpg", "Daniel in the Lions' Den", "Gustave Dore, 1866", 26, 6, 12),
    ("File:136.The Prophet Amos.jpg", "The Prophet Amos", "Gustave Dore, 1866", 29, 1, 9),
    ("File:137.Jonah Is Spewed Forth by the Whale.jpg", "Jonah and the Great Fish", "Gustave Dore, 1866", 31, 1, 4),
    ("File:139.Micah Exhorts the Israelites to Repent.jpg", "The Prophet Micah", "Gustave Dore, 1866", 32, 1, 7),
    ("File:140.Zechariah's Vision of Four Chariots.jpg", "Vision of the Four Chariots", "Gustave Dore, 1866", 37, 1, 14),
    ("File:The Birth of Jesus.jpg", "The Nativity", "Gustave Dore, 1866", 39, 1, 2),
    ("File:Gustave Dore - John the Baptist baptizes Jesus.jpg", "The Baptism of Jesus", "Gustave Dore, 1866", 39, 3, 4),
    ("File:Dore Bible Sermon on the Mount.jpg", "The Sermon on the Mount", "Gustave Dore, 1866", 39, 5, 13),
    ("File:Jesus walks on the sea.jpg", "Jesus Walks on the Sea", "Gustave Dore, 1866", 39, 14, 16),
    ("File:Gustave Dore - The Transfiguration.jpg", "The Transfiguration", "Gustave Dore, 1866", 39, 17, 20),
    ("File:Gustave Doré - Christ's Entry into Jerusalem.jpg", "Entry into Jerusalem", "Gustave Dore, 1866", 39, 21, 25),
    ("File:Jesus and the disciples at the Last Supper.jpg", "The Last Supper", "Gustave Dore, 1866", 39, 26, 26),
    ("File:Crucifixiondarkness.jpg", "Darkness at Calvary", "Gustave Dore, 1866", 39, 27, 28),
    ("File:JesusCalmingtheTempestDore.jpg", "Calming the Tempest", "Gustave Dore, 1866", 40, 1, 16),
    ("File:Gustave Dore - The Annunciation.jpg", "The Annunciation", "Gustave Dore, 1866", 41, 1, 1),
    ("File:Le retour de l'enfant prodigue, par Gustave Doré.jpg", "Return of the Prodigal Son", "Gustave Dore, 1866", 41, 2, 24),
    ("File:Marriage at Cana engraving by Gustave Doré.jpg", "The Marriage at Cana", "Gustave Dore, 1866", 42, 1, 3),
    ("File:Jesus asks the Samaritan woman for a draft from the well.jpg", "The Woman at the Well", "Gustave Dore, 1866", 42, 4, 12),
    ("File:DoreJesusPrayingintheGarden.jpg", "Agony in Gethsemane", "Gustave Dore, 1866", 42, 13, 21),
    ("File:Gusta Dore - The Ascension.jpg", "The Ascension", "Gustave Dore, 1866", 43, 1, 1),
    ("File:Schnorr von Carolsfeld Bibel in Bildern 1860 226.png", "Pentecost", "J. Schnorr von Carolsfeld, 1860", 43, 2, 8),
    ("File:DoreStPaulPreachingtotheThessalonians.jpg", "St. Paul Preaching", "Gustave Dore, 1866", 43, 9, 28),
    ("File:St Paul in prison.jpg", "St. Paul in Prison", "Gustave Dore, 1866", 44, 1, 16),
    ("File:Gustave Doré - St. John's vision of death.jpg", "Vision of St. John", "Gustave Dore, 1866", 65, 1, 20),
    ("File:Schnorr von Carolsfeld Bibel in Bildern 1860 240.png", "The New Jerusalem", "J. Schnorr von Carolsfeld, 1860", 65, 21, 22),
]


def fetch_json(url):
    for attempt in range(4):
        try:
            req = urllib.request.Request(url, headers={"User-Agent": UA})
            with urllib.request.urlopen(req, timeout=25) as r:
                return json.loads(r.read().decode("utf-8"))
        except Exception:
            time.sleep(1.0 * (attempt + 1))
    return {}


def resolve_urls(titles):
    urls = {}
    batch = 25
    for i in range(0, len(titles), batch):
        chunk = titles[i:i + batch]
        q = urllib.parse.quote("|".join(chunk))
        api = f"https://commons.wikimedia.org/w/api.php?action=query&prop=imageinfo&iiprop=url&iiurlwidth=640&titles={q}&format=json"
        data = fetch_json(api)
        norm = {}
        for n in data.get("query", {}).get("normalized", []):
            norm[n["to"]] = n["from"]
        for pg in data.get("query", {}).get("pages", {}).values():
            t = pg.get("title", "")
            orig = norm.get(t, t)
            ii = pg.get("imageinfo")
            if ii:
                u = ii[0].get("thumburl") or ii[0].get("url")
                if u:
                    urls[orig] = u
                    urls[t] = u
        time.sleep(0.2)
    return urls


def download_plate(idx, url, dst_path):
    if os.path.exists(dst_path) and os.path.getsize(dst_path) > 4096:
        return idx, True
    for attempt in range(5):
        try:
            req = urllib.request.Request(url, headers={"User-Agent": UA})
            with urllib.request.urlopen(req, timeout=25) as r:
                raw = r.read()
            im = Image.open(io.BytesIO(raw)).convert("L")
            im = ImageOps.autocontrast(im, cutoff=1)
            im.thumbnail((286, 386), Image.Resampling.LANCZOS)
            im.save(dst_path, "JPEG", quality=84, optimize=True)
            return idx, True
        except Exception:
            time.sleep(1.2 * (attempt + 1))
    return idx, False


def esc_c(s):
    return s.replace("\\", "\\\\").replace('"', '\\"')


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    titles = [p[0] for p in PLATES]
    urls = resolve_urls(titles)
    results = {}

    with ThreadPoolExecutor(max_workers=3) as ex:
        futs = []
        for idx, p in enumerate(PLATES):
            u = urls.get(p[0])
            if not u:
                print(f"MISSING URL: {p[0]}", file=sys.stderr)
                continue
            fname = f"p{idx + 1:03d}.jpg"
            dst = os.path.join(OUT_DIR, fname)
            futs.append(ex.submit(download_plate, idx, u, dst))
        for f in as_completed(futs):
            idx, ok = f.result()
            results[idx] = ok
            if not ok:
                print(f"FAILED DOWNLOAD: {PLATES[idx][0]}", file=sys.stderr)

    good = []
    for idx, p in enumerate(PLATES):
        fname = f"p{idx + 1:03d}.jpg"
        dst = os.path.join(OUT_DIR, fname)
        if os.path.exists(dst) and os.path.getsize(dst) > 4096:
            good.append((fname, p[1], p[2], p[3], p[4], p[5]))

    lines = [
        "#ifndef BIBLE_ILLUS_H",
        "#define BIBLE_ILLUS_H",
        "",
        "typedef struct {",
        "    const char *file;",
        "    const char *title;",
        "    const char *artist;",
        "    int book;",
        "    int ch_start;",
        "    int ch_end;",
        "} BibleIllus;",
        "",
        f"#define BIBLE_ILLUS_COUNT {len(good)}",
        "static const BibleIllus BIBLE_ILLUS[BIBLE_ILLUS_COUNT] = {",
    ]
    for fname, title, artist, bk, cs, ce in good:
        lines.append(f'    {{ "{esc_c(fname)}", "{esc_c(title)}", "{esc_c(artist)}", {bk}, {cs}, {ce} }},')
    lines.extend(["};", "", "#endif", ""])

    with open(HEADER_PATH, "w", encoding="utf-8") as f:
        f.write("\n".join(lines))

    total_kb = sum(os.path.getsize(os.path.join(OUT_DIR, g[0])) for g in good) / 1024.0
    print(f"Fetched {len(good)}/{len(PLATES)} plates ({total_kb:.1f} KB) -> {HEADER_PATH}")
    return 0 if len(good) >= 60 else 1


if __name__ == "__main__":
    sys.exit(main())
