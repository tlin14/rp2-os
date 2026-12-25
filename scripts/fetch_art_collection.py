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
OUT_DIR = os.path.join(ROOT_DIR, "os", "usr", "share", "art")
HEADER_PATH = os.path.join(ROOT_DIR, "ui", "art_catalog.h")
UA = "PocketOS-ArtWall/1.0 (https://github.com/pocketos; educational-handheld-gallery)"

CANDIDATES = [
    ("Mona Lisa", "Mona Lisa", "Leonardo da Vinci", "1503"),
    ("The Starry Night", "The Starry Night", "Vincent van Gogh", "1889"),
    ("Girl with a Pearl Earring", "Girl with a Pearl Earring", "Johannes Vermeer", "1665"),
    ("The Great Wave off Kanagawa", "The Great Wave off Kanagawa", "Katsushika Hokusai", "1831"),
    ("The Scream", "The Scream", "Edvard Munch", "1893"),
    ("The Birth of Venus", "The Birth of Venus", "Sandro Botticelli", "1485"),
    ("The Last Supper (Leonardo)", "The Last Supper", "Leonardo da Vinci", "1498"),
    ("The Kiss (Klimt)", "The Kiss", "Gustav Klimt", "1908"),
    ("American Gothic", "American Gothic", "Grant Wood", "1930"),
    ("Nighthawks (Hopper)", "Nighthawks", "Edward Hopper", "1942"),
    ("The Night Watch", "The Night Watch", "Rembrandt van Rijn", "1642"),
    ("Las Meninas", "Las Meninas", "Diego Velazquez", "1656"),
    ("Impression, Sunrise", "Impression, Sunrise", "Claude Monet", "1872"),
    ("Bridge over a Pond of Water Lilies", "Water Lilies and Japanese Bridge", "Claude Monet", "1899"),
    ("Wanderer above the Sea of Fog", "Wanderer above the Sea of Fog", "Caspar David Friedrich", "1818"),
    ("Liberty Leading the People", "Liberty Leading the People", "Eugene Delacroix", "1830"),
    ("The School of Athens", "The School of Athens", "Raphael", "1511"),
    ("The Creation of Adam", "The Creation of Adam", "Michelangelo", "1512"),
    ("The Garden of Earthly Delights", "The Garden of Earthly Delights", "Hieronymus Bosch", "1505"),
    ("A Sunday Afternoon on the Island of La Grande Jatte", "La Grande Jatte", "Georges Seurat", "1886"),
    ("Starry Night Over the Rhône", "Starry Night Over the Rhone", "Vincent van Gogh", "1888"),
    ("Café Terrace at Night", "Cafe Terrace at Night", "Vincent van Gogh", "1888"),
    ("Sunflowers (Van Gogh series)", "Sunflowers", "Vincent van Gogh", "1888"),
    ("Irises (painting)", "Irises", "Vincent van Gogh", "1889"),
    ("Almond Blossoms", "Almond Blossoms", "Vincent van Gogh", "1890"),
    ("Wheatfield with Crows", "Wheatfield with Crows", "Vincent van Gogh", "1890"),
    ("Bedroom in Arles", "Bedroom in Arles", "Vincent van Gogh", "1888"),
    ("The Potato Eaters", "The Potato Eaters", "Vincent van Gogh", "1885"),
    ("Whistler's Mother", "Whistler's Mother", "James McNeill Whistler", "1871"),
    ("Arnolfini Portrait", "Arnolfini Portrait", "Jan van Eyck", "1434"),
    ("The Swing (Fragonard)", "The Swing", "Jean-Honore Fragonard", "1767"),
    ("The Raft of the Medusa", "The Raft of the Medusa", "Theodore Gericault", "1819"),
    ("The Third of May 1808", "The Third of May 1808", "Francisco Goya", "1814"),
    ("Saturn Devouring His Son", "Saturn Devouring His Son", "Francisco Goya", "1823"),
    ("The Fighting Temeraire", "The Fighting Temeraire", "J. M. W. Turner", "1839"),
    ("Rain, Steam and Speed – The Great Western Railway", "Rain, Steam and Speed", "J. M. W. Turner", "1844"),
    ("Ophelia (painting)", "Ophelia", "John Everett Millais", "1852"),
    ("Lady with an Ermine", "Lady with an Ermine", "Leonardo da Vinci", "1490"),
    ("Bal du moulin de la Galette", "Bal du moulin de la Galette", "Pierre-Auguste Renoir", "1876"),
    ("Luncheon of the Boating Party", "Luncheon of the Boating Party", "Pierre-Auguste Renoir", "1881"),
    ("Le Déjeuner sur l'herbe", "Le Dejeuner sur l'herbe", "Edouard Manet", "1863"),
    ("A Bar at the Folies-Bergère", "A Bar at the Folies-Bergere", "Edouard Manet", "1882"),
    ("Olympia (Manet)", "Olympia", "Edouard Manet", "1863"),
    ("The Gleaners", "The Gleaners", "Jean-Francois Millet", "1857"),
    ("The Angelus (painting)", "The Angelus", "Jean-Francois Millet", "1859"),
    ("The Anatomy Lesson of Dr. Nicolaes Tulp", "Anatomy Lesson of Dr. Tulp", "Rembrandt van Rijn", "1632"),
    ("The Storm on the Sea of Galilee", "Storm on the Sea of Galilee", "Rembrandt van Rijn", "1633"),
    ("The Milkmaid (Vermeer)", "The Milkmaid", "Johannes Vermeer", "1658"),
    ("View of Delft", "View of Delft", "Johannes Vermeer", "1661"),
    ("The Art of Painting", "The Art of Painting", "Johannes Vermeer", "1668"),
    ("The Tower of Babel (Bruegel)", "The Tower of Babel", "Pieter Bruegel the Elder", "1563"),
    ("The Hunters in the Snow", "The Hunters in the Snow", "Pieter Bruegel the Elder", "1565"),
    ("The Harvesters (painting)", "The Harvesters", "Pieter Bruegel the Elder", "1565"),
    ("The Peasant Wedding", "The Peasant Wedding", "Pieter Bruegel the Elder", "1567"),
    ("The Hay Wain", "The Hay Wain", "John Constable", "1821"),
    ("The Blue Boy", "The Blue Boy", "Thomas Gainsborough", "1770"),
    ("Flaming June", "Flaming June", "Frederic Leighton", "1895"),
    ("The Sleeping Gypsy", "The Sleeping Gypsy", "Henri Rousseau", "1897"),
    ("The Dream (Rousseau)", "The Dream", "Henri Rousseau", "1910"),
    ("Composition VII", "Composition VII", "Wassily Kandinsky", "1913"),
    ("Yellow-Red-Blue", "Yellow-Red-Blue", "Wassily Kandinsky", "1925"),
    ("Broadway Boogie Woogie", "Broadway Boogie Woogie", "Piet Mondrian", "1943"),
    ("Composition with Red Blue and Yellow", "Composition II in Red, Blue, Yellow", "Piet Mondrian", "1930"),
    ("Nocturne in Black and Gold – The Falling Rocket", "Nocturne in Black and Gold", "James McNeill Whistler", "1875"),
    ("The Calling of Saint Matthew", "The Calling of Saint Matthew", "Caravaggio", "1600"),
    ("Judith Slaying Holofernes (Artemisia Gentileschi, Florence)", "Judith Slaying Holofernes", "Artemisia Gentileschi", "1620"),
    ("The Coronation of Napoleon", "The Coronation of Napoleon", "Jacques-Louis David", "1807"),
    ("The Death of Marat", "The Death of Marat", "Jacques-Louis David", "1793"),
    ("Oath of the Horatii", "Oath of the Horatii", "Jacques-Louis David", "1784"),
    ("Napoleon Crossing the Alps", "Napoleon Crossing the Alps", "Jacques-Louis David", "1801"),
    ("The Death of Socrates", "The Death of Socrates", "Jacques-Louis David", "1787"),
    ("The Ambassadors (Holbein)", "The Ambassadors", "Hans Holbein the Younger", "1533"),
    ("Primavera (Botticelli)", "Primavera", "Sandro Botticelli", "1482"),
    ("Sistine Madonna", "Sistine Madonna", "Raphael", "1512"),
    ("Bacchus and Ariadne", "Bacchus and Ariadne", "Titian", "1523"),
    ("Venus of Urbino", "Venus of Urbino", "Titian", "1534"),
    ("The Entombment of Christ (Caravaggio)", "The Entombment of Christ", "Caravaggio", "1604"),
    ("The Card Players", "The Card Players", "Paul Cezanne", "1895"),
    ("The Basket of Apples", "The Basket of Apples", "Paul Cezanne", "1893"),
    ("Mont Sainte-Victoire (Cézanne)", "Mont Sainte-Victoire", "Paul Cezanne", "1904"),
    ("Where Do We Come From? What Are We? Where Are We Going?", "Where Do We Come From?", "Paul Gauguin", "1897"),
    ("The Yellow Christ", "The Yellow Christ", "Paul Gauguin", "1889"),
    ("At the Moulin Rouge", "At the Moulin Rouge", "Henri de Toulouse-Lautrec", "1895"),
    ("Dance at Bougival", "Dance at Bougival", "Pierre-Auguste Renoir", "1883"),
    ("Paris Street; Rainy Day", "Paris Street; Rainy Day", "Gustave Caillebotte", "1877"),
    ("Les raboteurs de parquet", "The Floor Scrapers", "Gustave Caillebotte", "1875"),
    ("Breezing Up (A Fair Wind)", "Breezing Up (A Fair Wind)", "Winslow Homer", "1876"),
    ("Washington Crossing the Delaware (1851 painting)", "Washington Crossing the Delaware", "Emanuel Leutze", "1851"),
    ("The Oxbow", "The Oxbow", "Thomas Cole", "1836"),
    ("The Nightmare", "The Nightmare", "Henry Fuseli", "1781"),
    ("Black Square (painting)", "Black Square", "Kazimir Malevich", "1915"),
    ("The Ninth Wave", "The Ninth Wave", "Ivan Aivazovsky", "1850"),
    ("Barge Haulers on the Volga", "Barge Haulers on the Volga", "Ilya Repin", "1873"),
    ("Ivan the Terrible and His Son Ivan", "Ivan the Terrible and His Son", "Ilya Repin", "1885"),
    ("Bogatyrs (Vasnetsov)", "Bogatyrs", "Viktor Vasnetsov", "1898"),
    ("Morning in a Pine Forest", "Morning in a Pine Forest", "Ivan Shishkin", "1889"),
    ("Girl with Peaches", "Girl with Peaches", "Valentin Serov", "1887"),
    ("Fine Wind, Clear Morning", "Fine Wind, Clear Morning", "Katsushika Hokusai", "1831"),
    ("Wind God and Thunder God (Tawaraya Sōtatsu)", "Wind God and Thunder God", "Tawaraya Sotatsu", "1630"),
    ("Pine Trees (Hasegawa Tōhaku)", "Pine Trees", "Hasegawa Tohaku", "1595"),
    ("Portrait of Adele Bloch-Bauer I", "Portrait of Adele Bloch-Bauer I", "Gustav Klimt", "1907"),
    ("Grande Odalisque", "Grande Odalisque", "Jean-Auguste-Dominique Ingres", "1814"),
    ("The Persistence of Memory", "The Persistence of Memory", "Salvador Dali", "1931"),
    ("The Son of Man", "The Son of Man", "Rene Magritte", "1964"),
    ("The Treachery of Images", "The Treachery of Images", "Rene Magritte", "1929"),
    ("The Lovers (Magritte)", "The Lovers", "Rene Magritte", "1928"),
    ("Guernica (Picasso)", "Guernica", "Pablo Picasso", "1937"),
    ("The Old Guitarist", "The Old Guitarist", "Pablo Picasso", "1904"),
    ("Les Demoiselles d'Avignon", "Les Demoiselles d'Avignon", "Pablo Picasso", "1907"),
    ("La Danse", "The Dance", "Henri Matisse", "1910"),
    ("Christina's World", "Christina's World", "Andrew Wyeth", "1948"),
    ("The Two Fridas", "The Two Fridas", "Frida Kahlo", "1939"),
    ("The Accolade (Leighton)", "The Accolade", "Edmund Leighton", "1901"),
    ("The Soul of the Rose", "The Soul of the Rose", "John William Waterhouse", "1908"),
    ("Bathers at Asnières", "Bathers at Asnieres", "Georges Seurat", "1884"),
    ("The Blue Rider (painting)", "The Blue Rider", "Wassily Kandinsky", "1903"),
    ("The Large Blue Horses", "The Large Blue Horses", "Franz Marc", "1911"),
    ("The Dance Class (Degas, Musée d'Orsay)", "The Dance Class", "Edgar Degas", "1874"),
    ("L'Absinthe", "L'Absinthe", "Edgar Degas", "1876"),
    ("Woman with a Parasol - Madame Monet and Her Son", "Woman with a Parasol", "Claude Monet", "1875"),
    ("San Giorgio Maggiore at Dusk", "San Giorgio Maggiore at Dusk", "Claude Monet", "1908"),
    ("Poppies (Monet)", "Poppies", "Claude Monet", "1873"),
    ("The Japanese Footbridge", "The Japanese Footbridge", "Claude Monet", "1899"),
    ("The Magpie (Monet)", "The Magpie", "Claude Monet", "1869"),
    ("Self-Portrait with Straw Hat", "Self-Portrait with Straw Hat", "Vincent van Gogh", "1887"),
    ("Lady with an Ermine", "Lady with an Ermine", "Leonardo da Vinci", "1490"),
    ("Vitruvian Man", "Vitruvian Man", "Leonardo da Vinci", "1490"),
    ("The Raft of the Medusa", "The Raft of the Medusa", "Theodore Gericault", "1819"),
    ("The Great Day of His Wrath", "The Great Day of His Wrath", "John Martin", "1853"),
    ("The Heart of the Andes", "The Heart of the Andes", "Frederic Edwin Church", "1859"),
    ("A Friend in Need (painting)", "A Friend in Need", "Cassius Marcellus Coolidge", "1903"),
    ("Nude Descending a Staircase, No. 2", "Nude Descending a Staircase", "Marcel Duchamp", "1912"),
    ("The Triumph of Death", "The Triumph of Death", "Pieter Bruegel the Elder", "1562"),
    ("The Rokeby Venus", "Rokeby Venus", "Diego Velazquez", "1647"),
    ("The Calling of St Matthew", "The Calling of St Matthew", "Caravaggio", "1600"),
    ("Supper at Emmaus (Caravaggio, London)", "Supper at Emmaus", "Caravaggio", "1601"),
    ("The Conversion of Saint Paul on the Road to Damascus", "Conversion on the Way to Damascus", "Caravaggio", "1601"),
    ("The Clothed Maja", "The Clothed Maja", "Francisco Goya", "1800"),
    ("The Embarkation for Cythera", "The Embarkation for Cythera", "Antoine Watteau", "1717"),
    ("The Arnolfini Portrait", "The Arnolfini Portrait", "Jan van Eyck", "1434"),
    ("Along the River During the Qingming Festival", "Along the River During Qingming", "Zhang Zeduan", "1120"),
    ("The Demon Seated", "The Demon Seated", "Mikhail Vrubel", "1890"),
    ("Self-Portrait (Dürer, Munich)", "Self-Portrait at Twenty-Eight", "Albrecht Durer", "1500"),
    ("Young Hare", "Young Hare", "Albrecht Durer", "1502"),
    ("The Tempest (Giorgione)", "The Tempest", "Giorgione", "1508"),
    ("The Wedding at Cana", "The Wedding at Cana", "Paolo Veronese", "1563"),
    ("Las Hilanderas (Velázquez)", "The Spinners", "Diego Velazquez", "1657"),
    ("The Surrender of Breda", "The Surrender of Breda", "Diego Velazquez", "1635"),
    ("The Jewish Bride", "The Jewish Bride", "Rembrandt van Rijn", "1667"),
    ("The Return of the Prodigal Son (Rembrandt)", "Return of the Prodigal Son", "Rembrandt van Rijn", "1669"),
]


