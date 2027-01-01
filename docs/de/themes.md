<!-- translated from docs/themes.md, sha256 178e37a40bad -->
# Designs

Pulka holt jede Farbe aus seinem Design: dem hellen oder dunklen Design, dann einer **Palette** darüber. Die Palette kann die von Pulka sein, eine der mitgelieferten Paletten oder ein eigenes Design: eine Datei mit Farben oder ein Ordner, der auch Bilder mitbringt (einen Hintergrund, ein Logo, das Bild eines Spiels ohne Cover, Dekorationen). Eine Änderung zeigt sich sofort auf jedem Bildschirm, ohne Neustart.

## Eine Palette wählen

*Optionen › Erscheinungsbild › Palette* listet:

- **Standard**: die eigenen Farben von Pulka, Marineblau oder kühles Weiß.
- Die mit Pulka mitgelieferten Paletten:

  | Palette | Design | Wie sie aussieht |
  |---|---|---|
  | Landschaft | hell und dunkel | Die Nacht der Polarlichter über einem See oder, im hellen Design, seine Morgendämmerung, wie auf den Boréale-Websites, hinter jedem Bildschirm; die Karten lassen sie ein wenig durchscheinen |
  | Hoher Kontrast dunkel | dunkel | Weiß auf Schwarz, ein gelber Fokusring, dicker |
  | Hoher Kontrast hell | hell | Schwarz auf Weiß, ein tiefblauer Fokusring, dicker |
  | Ocean | dunkel | Tiefblau, ein himmelblauer Akzent |
  | Amethyst | hell und dunkel | Violett, passend zum gewählten Design |
  | Sand | hell | Warmes Papier, ein Terrakotta-Akzent |
  | Winter, Valentinstag, Mondneujahr, Frühling, Sommer, Herbst, Halloween, Weihnachten, Silvester | hell und dunkel | Eine für jede Jahreszeit und jedes Fest: Frost und Silber, Rosé, roter Lack und Gold, Kirschblüten, Meer und Sonnenuntergang, Ahorn, Kürbis in einer violetten Nacht, Tanne und Gold, Mitternacht und Champagner |
  | Saisonal | hell und dunkel | Die des Tages, nach dem Kalender: Halloween ab dem 17. Oktober, Weihnachten im Dezember und so weiter. Sie wechselt von allein: An dem Tag, an dem eine Jahreszeit oder ein Fest beginnt, übernehmen die Bildschirme ihre Palette um Mitternacht oder sobald die Konsole aufwacht. Die Jahreszeiten sind die der Nordhalbkugel; die [Design-Anleitung](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-seasons) von Aurore nennt die genauen Tage |

- Ihre eigenen Designs (unten), unter ihrem Namen.

Jede Zeile zeigt ein Farbmuster der Palette, ihren Hintergrund mit ihrer Fläche als Ring und ihrem Motiv im Akzent (eine Schneeflocke für Winter, ein Kürbis für Halloween, eine Welle für Ocean …) oder die eigene Vorschau des Designs, wenn es eine hat.

Die Jahreszeiten und die Feste haben außerdem einige Partikel, die sanft hinter den Bildschirmen treiben: Schnee für Winter und Weihnachten, Blütenblätter für Frühling, Blätter für Herbst, Glut für Halloween, Konfetti für Silvester, Herzen für Valentinstag, goldene Funken für Mondneujahr (keine im Sommer). Sie bewegen sich nur, solange Bewegung erlaubt ist: Mit *Optionen › Erscheinungsbild › Visuelle Effekte* auf *Weniger Bewegung* oder auf *Automatisch* mit der Konsole in der Hand zeigt sich die Palette ohne sie. Nach einer Minute ohne Tastendruck blenden sie aus und halten an und kommen mit dem nächsten Tastendruck zurück.

