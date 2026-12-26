"""The demo's homebrew sources (web/README.md), in the open format Pulka
reads (homebrew/open_source): what tools/web_demo_art.py writes of them
into the demo's folder.

- sources/bivouac/: what the demo answers at Bivouac's own address
  (source.json, a list a console, a sheet a homebrew, their French texts,
  their icons and screenshots, and files/: what their authors publish);
- sources/makers/: a second source, for one to add by its address
  (https://homebrew.example.org/source.json), unrated, with a homebrew
  both have;
- console/sd/: what the console's SD card starts with: a homebrew of the
  source an update behind, one its source no longer has, one put there by
  hand; and their records, in console/data/homebrew.json.

Every homebrew is made up, with its author: the files are a program's
header and noise, never run. The icons are a shape on a colour, drawn here.
"""
import hashlib
import io
import json
import os
import random
import zipfile

BIVOUAC = "https://bivouac.boreale.dev/api/1/source.json"
MAKERS = "https://homebrew.example.org/source.json"
FILES = "https://homebrew.example.org/files/"
ICON, SHOT, SMALL = 256, (1280, 720), (480, 270)

# A shape each, in a 100 × 100 box.
SHAPES = {
    "lamp": '<path d="M34 22h32l14 32H20z"/><path d="M46 54h8v22h-8z"/><rect x="32" y="76" width="36" height="6" rx="3"/>',
    "tide": '<path d="M12 50q9.500-14 19 0t19 0 19 0 19 0v10q-9.500 14-19 0t-19 0-19 0-19 0z"/><circle cx="50" cy="26" r="11"/>'
            '<path d="M12 72q9.500-10 19 0t19 0 19 0 19 0v7q-9.500 10-19 0t-19 0-19 0-19 0z" opacity=".55"/>',
    "ribbon": '<rect x="18" y="20" width="26" height="60" rx="5"/><rect x="52" y="20" width="30" height="9" rx="4.500" opacity=".8"/>'
              '<rect x="52" y="37" width="30" height="9" rx="4.500" opacity=".6"/><rect x="52" y="54" width="20" height="9" rx="4.500" opacity=".45"/>',
    "card": '<path d="M28 16h32l14 14v54H28z"/><path d="M38 24h5v14h-5zM48 24h5v14h-5zM58 24h5v14h-5z" fill="{tile}"/>'
            '<path d="M38 58l9 9 17-17" fill="none" stroke="{tile}" stroke-width="7" stroke-linecap="round" stroke-linejoin="round"/>',
    "satchel": '<path d="M36 34v-6q0-10 14-10t14 10v6h-7v-5q0-4-7-4t-7 4v5z"/><rect x="18" y="34" width="64" height="44" rx="8"/>'
               '<path d="M18 48q32 18 64 0" fill="none" stroke="{tile}" stroke-width="5"/><rect x="45" y="52" width="10" height="12" rx="3" fill="{tile}"/>',
    "moon": '<path d="M62 18a34 34 0 1 0 20 46A28 28 0 0 1 62 18z"/><circle cx="74" cy="34" r="4"/><circle cx="84" cy="50" r="2.500"/>',
    "crane": '<path d="M46 20h8v50h-8z"/><path d="M22 22h60v7H22z"/><path d="M70 29h4v18h-4z"/><rect x="64" y="47" width="16" height="12" rx="2"/>'
             '<path d="M16 72h68l-9 12H25z"/>',
    "lighthouse": '<path d="M42 34h16l6 46H36z"/><rect x="41" y="22" width="18" height="10" rx="2"/><path d="M40 20l10-8 10 8z"/>'
                  '<path d="M36 24L12 16v20zM64 24l24-8v20z" opacity=".55"/>',
    "marble": '<circle cx="34" cy="36" r="16"/><path d="M14 60q36 24 72-14v12q-36 38-72 14z"/><circle cx="70" cy="34" r="9" opacity=".6"/>',
    "notes": '<path d="M38 24l40-8v44a11 9 0 1 1-7-8V32l-26 5v32a11 9 0 1 1-7-8z"/>',
    "star": '<circle cx="24" cy="66" r="6"/><circle cx="44" cy="34" r="7"/><circle cx="64" cy="54" r="5"/><circle cx="82" cy="24" r="6"/>'
            '<path d="M24 66L44 34 64 54 82 24" fill="none" stroke="#fff" stroke-width="3" opacity=".7"/>',
    "drop": '<path d="M50 14q26 32 26 46a26 26 0 0 1-52 0q0-14 26-46z"/><path d="M36 62a14 14 0 0 0 14 14" fill="none" stroke="{tile}" stroke-width="6" stroke-linecap="round"/>',
    "book": '<path d="M14 26q18-8 34 2v50q-16-9-34-2zM86 26q-18-8-34 2v50q16-9 34-2z"/>',
    "pad": '<path d="M30 32h40q18 0 18 26 0 16-10 16-7 0-14-10H36Q29 74 22 74 12 74 12 58q0-26 18-26z"/>'
           '<path d="M28 44h5v5h5v5h-5v5h-5v-5h-5v-5h5z" fill="{tile}"/><circle cx="68" cy="46" r="4" fill="{tile}"/><circle cx="74" cy="55" r="4" fill="{tile}"/>',
    "sand": '<path d="M28 16h44v7H28zM28 77h44v7H28z"/><path d="M32 26h36q0 14-14 24 14 10 14 24H32q0-14 14-24-14-10-14-24z"/>',
}


