#!/usr/bin/env python3
import os
import re
import struct
import sys
import urllib.request

ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_PATH = os.path.join(ROOT_DIR, "os", "usr", "share", "bible", "bible.bin")
BSB_URL = "https://bereanbible.com/bsb.txt"

BOOKS = [
    ("Genesis", 0), ("Exodus", 0), ("Leviticus", 0), ("Numbers", 0), ("Deuteronomy", 0),
    ("Joshua", 0), ("Judges", 0), ("Ruth", 0), ("1 Samuel", 0), ("2 Samuel", 0),
    ("1 Kings", 0), ("2 Kings", 0), ("1 Chronicles", 0), ("2 Chronicles", 0), ("Ezra", 0),
    ("Nehemiah", 0), ("Esther", 0), ("Job", 0), ("Psalms", 0), ("Proverbs", 0),
    ("Ecclesiastes", 0), ("Song of Solomon", 0), ("Isaiah", 0), ("Jeremiah", 0), ("Lamentations", 0),
    ("Ezekiel", 0), ("Daniel", 0), ("Hosea", 0), ("Joel", 0), ("Amos", 0),
    ("Obadiah", 0), ("Jonah", 0), ("Micah", 0), ("Nahum", 0), ("Habakkuk", 0),
    ("Zephaniah", 0), ("Haggai", 0), ("Zechariah", 0), ("Malachi", 0),
    ("Matthew", 1), ("Mark", 1), ("Luke", 1), ("John", 1), ("Acts", 1),
    ("Romans", 1), ("1 Corinthians", 1), ("2 Corinthians", 1), ("Galatians", 1), ("Ephesians", 1),
    ("Philippians", 1), ("Colossians", 1), ("1 Thessalonians", 1), ("2 Thessalonians", 1), ("1 Timothy", 1),
    ("2 Timothy", 1), ("Titus", 1), ("Philemon", 1), ("Hebrews", 1), ("James", 1),
    ("1 Peter", 1), ("2 Peter", 1), ("1 John", 1), ("2 John", 1), ("3 John", 1),
    ("Jude", 1), ("Revelation", 1),
]

ALIASES = {
    "Psalm": "Psalms",
    "Song of Songs": "Song of Solomon",
    "Canticles": "Song of Solomon",
}


def to_ascii(s):
    rep = {
        "\u2018": "'", "\u2019": "'", "\u201c": '"', "\u201d": '"',
        "\u2014": " - ", "\u2013": "-", "\u2026": "...", "\u00a0": " ",
        "\u2022": "*", "\ufeff": "",
    }
    for k, v in rep.items():
        s = s.replace(k, v)
    out = "".join(ch if 32 <= ord(ch) <= 126 else "" for ch in s)
    return re.sub(r"  +", " ", out).strip()


def load_source(path_arg):
    if path_arg:
        with open(path_arg, "r", encoding="utf-8", errors="ignore") as f:
            return f.read(), os.path.splitext(os.path.basename(path_arg))[0].upper()
    req = urllib.request.Request(BSB_URL, headers={"User-Agent": "PocketOS-Bible/1.0"})
    with urllib.request.urlopen(req, timeout=30) as resp:
        return resp.read().decode("utf-8", errors="ignore"), "Berean Standard Bible (BSB)"


def main():
    src_path = sys.argv[1] if len(sys.argv) > 1 else None
    out_path = sys.argv[2] if len(sys.argv) > 2 else OUT_PATH
    text, trans_label = load_source(src_path)

    book_index = {name: i for i, (name, _) in enumerate(BOOKS)}
    chapters = [{} for _ in BOOKS]
    verse_pat = re.compile(r"^(.+?)\s+(\d+):(\d+)\t(.*)$")
    total_verses = 0

    for line in text.splitlines():
        line = line.lstrip("\ufeff").rstrip("\r\n")
        m = verse_pat.match(line)
        if not m:
            continue
        bname = ALIASES.get(m.group(1).strip(), m.group(1).strip())
        if bname not in book_index:
            continue
        bi = book_index[bname]
        ch = int(m.group(2))
        vs = int(m.group(3))
        vt = to_ascii(m.group(4))
        if not vt:
            continue
        chapters[bi].setdefault(ch, []).append(f"{vs} {vt}")
        total_verses += 1

    book_meta = []
    chap_blobs = []
    for bi, (bname, test) in enumerate(BOOKS):
        cnums = sorted(chapters[bi].keys())
        cstart = len(chap_blobs)
        for cn in cnums:
            blob = ("\n\n".join(chapters[bi][cn]) + "\n").encode("ascii")
            chap_blobs.append(blob)
        book_meta.append((bname, cstart, len(cnums), test))

    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    header_sz = 64
    book_tbl_sz = len(book_meta) * 32
    chap_tbl_sz = len(chap_blobs) * 8
    data_off = header_sz + book_tbl_sz + chap_tbl_sz

    with open(out_path, "wb") as f:
        trans_b = trans_label.encode("ascii", errors="ignore")[:51]
        f.write(struct.pack("<4sII52s", b"RP2B", len(book_meta), len(chap_blobs), trans_b))
        for bname, cstart, ccnt, test in book_meta:
            f.write(struct.pack("<24sHHI", bname.encode("ascii")[:23], cstart, ccnt, test))
        cur = data_off
        for blob in chap_blobs:
            f.write(struct.pack("<II", cur, len(blob)))
            cur += len(blob)
        for blob in chap_blobs:
            f.write(blob)

    sz_kb = os.path.getsize(out_path) / 1024.0
    print(f"Built {out_path}: {len(book_meta)} books, {len(chap_blobs)} chapters, {total_verses} verses ({sz_kb:.1f} KB)")
    assert len(book_meta) == 66 and len(chap_blobs) == 1189 and total_verses > 30000


if __name__ == "__main__":
    main()