def fetch_wiki_thumbs(titles):
    url_map = {}
    batch_size = 40
    for i in range(0, len(titles), batch_size):
        batch = titles[i:i + batch_size]
        params = urllib.parse.urlencode({
            "action": "query",
            "titles": "|".join(batch),
            "prop": "pageimages",
            "pithumbsize": "800",
            "pilicense": "any",
            "redirects": "1",
            "format": "json",
        })
        req = urllib.request.Request(
            f"https://en.wikipedia.org/w/api.php?{params}",
            headers={"User-Agent": UA},
        )
        with urllib.request.urlopen(req, timeout=20) as resp:
            data = json.loads(resp.read().decode("utf-8"))
        q = data.get("query", {})
        norm = {n["from"]: n["to"] for n in q.get("normalized", [])}
        redir = {r["from"]: r["to"] for r in q.get("redirects", [])}
        pages = {}
        for p in q.get("pages", {}).values():
            th = p.get("thumbnail", {}).get("source")
            if th:
                pages[p["title"]] = th
        for t in batch:
            cur = norm.get(t, t)
            cur = redir.get(cur, cur)
            if cur in pages:
                url_map[t] = pages[cur]
    return url_map


def download_and_resize(url):
    for attempt in range(3):
        try:
            req = urllib.request.Request(url, headers={"User-Agent": UA})
            with urllib.request.urlopen(req, timeout=20) as resp:
                raw = resp.read()
            im = Image.open(io.BytesIO(raw))
            im = ImageOps.exif_transpose(im)
            if im.mode != "RGB":
                bg = Image.new("RGB", im.size, (10, 10, 12))
                if im.mode in ("RGBA", "LA") or "transparency" in im.info:
                    im = im.convert("RGBA")
                    bg.paste(im, mask=im.split()[3])
                    im = bg
                else:
                    im = im.convert("RGB")
            w, h = im.size
            if w < 180 or h < 180:
                return None
            im.thumbnail((640, 480), Image.Resampling.LANCZOS)
            buf = io.BytesIO()
            im.save(buf, format="JPEG", quality=80, optimize=True, progressive=False)
            return buf.getvalue()
        except Exception:
            time.sleep(0.5 * (attempt + 1))
    return None


