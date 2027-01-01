<!-- translated from docs/themes.md, sha256 178e37a40bad -->
# Thema's

Pulka haalt elke kleur uit zijn thema: het lichte of donkere thema, en daarover een **palet**. Het palet kan dat van Pulka zelf zijn, een van de paletten die erbij zitten, of een eigen thema: een bestand met kleuren, of een map die ook afbeeldingen meebrengt (een achtergrond, een logo, de afbeelding van een game zonder cover, versieringen). Een wijziging is meteen zichtbaar, op elk scherm, zonder opnieuw te starten.

## Een palet kiezen

*Voorkeuren › Uiterlijk › Palet* toont:

- **Standaard**: de eigen kleuren van Pulka, marineblauw of koel wit.
- De paletten die bij Pulka zitten:

  | Palet | Thema | Hoe het eruitziet |
  |---|---|---|
  | Landschap | licht en donker | De nacht van het noorderlicht boven een meer, of de dageraad ervan op het lichte thema, zoals op de websites van Boréale, achter elk scherm; de kaarten laten er een beetje van doorschijnen |
  | Hoog contrast donker | donker | Wit op zwart, een gele focusring, dikker |
  | Hoog contrast licht | licht | Zwart op wit, een diepblauwe focusring, dikker |
  | Oceaan | donker | Diepblauw, een hemelsblauw accent |
  | Amethist | licht en donker | Violet, volgens het gekozen thema |
  | Zand | licht | Warm papier, een terracotta accent |
  | Winter, Valentijnsdag, Chinees nieuwjaar, Lente, Zomer, Herfst, Halloween, Kerstmis, Oudejaarsavond | licht en donker | Een voor elk seizoen en elk feest: vorst en zilver, roze, rode lak en goud, kersenbloesem, zee en zonsondergang, esdoorn, pompoen in een violette nacht, dennen en goud, middernacht en champagne |
  | Volgens het seizoen | licht en donker | Dat van de dag, volgens de kalender: Halloween vanaf 17 oktober, Kerstmis in december, enzovoort. Het verandert vanzelf: de dag dat een seizoen of een feest begint, nemen de schermen om middernacht zijn palet over, of zodra de console wakker wordt. De seizoenen zijn die van het noordelijk halfrond; de [themagids](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-seasons) van Aurore heeft de exacte dagen |

- Je eigen thema's (hieronder), onder hun namen.

Elke regel toont een staal van de kleuren van het palet, zijn achtergrond met zijn oppervlak als ring en zijn motief in zijn accent (een sneeuwvlok voor Winter, een pompoen voor Halloween, een golf voor Oceaan…), of de eigen miniatuur van het thema als het er een heeft.

De seizoenen en de feesten hebben ook een paar deeltjes die zachtjes achter de schermen zweven: sneeuw voor Winter en Kerstmis, bloemblaadjes voor Lente, bladeren voor Herfst, gloeiende sintels voor Halloween, confetti voor Oudejaarsavond, hartjes voor Valentijnsdag, gouden vonkjes voor Chinees nieuwjaar (geen in Zomer). Ze bewegen alleen zolang beweging is toegestaan: met *Voorkeuren › Uiterlijk › Visuele effecten* op *Minder beweging*, of op *Automatisch* met de console in de hand, toont het palet zich zonder. Na een minuut zonder knopdruk vervagen ze en stoppen ze, en ze komen terug bij de volgende druk.

Dezelfde lijst staat aan het eind van *Voorkeuren › Uiterlijk › Thema* en van de themaknop in de kop (of **−**, dan *Thema*). Een palet dat voor één thema is gemaakt (Oceaan, Zand, de hoogcontrastpaletten) zet Pulka ook op dat thema; een palet voor beide volgt *Voorkeuren › Uiterlijk › Thema*. Het andere thema kiezen verandert dan ook het palet: naar zijn andere helft als het die heeft (Hoog contrast licht en Hoog contrast donker), anders terug naar Standaard; de themakiezer toont vooraf welke. De keuze wordt bewaard in [`config.json`](../config.md) (`theme_file`).

