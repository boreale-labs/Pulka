<!-- translated from docs/themes.md, sha256 178e37a40bad -->
# Temi

Pulka trae ogni colore dal suo tema: il tema chiaro o scuro, poi una **palette** sopra di esso. La palette può essere quella propria di Pulka, una di quelle che lo accompagnano, o un tema tuo: un file di colori, o una cartella che porta anche delle immagini (uno sfondo, un logo, l'immagine di un gioco senza copertina, delle decorazioni). Una modifica si vede subito, su ogni schermata, senza riavviare.

## Scegliere una palette

*Preferenze › Aspetto › Palette* elenca:

- **Predefinita**: i colori propri di Pulka, blu notte o bianco freddo.
- Le palette che accompagnano Pulka:

  | Palette | Tema | Come appare |
  |---|---|---|
  | Paesaggio | chiaro e scuro | La notte dell'aurora boreale su un lago, o la sua alba con il tema chiaro, come sui siti di Boréale, dietro ogni schermata; le schede la lasciano trasparire un po' |
  | Alto contrasto scuro | scuro | Bianco su nero, un anello di selezione giallo, più spesso |
  | Alto contrasto chiaro | chiaro | Nero su bianco, un anello di selezione blu intenso, più spesso |
  | Oceano | scuro | Blu intenso, un accento azzurro cielo |
  | Ametista | chiaro e scuro | Viola, secondo il tema scelto |
  | Sabbia | chiaro | Carta calda, un accento terracotta |
  | Inverno, San Valentino, Capodanno lunare, Primavera, Estate, Autunno, Halloween, Natale, Notte di Capodanno | chiaro e scuro | Una per ogni stagione e festa: brina e argento, rosa, lacca rossa e oro, fiori di ciliegio, mare e tramonto, acero, zucca su una notte viola, pino e oro, mezzanotte e champagne |
  | Stagionale | chiaro e scuro | Quella del giorno, secondo il calendario: Halloween dal 17 ottobre, Natale a dicembre, e così via. Cambia da sola: il giorno in cui inizia una stagione o una festa, le schermate prendono la sua palette a mezzanotte, o appena la console si risveglia. Le stagioni sono quelle dell'emisfero boreale; la [guida ai temi](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-seasons) di Aurore ha i giorni esatti |

- I tuoi temi (più sotto), con i loro nomi.

Ogni riga mostra un campione dei colori della palette, il suo sfondo con la sua superficie come anello e il suo motivo nel suo accento (un fiocco di neve per Inverno, una zucca per Halloween, un'onda per Oceano…), oppure la miniatura propria del tema quando ne ha una.

Le stagioni e le feste hanno anche qualche particella che si muove piano dietro le schermate: neve per Inverno e Natale, petali per Primavera, foglie per Autunno, braci per Halloween, coriandoli per Notte di Capodanno, cuori per San Valentino, scintille dorate per il Capodanno lunare (nessuna in Estate). Si muovono solo quando il movimento è consentito: con *Preferenze › Aspetto › Effetti visivi* su *Meno movimento*, o su *Automatico* con la console in mano, la palette si mostra senza di esse. Dopo un minuto senza un pulsante premuto svaniscono e si fermano, e tornano alla pressione successiva.

Lo stesso elenco è in fondo a *Preferenze › Aspetto › Tema* e al pulsante del tema nell'intestazione (oppure **−**, poi *Tema*). Una palette fatta per un solo tema (Oceano, Sabbia, quelle ad alto contrasto) porta anche Pulka su quel tema; una fatta per entrambi segue *Preferenze › Aspetto › Tema*. Scegliere l'altro tema cambia allora anche la palette: sull'altra sua metà quando ne ha una (Alto contrasto chiaro e Alto contrasto scuro), altrimenti torna a Predefinita; il selettore del tema mostra in anticipo quale. La scelta è conservata in [`config.json`](../config.md) (`theme_file`).

## I tuoi temi

Un tema è un piccolo file di testo il cui nome finisce con `.theme`, oppure, quando ha delle immagini, una cartella che contiene il suo file, chiamato `theme.theme`, e le sue immagini ([più sotto](#cartelle-dei-temi-e-immagini)). Mettilo nella cartella `themes` della cartella dei dati di Pulka:

- sulla console: `sd:/config/boreale/pulka/themes/` (crea la cartella: Pulka non lo fa);
- nel simulatore desktop: `pulka_data/themes/`, accanto a `config.json`.

Poi riapri *Preferenze › Aspetto › Palette*: il tema è elencato con il suo `name`. Un file che Pulka non riesce a leggere affatto viene escluso dall'elenco; una riga che non riesce a leggere viene saltata. In entrambi i casi, ciò che non andava (il file e la riga) è scritto nel log della sessione (`logs/sessions/` nella cartella dei dati), con un avviso quando un testo sarebbe difficile da leggere sul suo sfondo.

### Il più breve

Tre righe: un nome, il tema da cui parte e un colore di accento. Pulka ricava il resto (l'anello di selezione, gli interruttori, i pulsanti, la scheda scelta), mantenendo il testo leggibile.

```ini
name = Mint
inherit = dark
accent = #3ddc97
```

### Che cosa può dire un file

```ini
# Mostrato nell'elenco
name = Dusk
author = You

# Da che cosa parte: light, dark, una delle palette sopra
# (builtin:ocean, builtin:sand, builtin:amethyst, builtin:high-contrast-dark,
# builtin:high-contrast-light) o un altro file della cartella. Dark se assente.
inherit = dark

# Alcuni colori, da cui si ricavano tutti gli altri
background = #1b1626
surface = #251e33
text = #f1ecf8
accent = #ff8fab
warning = #ffc861
danger = #ff6b6b
```

- I colori si scrivono `#rgb`, `#rrggbb`, `#rrggbbaa`, `rgb(r, g, b)` o `rgba(r, g, b, a)` (`a` da 0 a 1).
- Le sezioni `[light]` e `[dark]` contengono ciò che vale per un solo tema: con entrambe, il file segue *Preferenze › Aspetto › Tema*.
- `[colors]` imposta un singolo colore dalla sua chiave (l'elenco è nella [guida ai temi di Aurore](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#every-key)), come `cadran/text3` per il testo più discreto o `aurore/sidebar/background` per la barra laterale.
- `counterpart = other.theme` (o una palette, `builtin:ocean`), in un file fatto per un solo tema: il file con l'altro tema, lo stesso aspetto in chiaro o in scuro. Scegliere l'altro tema porta a quello.
- `icon = moon` è il motivo che la sua riga mostra nell'elenco delle palette: `snowflake`, `heart`, `lantern`, `blossom`, `sun`, `wave`, `leaf`, `pumpkin`, `tree`, `firework`, `gem`, `dune`, `contrast`, `moon`, `bolt`, `sparkle` (quello predefinito), o qualsiasi altra delle [icone di Aurore](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-format).
- `background_image = picture.jpg` mette un'immagine dietro ogni schermata; le immagini e le chiavi che le usano sono [più sotto](#cartelle-dei-temi-e-immagini).
- `@include other.inc` legge in quel punto le righe di un altro file della cartella (chiamalo `.inc`, perché non sia elencato).
- Le righe che iniziano con `#` sono commenti; una riga successiva prevale su una precedente.

### I colori propri di Pulka

Oltre alle chiavi di Aurore, un file può impostare i colori del quadrante della schermata di caricamento:

| Chiave | Che cosa |
|---|---|
| `pulka/dial/line` | I suoi anelli e i suoi minuti, tracciati tenui |
| `pulka/dial/track` | La traccia del giorno |
| `pulka/dial/teal` | Il suo bagliore e l'arco del giorno, tenui |

Per il resto la schermata di caricamento prende lo sfondo (o l'immagine di sfondo) e il testo del tema. Il logo di Pulka mantiene i suoi colori, a meno che il tema non porti un logo proprio (più sotto).

### Due temi in un file

Questo è chiaro sul tema chiaro e scuro sul tema scuro:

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

## Cartelle dei temi e immagini

Un tema con immagini è una cartella in `themes/`, che porta il nome del tema e contiene il suo file `theme.theme` e le sue immagini (PNG o JPEG), accanto ad esso o in sottocartelle:

```
config/boreale/pulka/themes/
├── mint.theme          # un singolo file
└── nightfall/          # una cartella di tema
    ├── theme.theme
    ├── night.jpg
    └── logo-dark.png
```

Un'immagine è indicata in relazione al file del tema e deve restare nella cartella del tema: un percorso assoluto, un `..` che ne esce o un collegamento a un file fuori da essa viene rifiutato, e la riga viene saltata (il log della sessione dice quale). Ciascuna chiave qui sotto può essere scritta in alto, per entrambi i temi, o in `[light]` o `[dark]` per uno solo; `none` toglie un'immagine che il tema eredita. Senza queste chiavi, nulla cambia.

**Lo sfondo**

| Chiave | Valori | Che cosa |
|---|---|---|
| `background_image` | un'immagine, o `none` | Dietro ogni schermata, schermata di caricamento compresa |
| `background_fit` | `cover` (predefinito), `contain`, `tile`, `center` | `cover` riempie lo schermo, tagliata ai bordi; `contain` la mostra intera; `tile` la ripete; `center` la mette al centro così com'è |
| `background_dim` | da 0 a 1 (0.35 in modo predefinito) | Un velo del colore di sfondo del tema sopra l'immagine, perché il testo si legga: 0 mostra l'immagine così com'è |
| `surface_opacity` | da 0 a 1 (1 in modo predefinito) | Quanto sono opachi le schede, i riquadri, i chip, la barra laterale e le pagine sopra l'immagine: sotto 1, l'immagine traspare un po' attraverso di loro |

Un'immagine movimentata o chiara richiede un velo più forte (da 0.5 a 0.7). Il log della sessione avvisa quando il testo si leggerebbe male sull'immagine sotto il suo velo.

**Il logo, le icone e le immagini di Pulka**

| Chiave | Che cosa |
|---|---|
| `logo` | Il marchio di Pulka nell'intestazione e in Informazioni, e la sua icona nella schermata di caricamento, adattato al loro quadrato |
| `icon.<name>` | Una delle icone delle schermate (`settings`, `info`, `gamepad`…: [i nomi](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#logos-and-images)); `icon.<name>.tint = true` disegna una forma bianca (o nera) nel colore del momento dell'icona |
| `image.pulka/cover/placeholder` | L'immagine di un gioco senza copertina ([le immagini proprie di Pulka](#le-immagini-proprie-di-pulka)) |
| `preview` | La miniatura del tema nell'elenco delle palette, al posto del campione dei suoi colori: un'immagine quadrata, almeno 72 × 72 |

**Le decorazioni**

| Chiave | Che cosa |
|---|---|
| `backdrop.header`, `backdrop.sidebar`, `backdrop.dialog` | Un'immagine sopra l'intestazione, la barra laterale, o il pannello delle finestre di dialogo e delle pagine, sotto il loro testo: tienila tenue |
| `decor.top`, `decor.bottom` | Una striscia lungo il bordo superiore o inferiore dello schermo, dietro le schermate (ghiaccioli, una ghirlanda, un cumulo di neve): un PNG con trasparenza, entro le prime 30 unità dell'intestazione o le ultime 20 del piè di pagina |
| `<key>_fit`, `<key>_opacity`, `decor.top_height`, `decor.bottom_height` | Come ciascuna riempie la sua area (come `background_fit`), la sua opacità, l'altezza di una striscia |
| `particles` | `snow`, `leaves`, `petals`, `embers`, `confetti`, `sparkles`, `hearts`, `bubbles`, o `none` |
| `particles_density` | `low` (predefinito), `medium`, `high`, o da 0 a 1 |
| `particles_color` | Fino a cinque colori, separati da virgole (dalla palette in modo predefinito) |
| `particles_speed`, `particles_layer` | Da 0.25 a 4 volte più veloci; `back` (predefinito: dietro le schermate, tra le schede) o `front` (sopra di esse, più tenui) |

Le particelle seguono le stesse regole di quelle delle palette stagionali (sopra): si muovono solo quando il movimento è consentito, mai con *Meno movimento* o in mano su *Automatico*, e si fermano dopo un minuto senza un pulsante premuto. La [guida ai temi](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#theme-folders-and-pictures) di Aurore ha ogni dettaglio.

### Le immagini proprie di Pulka

Una cartella di tema (sopra) può sostituire queste immagini di Pulka (`image.<key> = file.png`, nella cartella del tema, PNG o JPEG):

| Chiave | Che cosa | Senza di essa |
|---|---|---|
| `pulka/cover/placeholder` | Ciò che mostra un gioco senza copertina, nella Libreria, nel Catalogo, nella scheda Home, nei Download e nella sua pagina: l'immagine riempie il quadrato della copertina (tagliata ai bordi, centrata, con gli angoli arrotondati); al massimo 512 × 512 | Un gamepad sul fondo della copertina |

Il `logo` del tema prende il posto del marchio di Pulka nell'intestazione e in Informazioni, e della sua icona nella schermata di caricamento (sopra lo stesso bagliore).

### Un esempio: Nightfall

Una cartella di tema completa, un cielo illuminato dalla luna di notte e all'alba, è nel repository di Pulka: [`docs/examples/themes/nightfall`](https://github.com/boreale-labs/Pulka/tree/main/docs/examples/themes/nightfall). Le sue immagini sono disegnate da `tools/make_example_theme.py`, qualche decina di KB ciascuna:

```
nightfall/
├── theme.theme
├── night.jpg, day.jpg             # lo sfondo, di notte e all'alba
├── logo-dark.png, logo-light.png  # il logo, 256 × 256
├── cover.png                      # un gioco senza copertina, 512 × 512
├── preview.png                    # la sua miniatura nell'elenco delle palette, 128 × 128
└── stars-night.png, stars-day.png # il tenue motivo delle finestre di dialogo, ripetuto
```

```ini
# Nightfall: la cartella di tema d'esempio di docs/themes.md. Le sue immagini sono
# disegnate da tools/make_example_theme.py. Copia l'intera cartella in
# config/boreale/pulka/themes/ sulla scheda SD.
name = Nightfall
author = Pulka
version = 1.0
description = A moonlit sky behind every screen, at night or at dawn.
icon = moon

# La miniatura del selettore, e l'immagine di un gioco senza copertina
preview = preview.png
image.pulka/cover/placeholder = cover.png

# Dietro ogni schermata: l'immagine riempie la finestra, le schede la lasciano trasparire un po'
background_fit = cover
surface_opacity = 0.88

# Un tenue motivo di stelle sulle finestre di dialogo, e qualche scintilla che si muove piano
# (mai con Preferenze › Aspetto › Effetti visivi su Meno movimento)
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

Per installarlo: copia l'intera cartella `nightfall` in `config/boreale/pulka/themes/` sulla scheda SD (`sd:/config/boreale/pulka/themes/nightfall/theme.theme`), poi scegli *Nightfall* in *Preferenze › Aspetto › Palette*. Ha entrambi i temi: *Preferenze › Aspetto › Tema* sceglie la notte o l'alba. Per iniziare un tema tuo, copialo con un altro nome di cartella, cambia il suo `name` e sostituisci le immagini.

## Se qualcosa non va

- La palette non è elencata: controlla che il file finisca con `.theme`, sia in `config/boreale/pulka/themes/` sulla scheda SD, e guarda il log della sessione per ciò che Pulka non ha potuto leggere.
- Una cartella di tema non è elencata: il suo file deve chiamarsi `theme.theme`, direttamente dentro la cartella; anche un'immagine che indica e che non c'è la esclude (il log dice quale).
- Un'immagine non compare: deve essere un PNG o un JPEG (non WebP) dentro la cartella del tema, scritta come è indicata (maiuscole e minuscole comprese).
- Nessuna particella: si muovono solo con *Preferenze › Aspetto › Effetti visivi* su *Sempre completi*, o su *Automatico* sulla TV, e si fermano dopo un minuto senza un pulsante premuto.
- Un testo è difficile da leggere: il log dice quale colore su quale sfondo, e di quanto; cambia uno dei due.
- Per tornare ai colori propri di Pulka: *Preferenze › Aspetto › Palette › Predefinita*.