Dieselbe Liste steht am Ende von *Optionen › Erscheinungsbild › Design* und der Design-Schaltfläche in der Kopfzeile (oder **−**, dann *Design*). Eine Palette, die nur für ein Design gemacht ist (Ocean, Sand, die mit hohem Kontrast), schaltet Pulka auch auf dieses Design um; eine für beide folgt *Optionen › Erscheinungsbild › Design*. Wählen Sie dann das andere Design, ändert sich auch die Palette: auf ihre andere Hälfte, wenn sie eine hat (Hoher Kontrast hell und Hoher Kontrast dunkel), sonst zurück auf Standard; die Designauswahl zeigt vorher, welche. Die Wahl wird in [`config.json`](../config.md) gespeichert (`theme_file`).

## Eigene Designs

Ein Design ist eine kleine Textdatei, deren Name auf `.theme` endet, oder, wenn es Bilder hat, ein Ordner mit seiner Datei namens `theme.theme` und seinen Bildern ([unten](#designordner-und-bilder)). Legen Sie es in den Ordner `themes` im Datenordner von Pulka:

- auf der Konsole: `sd:/config/boreale/pulka/themes/` (legen Sie den Ordner an: Pulka tut es nicht);
- im Desktop-Simulator: `pulka_data/themes/`, neben `config.json`.

Öffnen Sie dann *Optionen › Erscheinungsbild › Palette* erneut: Das Design wird unter seinem `name` aufgelistet. Eine Datei, die Pulka gar nicht lesen kann, wird aus der Liste ausgelassen; eine Zeile, die es nicht lesen kann, wird übersprungen. In beiden Fällen wird, was falsch war (die Datei und die Zeile), in das Log der Sitzung (`logs/sessions/` im Datenordner) geschrieben, mit einer Warnung, wenn ein Text auf seinem Hintergrund schwer lesbar wäre.

### Das Kürzeste

Drei Zeilen: ein Name, das Design, von dem es ausgeht, und eine Akzentfarbe. Pulka errechnet den Rest (den Fokusring, die Schalter, die Schaltflächen, den gewählten Tab) und hält den Text lesbar.

```ini
name = Mint
inherit = dark
accent = #3ddc97
```

### Was eine Datei sagen kann

```ini
# In der Liste angezeigt
name = Dusk
author = You

# Wovon es ausgeht: light, dark, eine der Paletten oben
# (builtin:ocean, builtin:sand, builtin:amethyst, builtin:high-contrast-dark,
# builtin:high-contrast-light) oder eine andere Datei des Ordners. Dark, wenn nicht angegeben.
inherit = dark

# Einige Farben, aus denen jede andere abgeleitet wird
background = #1b1626
surface = #251e33
text = #f1ecf8
accent = #ff8fab
warning = #ffc861
danger = #ff6b6b
```

- Farben werden als `#rgb`, `#rrggbb`, `#rrggbbaa`, `rgb(r, g, b)` oder `rgba(r, g, b, a)` geschrieben (`a` von 0 bis 1).
- Die Abschnitte `[light]` und `[dark]` enthalten, was nur für ein Design gilt: Mit beiden folgt die Datei *Optionen › Erscheinungsbild › Design*.
- `[colors]` setzt jede einzelne Farbe über ihren Schlüssel (die Liste steht in [Aurores Design-Anleitung](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#every-key)), etwa `cadran/text3` für den leisesten Text oder `aurore/sidebar/background` für die Seitenleiste.
- `counterpart = other.theme` (oder eine Palette, `builtin:ocean`), in einer Datei, die nur für ein Design gemacht ist: die Datei mit dem anderen Design, derselbe Look in Hell oder Dunkel. Das andere Design zu wählen schaltet darauf um.
- `icon = moon` ist das Motiv, das seine Zeile in der Palettenliste zeigt: `snowflake`, `heart`, `lantern`, `blossom`, `sun`, `wave`, `leaf`, `pumpkin`, `tree`, `firework`, `gem`, `dune`, `contrast`, `moon`, `bolt`, `sparkle` (der Standard) oder jedes andere der [Icons von Aurore](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-format).
- `background_image = picture.jpg` legt ein Bild hinter jeden Bildschirm; Bilder und die Schlüssel, die sie nutzen, stehen [unten](#designordner-und-bilder).
- `@include other.inc` liest die Zeilen einer anderen Datei des Ordners an dieser Stelle (nennen Sie sie `.inc`, damit sie nicht aufgelistet wird).
- Zeilen, die mit `#` beginnen, sind Kommentare; eine spätere Zeile gewinnt gegen eine frühere.

### Die eigenen Farben von Pulka

Neben den Schlüsseln von Aurore kann eine Datei die Farben des Zifferblatts auf dem Ladebildschirm festlegen:

| Schlüssel | Was |
|---|---|
| `pulka/dial/line` | Seine Ringe und Minuten, blass gezeichnet |
| `pulka/dial/track` | Die Spur des Tages |
| `pulka/dial/teal` | Sein Schimmer und der Bogen des Tages, blass |

Der Ladebildschirm nimmt sonst den Hintergrund (oder sein Hintergrundbild) und den Text des Designs. Das Logo von Pulka behält seine eigenen Farben, es sei denn, das Design bringt ein eigenes Logo mit (unten).

### Zwei Designs in einer Datei

Dieses ist hell im hellen Design und dunkel im dunklen Design:

```ini
name = Forest
author = You

[light]
background = #f1f4ee
surface = #ffffff
text = #1d2a1f
accent = #2f7d4a
pulka/dial/line = #1d2a1f

[dark]
background = #121a14
surface = #1a251c
text = #e6efe7
accent = #6fcf8f
pulka/dial/teal = #6fcf8f
```

## Designordner und Bilder

Ein Design mit Bildern ist ein Ordner in `themes/`, benannt nach dem Design, mit seiner Datei `theme.theme` und seinen Bildern (PNG oder JPEG), daneben oder in Unterordnern:

```
config/boreale/pulka/themes/
├── mint.theme          # eine einzelne Datei
└── nightfall/          # ein Designordner
    ├── theme.theme
    ├── night.jpg
    └── logo-dark.png
```

Ein Bild wird relativ zur Datei des Designs benannt und muss im Ordner des Designs bleiben: Ein absoluter Pfad, ein `..`, das aus ihm hinausführt, oder ein Link auf eine Datei außerhalb wird abgelehnt, und die Zeile wird übersprungen (das Log der Sitzung sagt, welche). Jeder Schlüssel unten kann ganz oben geschrieben werden, für beide Designs, oder in `[light]` oder `[dark]` für eines; `none` nimmt ein Bild weg, das das Design erbt. Ohne diese Schlüssel ändert sich nichts.

**Der Hintergrund**

| Schlüssel | Werte | Was |
|---|---|---|
| `background_image` | ein Bild oder `none` | Hinter jedem Bildschirm, den Ladebildschirm eingeschlossen |
| `background_fit` | `cover` (der Standard), `contain`, `tile`, `center` | `cover` füllt den Bildschirm, an den Rändern abgeschnitten; `contain` zeigt es ganz; `tile` wiederholt es; `center` setzt es unverändert in die Mitte |
| `background_dim` | 0 bis 1 (standardmäßig 0.35) | Ein Schleier in der Hintergrundfarbe des Designs über dem Bild, damit der Text lesbar ist: 0 zeigt das Bild, wie es ist |
| `surface_opacity` | 0 bis 1 (standardmäßig 1) | Wie undurchsichtig die Karten, Kacheln, Chips, die Seitenleiste und die Blätter über dem Bild sind: Unter 1 scheint das Bild ein wenig durch sie hindurch |

Ein unruhiges oder helles Bild braucht einen stärkeren Schleier (0.5 bis 0.7). Das Log der Sitzung warnt, wenn der Text auf dem Bild unter seinem Schleier schlecht lesbar wäre.

**Das Logo, Icons und die Bilder von Pulka**

| Schlüssel | Was |
|---|---|
| `logo` | Das Zeichen von Pulka in der Kopfzeile und auf Info und sein Icon auf dem Ladebildschirm, eingepasst in ihr Quadrat |
| `icon.<name>` | Eines der Icons der Bildschirme (`settings`, `info`, `gamepad` …: [die Namen](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#logos-and-images)); `icon.<name>.tint = true` zeichnet eine weiße (oder schwarze) Form in der Farbe, die das Icon gerade hat |
| `image.pulka/cover/placeholder` | Das Bild eines Spiels ohne Cover ([Eigene Bilder von Pulka](#eigene-bilder-von-pulka)) |
| `preview` | Die Vorschau des Designs in der Palettenliste statt des Farbmusters: ein quadratisches Bild, mindestens 72 × 72 |

**Dekorationen**

| Schlüssel | Was |
|---|---|
| `backdrop.header`, `backdrop.sidebar`, `backdrop.dialog` | Ein Bild über der Kopfzeile, der Seitenleiste oder dem Panel der Dialoge und Blätter, unter ihrem Text: Halten Sie es blass |
| `decor.top`, `decor.bottom` | Ein Streifen am oberen oder unteren Rand des Bildschirms, hinter den Bildschirmen (Eiszapfen, eine Girlande, eine Schneewehe): ein PNG mit Transparenz, innerhalb der ersten 30 Einheiten der Kopfzeile oder der letzten 20 der Fußzeile |
| `<key>_fit`, `<key>_opacity`, `decor.top_height`, `decor.bottom_height` | Wie jedes seine Fläche füllt (wie `background_fit`), seine Deckkraft, die Höhe eines Streifens |
| `particles` | `snow`, `leaves`, `petals`, `embers`, `confetti`, `sparkles`, `hearts`, `bubbles` oder `none` |
| `particles_density` | `low` (der Standard), `medium`, `high` oder 0 bis 1 |
| `particles_color` | Bis zu fünf Farben, durch Kommas getrennt (standardmäßig aus der Palette) |
| `particles_speed`, `particles_layer` | 0.25 bis 4 mal so schnell; `back` (der Standard: hinter den Bildschirmen, zwischen den Karten) oder `front` (darüber, blasser) |

Partikel folgen denselben Regeln wie die der saisonalen Paletten (oben): Sie bewegen sich nur, solange Bewegung erlaubt ist, nie mit *Weniger Bewegung* oder in der Hand auf *Automatisch*, und halten nach einer Minute ohne Tastendruck an. Die [Design-Anleitung](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#theme-folders-and-pictures) von Aurore hat jedes Detail.

### Eigene Bilder von Pulka

Ein Designordner (oben) kann diese Bilder von Pulka ersetzen (`image.<key> = file.png`, im Ordner des Designs, PNG oder JPEG):

| Schlüssel | Was | Ohne ihn |
|---|---|---|
| `pulka/cover/placeholder` | Was ein Spiel ohne Cover in der Bibliothek, im Katalog, auf dem Tab Start, in den Downloads und auf seiner Seite zeigt: Das Bild füllt das Quadrat des Covers (an den Rändern abgeschnitten, zentriert, mit abgerundeten Ecken); höchstens 512 × 512 groß | Ein Gamepad auf dem Cover-Hintergrund |

Das `logo` des Designs ersetzt das Zeichen von Pulka in der Kopfzeile und auf Info und sein Icon auf dem Ladebildschirm (über demselben Schimmer).

### Ein Beispiel: Nightfall

Ein vollständiger Designordner, ein mondbeschienener Himmel bei Nacht und bei Morgengrauen, liegt im Repository von Pulka: [`docs/examples/themes/nightfall`](https://github.com/boreale-labs/Pulka/tree/main/docs/examples/themes/nightfall). Seine Bilder werden von `tools/make_example_theme.py` gezeichnet, jedes einige zehn KB groß:

```
nightfall/
├── theme.theme
├── night.jpg, day.jpg             # der Hintergrund, bei Nacht und bei Morgengrauen
├── logo-dark.png, logo-light.png  # das Logo, 256 × 256
├── cover.png                      # ein Spiel ohne Cover, 512 × 512
├── preview.png                    # seine Vorschau in der Palettenliste, 128 × 128
└── stars-night.png, stars-day.png # das blasse Muster der Dialoge, gekachelt
```

```ini
# Nightfall: the example theme folder of docs/themes.md. Its pictures are
# drawn by tools/make_example_theme.py. Copy the whole folder into
# config/boreale/pulka/themes/ on the SD card.
name = Nightfall
author = Pulka
version = 1.0
description = A moonlit sky behind every screen, at night or at dawn.
icon = moon

# The picker's thumbnail, and the picture of a game without a cover
preview = preview.png
image.pulka/cover/placeholder = cover.png

# Behind every screen: the picture fills the window, the cards let it show a little
background_fit = cover
surface_opacity = 0.88

# A faint pattern of stars on the dialogs, and a few sparkles drifting
# (never with Preferences › Visual effects at Reduced motion)
backdrop.dialog_fit = tile
backdrop.dialog_opacity = 0.45
particles = sparkles
particles_density = low

[light]
background = #f4f0fa
surface = #ffffff
text = #241f38
accent = #5c4cbe
background_image = day.jpg
background_dim = 0.5
logo = logo-light.png
backdrop.dialog = stars-day.png

[dark]
background = #0e1430
surface = #182042
text = #eef0ff
accent = #8e9cff
background_image = night.jpg
background_dim = 0.3
logo = logo-dark.png
backdrop.dialog = stars-night.png
```

Zum Installieren: Kopieren Sie den ganzen Ordner `nightfall` nach `config/boreale/pulka/themes/` auf der SD-Karte (`sd:/config/boreale/pulka/themes/nightfall/theme.theme`) und wählen Sie dann *Nightfall* in *Optionen › Erscheinungsbild › Palette*. Es hat beide Designs: *Optionen › Erscheinungsbild › Design* wählt die Nacht oder den Morgen. Um ein eigenes Design zu beginnen, kopieren Sie es unter einem anderen Ordnernamen, ändern Sie seinen `name` und ersetzen Sie die Bilder.

## Wenn etwas nicht stimmt

- Die Palette wird nicht aufgelistet: Prüfen Sie, dass die Datei auf `.theme` endet und in `config/boreale/pulka/themes/` auf der SD-Karte liegt, und sehen Sie im Log der Sitzung nach, was Pulka nicht lesen konnte.
- Ein Designordner wird nicht aufgelistet: Seine Datei muss `theme.theme` heißen, direkt im Ordner; ein Bild, das sie nennt und das nicht da ist, lässt ihn ebenfalls weg (das Log sagt, welches).
- Ein Bild wird nicht angezeigt: Es muss ein PNG oder ein JPEG sein (kein WebP), im Ordner des Designs, und so benannt, wie es geschrieben steht (Groß- und Kleinschreibung eingeschlossen).
- Keine Partikel: Sie bewegen sich nur mit *Optionen › Erscheinungsbild › Visuelle Effekte* auf *Immer vollständig* oder auf *Automatisch* am Fernseher und pausieren nach einer Minute ohne Tastendruck.
- Ein Text ist schwer lesbar: Das Log sagt, welche Farbe auf welchem Hintergrund und um wie viel; ändern Sie eine der beiden.
- Um zu den eigenen Farben von Pulka zurückzukehren: *Optionen › Erscheinungsbild › Palette › Standard*.