## Je eigen thema's

Een thema is een klein tekstbestand waarvan de naam op `.theme` eindigt, of, als het afbeeldingen heeft, een map met zijn bestand, `theme.theme` genaamd, en zijn afbeeldingen ([hieronder](#themamappen-en-afbeeldingen)). Zet het in de map `themes` van de gegevensmap van Pulka:

- op de console: `sd:/config/boreale/pulka/themes/` (maak de map aan: Pulka doet dat niet);
- in de desktopsimulator: `pulka_data/themes/`, naast `config.json`.

Open dan *Voorkeuren › Uiterlijk › Palet* opnieuw: het thema staat in de lijst onder zijn `name`. Een bestand dat Pulka helemaal niet kan lezen, wordt uit de lijst weggelaten; een regel die het niet kan lezen, wordt overgeslagen. In beide gevallen wordt wat er mis was (het bestand en de regel) in het logboek van de sessie geschreven (`logs/sessions/` in de gegevensmap), met een waarschuwing als een tekst slecht leesbaar zou zijn op zijn achtergrond.

### Het kortste

Drie regels: een naam, het thema waarmee het begint en een accentkleur. Pulka werkt de rest uit (de focusring, de schakelaars, de knoppen, het gekozen tabblad), met behoud van leesbare tekst.

```ini
name = Mint
inherit = dark
accent = #3ddc97
```

### Wat een bestand kan zeggen

```ini
# Getoond in de lijst
name = Dusk
author = You

# Waarmee het begint: light, dark, een van de paletten hierboven
# (builtin:ocean, builtin:sand, builtin:amethyst, builtin:high-contrast-dark,
# builtin:high-contrast-light) of een ander bestand van de map. Dark zonder dit.
inherit = dark

# Een paar kleuren, waaruit alle andere worden afgeleid
background = #1b1626
surface = #251e33
text = #f1ecf8
accent = #ff8fab
warning = #ffc861
danger = #ff6b6b
```

- Kleuren worden geschreven als `#rgb`, `#rrggbb`, `#rrggbbaa`, `rgb(r, g, b)` of `rgba(r, g, b, a)` (`a` van 0 tot 1).
- `[light]`- en `[dark]`-secties bevatten wat voor één thema alleen is: met beide volgt het bestand *Voorkeuren › Uiterlijk › Thema*.
- `[colors]` stelt elke afzonderlijke kleur in met zijn sleutel (de lijst staat in de [gids voor thema's van Aurore](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#every-key)), zoals `cadran/text3` voor de stilste tekst of `aurore/sidebar/background` voor de zijbalk.
- `counterpart = other.theme` (of een palet, `builtin:ocean`), in een bestand dat voor één thema is gemaakt: het bestand met het andere thema, dezelfde look in licht of donker. Het andere thema kiezen schakelt ernaar over.
- `icon = moon` is het motief dat zijn regel in de paletlijst toont: `snowflake`, `heart`, `lantern`, `blossom`, `sun`, `wave`, `leaf`, `pumpkin`, `tree`, `firework`, `gem`, `dune`, `contrast`, `moon`, `bolt`, `sparkle` (de standaard), of een van de andere [pictogrammen van Aurore](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-format).
- `background_image = picture.jpg` zet een afbeelding achter elk scherm; afbeeldingen en de sleutels die ze gebruiken staan [hieronder](#themamappen-en-afbeeldingen).
- `@include other.inc` leest op die plek de regels van een ander bestand van de map (geef het de naam `.inc`, zodat het niet in de lijst komt).
- Regels die met `#` beginnen zijn commentaar; een latere regel wint van een eerdere.

### De eigen kleuren van Pulka

Naast de sleutels van Aurore kan een bestand de kleuren van de wijzerplaat op het laadscherm instellen:

| Sleutel | Wat |
|---|---|
| `pulka/dial/line` | Zijn ringen en minuten, zwak getekend |
| `pulka/dial/track` | Het spoor van de dag |
| `pulka/dial/teal` | Zijn gloed en de boog van de dag, zwak |

Het laadscherm neemt verder de achtergrond (of de achtergrondafbeelding) en de tekst van het thema over. Het logo van Pulka houdt zijn eigen kleuren, tenzij het thema een eigen logo meebrengt (hieronder).

### Twee thema's in één bestand

Dit is licht op het lichte thema en donker op het donkere thema:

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

## Themamappen en afbeeldingen

Een thema met afbeeldingen is een map in `themes/`, genoemd naar het thema, met zijn bestand `theme.theme` en zijn afbeeldingen (PNG of JPEG), ernaast of in submappen:

```
config/boreale/pulka/themes/
├── mint.theme          # een enkel bestand
└── nightfall/          # een themamap
    ├── theme.theme
    ├── night.jpg
    └── logo-dark.png
```

Een afbeelding wordt genoemd ten opzichte van het bestand van het thema en moet in de map van het thema blijven: een absoluut pad, een `..` dat eruit gaat of een link naar een bestand daarbuiten wordt geweigerd, en de regel wordt overgeslagen (het logboek van de sessie zegt welke). Elke sleutel hieronder kan bovenaan worden geschreven, voor beide thema's, of in `[light]` of `[dark]` voor één; `none` neemt een afbeelding weg die het thema erft. Zonder deze sleutels verandert er niets.

**De achtergrond**

| Sleutel | Waarden | Wat |
|---|---|---|
| `background_image` | een afbeelding, of `none` | Achter elk scherm, het laadscherm inbegrepen |
| `background_fit` | `cover` (standaard), `contain`, `tile`, `center` | `cover` vult het scherm, aan de randen bijgesneden; `contain` toont hem helemaal; `tile` herhaalt hem; `center` zet hem zoals hij is in het midden |
| `background_dim` | 0 tot 1 (standaard 0,35) | Een sluier in de achtergrondkleur van het thema over de afbeelding, zodat de tekst leesbaar is: 0 toont de afbeelding zoals hij is |
| `surface_opacity` | 0 tot 1 (standaard 1) | Hoe ondoorzichtig de kaarten, tegels, chips, de zijbalk en de bladen zijn over de afbeelding: onder 1 schijnt de afbeelding er een beetje doorheen |

Een drukke of heldere afbeelding vraagt om een sterkere sluier (0,5 tot 0,7). Het logboek van de sessie waarschuwt als de tekst slecht leesbaar zou zijn op de afbeelding onder zijn sluier.

**Het logo, pictogrammen en de afbeeldingen van Pulka**

| Sleutel | Wat |
|---|---|
| `logo` | Het merkteken van Pulka in de kop en op Info, en zijn pictogram op het laadscherm, in hun vierkant ingepast |
| `icon.<name>` | Een van de pictogrammen van de schermen (`settings`, `info`, `gamepad`…: [de namen](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#logos-and-images)); `icon.<name>.tint = true` tekent een witte (of zwarte) vorm in de kleur van het pictogram op dat moment |
| `image.pulka/cover/placeholder` | De afbeelding van een game zonder cover ([de eigen afbeeldingen van Pulka](#de-eigen-afbeeldingen-van-pulka)) |
| `preview` | De miniatuur van het thema in de paletlijst, in plaats van het staal van zijn kleuren: een vierkante afbeelding, minstens 72 × 72 |

**Versieringen**

| Sleutel | Wat |
|---|---|
| `backdrop.header`, `backdrop.sidebar`, `backdrop.dialog` | Een afbeelding over de kop, de zijbalk, of het paneel van dialogen en bladen, onder hun tekst: houd hem zwak |
| `decor.top`, `decor.bottom` | Een strook langs de boven- of onderrand van het scherm, achter de schermen (ijspegels, een slinger, een sneeuwduin): een PNG met transparantie, binnen de eerste 30 eenheden van de kop of de laatste 20 van de voet |
| `<key>_fit`, `<key>_opacity`, `decor.top_height`, `decor.bottom_height` | Hoe elk zijn gebied vult (zoals `background_fit`), zijn dekking, de hoogte van een strook |
| `particles` | `snow`, `leaves`, `petals`, `embers`, `confetti`, `sparkles`, `hearts`, `bubbles`, of `none` |
| `particles_density` | `low` (standaard), `medium`, `high`, of 0 tot 1 |
| `particles_color` | Tot vijf kleuren, gescheiden door komma's (standaard uit het palet) |
| `particles_speed`, `particles_layer` | 0,25 tot 4 keer zo snel; `back` (standaard: achter de schermen, tussen de kaarten) of `front` (erover, zwakker) |

Deeltjes volgen dezelfde regels als die van de seizoenspaletten (hierboven): ze bewegen alleen zolang beweging is toegestaan, nooit met *Minder beweging* of in de hand op *Automatisch*, en stoppen na een minuut zonder knopdruk. De [themagids](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#theme-folders-and-pictures) van Aurore heeft elk detail.

### De eigen afbeeldingen van Pulka

Een themamap (hierboven) kan deze afbeeldingen van Pulka vervangen (`image.<key> = file.png`, in de map van het thema, PNG of JPEG):

| Sleutel | Wat | Zonder |
|---|---|---|
| `pulka/cover/placeholder` | Wat een game zonder cover toont, in de Bibliotheek, de Catalogus, het tabblad Start, de Downloads en op zijn pagina: de afbeelding vult het vierkant van de cover (aan de randen bijgesneden, gecentreerd, met afgeronde hoeken); hoogstens 512 × 512 | Een gamepad op de bodem van de cover |

Het `logo` van het thema neemt de plaats in van het merkteken van Pulka in de kop en op Info, en van zijn pictogram op het laadscherm (over dezelfde gloed).

### Een voorbeeld: Nightfall

Een complete themamap, een door de maan verlichte hemel bij nacht en bij dageraad, staat in de repository van Pulka: [`docs/examples/themes/nightfall`](https://github.com/boreale-labs/Pulka/tree/main/docs/examples/themes/nightfall). Zijn afbeeldingen worden getekend door `tools/make_example_theme.py`, elk een paar tientallen KB:

```
nightfall/
├── theme.theme
├── night.jpg, day.jpg             # de achtergrond, bij nacht en bij dageraad
├── logo-dark.png, logo-light.png  # het logo, 256 × 256
├── cover.png                      # een game zonder cover, 512 × 512
├── preview.png                    # zijn miniatuur in de paletlijst, 128 × 128
└── stars-night.png, stars-day.png # het zwakke patroon van de dialogen, getegeld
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

Om het te installeren: kopieer de hele map `nightfall` naar `config/boreale/pulka/themes/` op de SD-kaart (`sd:/config/boreale/pulka/themes/nightfall/theme.theme`) en kies dan *Nightfall* in *Voorkeuren › Uiterlijk › Palet*. Het heeft beide thema's: *Voorkeuren › Uiterlijk › Thema* kiest de nacht of de dageraad. Om een eigen thema te beginnen, kopieer je het onder een andere mapnaam, wijzig je zijn `name` en vervang je de afbeeldingen.

## Als er iets niet klopt

- Het palet staat niet in de lijst: controleer of het bestand op `.theme` eindigt, in `config/boreale/pulka/themes/` op de SD-kaart staat, en zie het logboek van de sessie voor wat Pulka niet kon lezen.
- Een themamap staat niet in de lijst: zijn bestand moet `theme.theme` heten, direct in de map; een afbeelding die het noemt en die er niet is, laat het ook weg (het logboek zegt welke).
- Een afbeelding wordt niet getoond: het moet een PNG of een JPEG zijn (geen WebP) in de map van het thema, genoemd zoals het is geschreven (hoofdletters inbegrepen).
- Geen deeltjes: ze bewegen alleen met *Voorkeuren › Uiterlijk › Visuele effecten* op *Altijd volledig*, of op *Automatisch* op de tv, en pauzeren na een minuut zonder knopdruk.
- Een tekst is slecht leesbaar: het logboek zegt welke kleur op welke achtergrond, en met hoeveel; wijzig een van de twee.
- Om terug te gaan naar de eigen kleuren van Pulka: *Voorkeuren › Uiterlijk › Palet › Standaard*.