def c_escape(s):
    return s.replace("\\", "\\\\").replace('"', '\\"')


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    seen_titles = set()
    unique = []
    for wiki, title, artist, year in CANDIDATES:
        if title not in seen_titles:
            seen_titles.add(title)
            unique.append((wiki, title, artist, year))

    print(f"Querying Wikipedia pageimages for {len(unique)} famous paintings...")
    url_map = fetch_wiki_thumbs([u[0] for u in unique])
    print(f"Found {len(url_map)} thumbnail URLs")

    results = {}
    jobs = [(idx, item, url_map[item[0]]) for idx, item in enumerate(unique) if item[0] in url_map]

    with ThreadPoolExecutor(max_workers=8) as ex:
        futs = {ex.submit(download_and_resize, url): (idx, item) for idx, item, url in jobs}
        for fut in as_completed(futs):
            idx, item = futs[fut]
            jpg = fut.result()
            if jpg:
                results[idx] = (item, jpg)

    for fn in os.listdir(OUT_DIR):
        if fn.endswith(".jpg"):
            os.remove(os.path.join(OUT_DIR, fn))

    selected = []
    for idx in sorted(results.keys()):
        if len(selected) >= 100:
            break
        item, jpg = results[idx]
        num = len(selected) + 1
        fname = f"{num:03d}.jpg"
        with open(os.path.join(OUT_DIR, fname), "wb") as f:
            f.write(jpg)
        selected.append((fname, item[1], item[2], item[3], len(jpg)))

    total_kb = sum(x[4] for x in selected) / 1024.0
    print(f"Saved {len(selected)} famous artworks to {OUT_DIR} ({total_kb:.1f} KB total)")
    if len(selected) < 100:
        print(f"WARNING: only got {len(selected)} artworks!", file=sys.stderr)
        sys.exit(1)

    lines = [
        "#ifndef ART_CATALOG_H",
        "#define ART_CATALOG_H",
        "",
        f"#define ART_MASTERPIECE_COUNT {len(selected)}",
        "",
        "typedef struct {",
        "    const char *file;",
        "    const char *title;",
        "    const char *artist;",
        "    const char *year;",
        "} ArtPiece;",
        "",
        "static const ArtPiece ART_MASTERPIECES[ART_MASTERPIECE_COUNT] = {",
    ]
    for fname, title, artist, year, _ in selected:
        lines.append(f'    {{ "{fname}", "{c_escape(title)}", "{c_escape(artist)}", "{c_escape(year)}" }},')
    lines.append("};")
    lines.append("")
    lines.append("#endif")
    with open(HEADER_PATH, "w") as f:
        f.write("\n".join(lines) + "\n")
    print(f"Generated {HEADER_PATH}")


if __name__ == "__main__":
    main()