def zipped(entries, seed):
    """An archive of `entries` (path, bytes; None for made-up ones), the same at every run."""
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for path, size in entries:
            info = zipfile.ZipInfo(path, (2026, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(info, size if isinstance(size, bytes) else noise(seed + path, size))
    return out.getvalue()


def noise(seed, size):
    return random.Random(seed).randbytes(size)


def nro(seed, size, name, version):
    """A program's start as libnx links it (tools/web_demo.cpp), then noise and
    what it says of itself (its name and version, in its last bytes)."""
    nacp = bytearray(0x4000)
    nacp[:len(name)] = name.encode()
    nacp[0x3060:0x3060 + len(version)] = version.encode()
    assets = bytearray(0x38)
    assets[:4] = b"ASET"
    assets[0x18:0x20] = len(assets).to_bytes(8, "little")
    assets[0x20:0x28] = len(nacp).to_bytes(8, "little")
    size -= len(assets) + len(nacp)
    head = bytearray(0x100)
    head[0x18:0x1C] = size.to_bytes(4, "little")
    head[4] = 0x80
    for at, text in ((0x08, b"HOMEBREW"), (0x10, b"NRO0"), (0x80, b"MOD0"), (0x9C, b"LNY0"), (0xA8, b"LNY1"), (0xB4, b"LNY2")):
        head[at:at + len(text)] = text
    return bytes(head) + noise(seed, size - len(head)) + bytes(assets + nacp)


MODULE = "atmosphere/contents/0100DE00000000F1/"
KIB = 1024

# One: id, name, shape and its hue, summary, category, author, level, upkeep, version, date;
# `risks` None: nobody looked. `deep`: what it does that asks for care, [] when absent. `grade`: when the level
# alone does not say it. Texts are (English, French).
APPS = [
    {"id": "paper-lamp", "name": "Paper Lamp", "shape": "lamp", "hue": 38, "category": "system", "author": "Noor", "level": "summit",
     "upkeep": "active", "version": "1.2.0", "date": "2026-09-28", "file": ("paper-lamp.nro", 412 * KIB),
     "summary": ("Turns the screen into a reading light", "Fait de l'écran une lampe de lecture"), "risks": [],
     "features": [("Warm, white or candle light", "Lumière chaude, blanche ou de bougie"), ("Goes out by itself after an hour", "S'éteint toute seule au bout d'une heure")],
     "controls": [("L / R", ("Dimmer or brighter", "Plus sombre ou plus clair")), ("Y", ("Change the colour", "Changer la couleur"))],
     "shots": ["paper", "lighthouse"], "similar": ["star-chart"]},
    {"id": "tide-clock", "name": "Tide Clock", "shape": "tide", "hue": 190, "category": "overlays", "author": "Mirela", "level": "ridge",
     "upkeep": "active", "version": "0.4.2", "date": "2026-10-01", "firmware": {"min": "18.0.0"}, "status": "up-to-date",
     "zip": [("switch/.overlays/tide-clock.ovl", 180 * KIB), ("config/tide-clock/ports.json", b'{"schema": 1, "port": "Saint-Elme"}\n')], "take": ["switch/", "config/"],
     "summary": ("Shows the next tide over a game", "Affiche la prochaine marée par-dessus un jeu"),
     "needs": "ribbon-menu", "risks": [{"kind": "crash", "what": ("May freeze a game that is still loading", "Peut figer un jeu en cours de chargement"),
                                        "protect": ("Open it once the game has started", "L'ouvrir une fois le jeu lancé")}],
     "features": [("Forty ports, without a connection", "Quarante ports, sans connexion")], "shots": ["kart"], "similar": ["star-chart"]},
    {"id": "ribbon-menu", "name": "Ribbon Menu", "shape": "ribbon", "hue": 262, "category": "overlays", "author": "Atelier Fanion", "level": "summit",
     "upkeep": "active", "version": "3.1.0", "date": "2026-09-12", "status": "up-to-date",
     "zip": [(MODULE + "exefs.nsp", 220 * KIB), (MODULE + "flags/boot2.flag", b""), (MODULE + "toolbox.json", b'{"name": "Ribbon Menu", "tid": "0100DE00000000F1", "requires_reboot": true}\n'),
             ("config/ribbon-menu/config.ini", b"[ribbon]\nopen=L+DDOWN\n")],
     "summary": ("The menu overlays open from, in any game", "Le menu d'où s'ouvrent les overlays, dans tous les jeux"),
     "know": ("Open it with L and Down.", "S'ouvre avec L et Bas."), "risks": [], "features": [("Remembers the overlays you use most", "Retient les overlays que tu utilises le plus")],
     "shots": ["party"]},
    {"id": "card-keeper", "name": "Card Keeper", "shape": "card", "hue": 152, "category": "saves", "author": "Atelier Fanion", "level": "summit",
     "upkeep": "finished", "version": "2.1.0", "date": "2026-09-30", "file": ("card-keeper.nro", 640 * KIB),
     "summary": ("Keeps a dated copy of every save", "Garde une copie datée de chaque sauvegarde"), "risks": [], "shots": ["garden", "tactics"],
     "features": [("One folder a game, one copy a day", "Un dossier par jeu, une copie par jour"), ("Puts one back in two presses", "En remet une en deux appuis")], "similar": ["satchel"]},
    {"id": "satchel", "name": "Satchel", "shape": "satchel", "hue": 22, "category": "saves", "author": "Old Quay", "level": "trail",
     "upkeep": "unmaintained", "version": "1.0.8", "date": "2023-04-02", "status": "may-crash", "file": ("satchel.nro", 300 * KIB),
     "summary": ("Copies saves to the SD card", "Copie les sauvegardes sur la carte SD"), "replaced_by": "card-keeper",
     "risks": [{"kind": "crash", "what": ("Closes on systems newer than 17.0.0", "Se ferme sur les systèmes plus récents que la 17.0.0"), "protect": ("Take Card Keeper instead", "Prendre plutôt Card Keeper")}],
     "similar": ["card-keeper"]},
    {"id": "night-shift", "name": "Night Shift", "shape": "moon", "hue": 232, "category": "mods", "author": "Vesper", "level": "ridge", "deep": ["start"],
     "upkeep": "active", "version": "0.9.1", "date": "2026-08-20", "status": "up-to-date",
     "zip": [("atmosphere/contents/0100DE00000000F2/exefs.nsp", 130 * KIB), ("atmosphere/contents/0100DE00000000F2/flags/boot2.flag", b""), ("switch/night-shift.nro", 210 * KIB)],
     "summary": ("Rewrites the screen's colours for the night", "Réécrit les couleurs de l'écran pour la nuit"),
     "risks": [{"kind": "brick", "what": ("Writes the screen's calibration in the console's own memory", "Écrit le calibrage de l'écran dans la mémoire de la console"),
                "protect": ("Make a full copy of the console's memory first, and keep it on a computer", "Faire d'abord une copie complète de la mémoire de la console, à garder sur un ordinateur")},
               {"kind": "crash", "what": ("May stop the console from starting after a system update", "Peut empêcher la console de démarrer après une mise à jour du système"),
                "protect": ("Turn it off before each update", "Le couper avant chaque mise à jour")}],
     "features": [("Follows the hour of the console", "Suit l'heure de la console")], "shots": ["snow"], "similar": ["paper-lamp"]},
    {"id": "open-quay", "name": "Open Quay", "shape": "crane", "hue": 205, "category": "network", "author": "Old Quay", "level": "ridge",
     "upkeep": "active", "version": "5.0.0", "date": "2026-07-14", "status": "up-to-date", "file": ("open-quay.nro", 530 * KIB),
     "summary": ("Opens the SD card to the home network", "Ouvre la carte SD au réseau de la maison"),
     "risks": [{"kind": "security", "what": ("Anyone on the network reads and writes the SD card, without a password", "N'importe qui sur le réseau lit et écrit la carte SD, sans mot de passe"),
                "protect": ("Only at home, and close it once the copy is done", "Seulement chez soi, et le fermer une fois la copie faite")}],
     "features": [("Works with any file manager", "Marche avec n'importe quel gestionnaire de fichiers")], "similar": ["lighthouse-link"]},
    {"id": "lighthouse-link", "name": "Lighthouse Link", "shape": "lighthouse", "hue": 4, "category": "network", "author": "Mirela", "level": "summit",
     "upkeep": "active", "version": "1.6.3", "date": "2026-09-19", "status": "up-to-date", "file": ("lighthouse-link.nro", 710 * KIB),
     "summary": ("Sends files from a phone, with a code", "Envoie des fichiers depuis un téléphone, avec un code"), "risks": [], "shots": ["lighthouse"],
     "features": [("A new code each time", "Un nouveau code à chaque fois")], "similar": ["open-quay"]},
    {"id": "marble-lane", "name": "Marble Lane", "shape": "marble", "hue": 330, "category": "games", "author": "Juno Ferro", "level": "ridge",
     "upkeep": "finished", "version": "1.1", "date": "2025-11-03", "file": ("marble-lane.nro", 900 * KIB),
     "summary": ("Thirty courses for one marble", "Trente parcours pour une bille"), "risks": [], "shots": ["canyon", "sky", "desert"],
     "features": [("Tilt the console to steer", "Incliner la console pour diriger"), ("Two players, each on a Joy-Con", "Deux joueurs, un Joy-Con chacun")], "similar": ["paddle-club"]},
    {"id": "paddle-club", "name": "Paddle Club", "shape": "pad", "hue": 96, "category": "games", "author": "Juno Ferro", "level": "trail",
     "upkeep": "active", "version": "0.3.0", "date": "2026-10-04", "file": ("paddle-club.nro", 480 * KIB),
     "summary": ("Table tennis for two on one screen", "Du tennis de table à deux sur un écran"), "risks": [], "shots": ["arena"], "similar": ["marble-lane"]},
    {"id": "pocket-orchestra", "name": "Pocket Orchestra", "shape": "notes", "hue": 288, "category": "media", "author": "Vesper", "level": "valley", "grade": 0,
     "upkeep": "active", "version": "2.0-rc1", "date": "2026-08-30", "file": ("pocket-orchestra.nro", 820 * KIB),
     "summary": ("Plays the music kept on the SD card", "Joue la musique gardée sur la carte SD"), "risks": None, "shots": ["party"], "similar": ["page-turner"]},
    {"id": "page-turner", "name": "Page Turner", "shape": "book", "hue": 52, "category": "media", "author": "Noor", "level": "ridge",
     "upkeep": "active", "version": "1.4.0", "date": "2026-06-11", "file": ("page-turner.nro", 610 * KIB),
     "summary": ("Reads the books and comics of the SD card", "Lit les livres et les bandes dessinées de la carte SD"), "risks": [], "shots": ["village"], "similar": ["pocket-orchestra"]},
    {"id": "star-chart", "name": "Star Chart", "shape": "star", "hue": 248, "category": "system", "author": "Old Quay", "level": "valley", "grade": 1,
     "upkeep": "archived", "version": "0.2", "date": "2022-01-17", "status": "may-crash", "file": ("star-chart.nro", 350 * KIB),
     "summary": ("The sky above the console, tonight", "Le ciel au-dessus de la console, ce soir"), "risks": [], "similar": ["tide-clock"]},
    {"id": "paint-box", "name": "Paint Box", "shape": "drop", "hue": 174, "category": "themes", "author": "Atelier Fanion", "level": "trail", "deep": ["system"],
     "upkeep": "active", "version": "1.0", "date": "2026-05-08", "7z": ("paint-box.7z", 260 * KIB),
     "summary": ("Draws the home menu's colours", "Dessine les couleurs du menu HOME"),
     "risks": [{"kind": "crash", "what": ("A theme made for another system stops the home menu", "Un thème fait pour un autre système bloque le menu HOME"),
                "protect": ("Hold L at start-up, and delete the theme", "Tenir L au démarrage, et supprimer le thème")}]},
]

# The second source: nobody rates it, and it has a homebrew of the first.
MAKERS_APPS = [
    {"id": "paper-lamp", "name": "Paper Lamp", "shape": "lamp", "hue": 38, "category": "system", "author": "Noor", "version": "1.3.0-beta", "date": "2026-10-05",
     "file": ("paper-lamp-beta.nro", 420 * KIB), "to": "switch/paper-lamp.nro", "summary": ("Turns the screen into a reading light", "")},
    {"id": "sand-timer", "name": "Sand Timer", "shape": "sand", "hue": 30, "category": "system", "author": "The makers' club", "version": "0.8", "date": "2026-09-02",
     "file": ("sand-timer.nro", 200 * KIB), "summary": ("Three minutes for tea, ten for a break", "")},
]


def icon_html(app):
    tile = f"hsl({app['hue']} 62% 42%)"
    shape = SHAPES[app["shape"]].replace("{tile}", tile)
    return (f'<!doctype html><body style="margin:0"><svg xmlns="http://www.w3.org/2000/svg" width="{ICON}" height="{ICON}" viewBox="0 0 100 100">'
            f'<defs><linearGradient id="g" x1="0" y1="0" x2="0.600" y2="1"><stop offset="0" stop-color="hsl({app["hue"]} 72% 58%)"/>'
            f'<stop offset="1" stop-color="hsl({(app["hue"] + 24) % 360} 64% 34%)"/></linearGradient></defs>'
            f'<rect width="100" height="100" fill="url(#g)"/><circle cx="82" cy="12" r="44" fill="#fff" opacity=".08"/>'
            f'<g fill="#fff">{shape}</g></svg>')


def compact(doc):
    return json.dumps(doc, ensure_ascii=False, separators=(",", ":")).encode()


def put(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)


def package(app, version=None):
    """What its author publishes: its name, its bytes and how it is placed."""
    seed = f"{app['id']}/{version or app['version']}"
    if "file" in app:
        name, size = app["file"]
        return name, nro(seed, size, app["name"], version or app["version"]), {"how": "file", "to": app.get("to", "switch/" + name)}
    if "7z" in app:
        name, size = app["7z"]
        return name, b"7z\xbc\xaf\x27\x1c" + noise(seed, size), None
    return app["id"] + ".zip", zipped(app["zip"], seed), {"how": "archive", "from": "", **({"take": app["take"]} if "take" in app else {})}


def grade_of(app):
    return app.get("grade", {"trail": 3, "ridge": 4, "summit": 5}.get(app["level"], 0))


def write_source(folder, head, apps, draw):
    """A source's files in `folder`; draw(app, what, version, format) gives a picture. Bivouac's are WebP, beside
    its documents' folder; another source's as its author made them."""
    webp = head["id"] == "dev.boreale.bivouac"
    icons, shots = ("webp", "webp") if webp else ("png", "jpg")
    texts, rows, sheets, whole = {}, [], [], {}

    def say(pair):
        if pair[1]:
            texts[pair[0]] = pair[1]
        return pair[0]

    for app in apps:
        texts = {}
        name, data, install = package(app)
        put(f"{folder}/files/{name}", data)
        put(f"{folder}/pictures/{app['id']}/icon.{icons}", draw(app, "icon", 0, icons))
        page = f"https://homebrew.example.org/{app['id']}/"
        fingerprint = hashlib.sha256(data).hexdigest()
        file = {"console": "switch", "version": app["version"], "date": app["date"], "page": page, "name": name, "url": FILES + name,
                "size": len(data), "sha256": fingerprint}
        sheet = {"schema": 1, "id": app["id"], "name": app["name"], "summary": say(app["summary"]), "category": app["category"],
                 "owner": {"login": app["author"]}, "repository": {"name": app["name"], "url": page}, "docs": page + "guide/", "files": [file],
                 "pictures": {"icon": {"file": f"{app['id']}/icon.{icons}"}, "shots": []}, "links": {}}
        for key in ("firmware", "status"):
            if key in app:
                file[key] = app[key]
        if install:
            file["install"] = install
        if "know" in app:
            sheet["know"] = say(app["know"])
        if app.get("features"):
            sheet["features"] = [say(one) for one in app["features"]]
        if app.get("controls"):
            sheet["controls"] = [{"press": press, "does": say(does)} for press, does in app["controls"]]
        for k, scene in enumerate(app.get("shots", [])):
            for what in ("shot", "small"):
                put(f"{folder}/pictures/{app['id']}/{what}{k + 1}.{shots}", draw(app, what, k, shots))
            sheet["pictures"]["shots"].append({"file": f"{app['id']}/shot{k + 1}.{shots}", "small": f"{app['id']}/small{k + 1}.{shots}"})
        if app.get("risks") is not None:
            sheet["risks"] = [{"kind": r["kind"], "what": say(r["what"]), "protect": say(r["protect"])} for r in app["risks"]]
        if "level" in app:
            sheet["quality"] = {"level": app["level"], "grade": grade_of(app)}
            sheet["deep"] = app.get("deep", [])
            sheet["upkeep"] = {"state": app["upkeep"]}
        links = sheet["links"]
        if "needs" in app:
            links["needs"] = [{"id": app["needs"]}]
        if app.get("similar"):
            links["similar"] = [{"id": one} for one in app["similar"]]
        if "replaced_by" in app:
            links["replacements"] = [{"id": app["replaced_by"]}]
        body = compact(sheet)
        put(f"{folder}/app/{app['id']}.json", body)
        whole.update(texts)
        row = {"id": app["id"], "rev": hashlib.sha256(body).hexdigest()[:16], "name": app["name"], "summary": app["summary"][0],
               "category": app["category"], "author": app["author"], "icon": f"{app['id']}/icon.{icons}", "version": app["version"], "date": app["date"],
               "size": len(data), "sha256": fingerprint, "installs": install is not None}
        for key in ("level", "upkeep", "status", "firmware", "replaced_by"):
            if key in app:
                row[key] = app[key]
        if "level" in app:
            row.update(grade=grade_of(app), deep=app.get("deep", []))
        if app.get("risks"):
            row["risk"] = app["risks"][0]["kind"]
        rows.append(row)
        sheets.append(sheet)
    lists = []
    for console in ("switch", "switch2"):
        body = compact({"schema": 1, "console": console, "apps": rows if console == "switch" else []})
        put(f"{folder}/apps-{console}.json", body)
        lists.append({"console": console, "file": f"apps-{console}.json", "count": len(rows) if console == "switch" else 0, "size": len(body),
                      "sha256": hashlib.sha256(body).hexdigest()})
    if head.get("languages"):
        put(f"{folder}/text/fr/apps-switch.json", compact({"schema": 1, "summaries": {a["id"]: a["summary"][1] for a in apps}}))
        # The texts of all the console's homebrew in one file, as Bivouac publishes them
        put(f"{folder}/text/fr/sheets-switch.json", compact({"schema": 1, "texts": whole}))
        head.update(texts="text/{language}/{file}", sheet_texts="text/{language}/sheets-{console}.json")
    put(f"{folder}/source.json", compact({**head, "schema": 1, "updated": "2026-10-08", "pictures": "../../pictures/" if webp else "pictures/", "lists": lists, "sheets": "app/{id}.json"}))


def record(app, version, sha, files, date):
    return {"id": app["id"], "name": app["name"], "version": version, "platform": "switch", "server": "", "build": 0, "source": BIVOUAC,
            "sha256": sha, "date": date, "files": files}


def seed_console(out):
    """The console's SD card and its record of the homebrew it installed."""
    by_id = {app["id"]: app for app in APPS}
    records = []
    # An update behind; up to date.
    for one, version, date in (("card-keeper", "2.0.0", "2026-03-02"), ("marble-lane", None, None)):
        app = by_id[one]
        name, data, install = package(app, version)
        put(f"{out}/console/sd/{install['to']}", data)
        records.append(record(app, version or app["version"], hashlib.sha256(data).hexdigest(), ["/" + install["to"]], date or app["date"]))
    # Its source no longer has it.
    data = nro("kite-log", 90 * KIB, "Kite Log", "0.6")
    put(f"{out}/console/sd/switch/kite-log.nro", data)
    records.append(record({"id": "kite-log", "name": "Kite Log"}, "0.6", hashlib.sha256(data).hexdigest(), ["/switch/kite-log.nro"], "2024-08-09"))
    # Put there by hand: the very file, and an older one only its name tells.
    put(f"{out}/console/sd/switch/page-turner.nro", package(by_id["page-turner"])[1])
    put(f"{out}/console/sd/switch/open-quay/open-quay.nro", nro("open-quay/4", 500 * KIB, "Open Quay", "4.2.0"))
    path = f"{out}/console/data/homebrew.json"
    book = {"schema": 1, "installed": []}
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            book = json.load(f)
    book["installed"] += records
    put(path, json.dumps(book, ensure_ascii=False).encode())


def write(out, shot_html, render):
    """Both sources and the console's homebrew, in the demo's folder `out`;
    shot_html(app, scene, version) the page of a screenshot."""
    drawn = {}

    def draw(app, what, version, form):
        key = (app["shape"], what, version, form)
        if key in drawn:
            return drawn[key]
        buf = io.BytesIO()
        if what == "icon":
            picture = render.shot(icon_html(app), ICON, ICON)
            if form == "webp":
                picture.save(buf, "WEBP", quality=88)
            else:
                picture.quantize(128).save(buf, "PNG")
        else:
            picture = render.shot(shot_html(app, app["shots"][version], version + 1), *SHOT)
            if what == "small":
                picture = picture.resize(SMALL)
            if form == "webp":
                picture.save(buf, "WEBP", quality=78)
            else:
                picture.save(buf, "JPEG", quality=78, progressive=True)
        drawn[key] = buf.getvalue()
        return drawn[key]

    write_source(f"{out}/sources/bivouac", {"id": "dev.boreale.bivouac", "name": "Bivouac", "about": "Homebrew each accepted by a person and read again every day",
                                            "home": "https://bivouac.boreale.dev/", "languages": ["fr"]}, APPS, draw)
    write_source(f"{out}/sources/makers", {"id": "org.example.homebrew", "name": "The makers' club", "about": "What a handful of friends make on Sundays",
                                           "home": "https://homebrew.example.org/"}, MAKERS_APPS, draw)
    seed_console(out)
