<!-- translated from docs/themes.md, sha256 178e37a40bad -->
# Temas

Pulka toma todos sus colores de su tema: el tema claro o el oscuro, y encima una **paleta**. La paleta puede ser la propia de Pulka, una de las paletas que lo acompañan o un tema tuyo: un archivo de colores, o una carpeta que además trae imágenes (un fondo, un logotipo, la imagen de un juego sin carátula, decoraciones). Un cambio se ve al instante, en todas las pantallas, sin reiniciar.

## Elegir una paleta

*Preferencias › Apariencia › Paleta* enumera:

- **Predeterminada**: los colores propios de Pulka, azul marino o blanco frío.
- Las paletas que vienen con Pulka:

  | Paleta | Tema | Cómo se ve |
  |---|---|---|
  | Paisaje | claro y oscuro | La noche de auroras boreales sobre un lago, o su amanecer en el tema claro, como en los sitios web de Boréale, detrás de cada pantalla; las tarjetas la dejan entrever un poco |
  | Alto contraste oscuro | oscuro | Blanco sobre negro, un anillo de foco amarillo, más grueso |
  | Alto contraste claro | claro | Negro sobre blanco, un anillo de foco azul intenso, más grueso |
  | Océano | oscuro | Azul profundo, un acento azul cielo |
  | Amatista | claro y oscuro | Violeta, según el tema elegido |
  | Arena | claro | Papel cálido, un acento terracota |
  | Invierno, San Valentín, Año Nuevo lunar, Primavera, Verano, Otoño, Halloween, Navidad, Nochevieja | claro y oscuro | Una para cada estación y festividad: escarcha y plata, rosa, laca roja y oro, flores de cerezo, mar y puesta de sol, arce, calabaza en una noche violeta, pino y oro, medianoche y champán |
  | Según la estación | claro y oscuro | La del día, según el calendario: Halloween desde el 17 de octubre, Navidad en diciembre, y así sucesivamente. Cambia sola: el día en que empieza una estación o una festividad, las pantallas toman su paleta a medianoche, o en cuanto la consola se despierta. Las estaciones son las del hemisferio norte; la [guía de temas](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-seasons) de Aurore tiene los días exactos |

- Tus propios temas (más abajo), por sus nombres.

Cada fila muestra una muestra de los colores de la paleta, su fondo con su superficie como un anillo y su motivo con su acento (un copo de nieve para Invierno, una calabaza para Halloween, una ola para Océano…), o la miniatura propia del tema cuando la tiene.

Las estaciones y las festividades también tienen unas pocas partículas que flotan suavemente detrás de las pantallas: nieve para Invierno y Navidad, pétalos para Primavera, hojas para Otoño, brasas para Halloween, confeti para Nochevieja, corazones para San Valentín, destellos dorados para el Año Nuevo lunar (ninguna en Verano). Solo se mueven mientras se permite el movimiento: con *Preferencias › Apariencia › Efectos visuales* en *Menos movimiento*, o en *Automático* con la consola en las manos, la paleta se muestra sin ellas. Tras un minuto sin pulsar ningún botón se desvanecen y se detienen, y vuelven con la siguiente pulsación.

La misma lista está al final de *Preferencias › Apariencia › Tema* y del botón de tema de la cabecera (o **−**, y después *Tema*). Una paleta hecha para un solo tema (Océano, Arena, las de alto contraste) también cambia Pulka a ese tema; una hecha para los dos sigue *Preferencias › Apariencia › Tema*. Elegir entonces el otro tema cambia también la paleta: a su otra mitad cuando la tiene (Alto contraste claro y Alto contraste oscuro), y si no, vuelve a Predeterminada; el selector de tema indica antes cuál. La elección se guarda en [`config.json`](../config.md) (`theme_file`).

## Tus propios temas

Un tema es un pequeño archivo de texto cuyo nombre termina en `.theme` o, cuando tiene imágenes, una carpeta que contiene su archivo, llamado `theme.theme`, y sus imágenes ([más abajo](#carpetas-de-tema-e-imágenes)). Ponlo en la carpeta `themes` de la carpeta de datos de Pulka:

- en la consola: `sd:/config/boreale/pulka/themes/` (crea la carpeta: Pulka no lo hace);
- en el simulador de escritorio: `pulka_data/themes/`, junto a `config.json`.

Después vuelve a abrir *Preferencias › Apariencia › Paleta*: el tema aparece con su `name`. Un archivo que Pulka no puede leer en absoluto se deja fuera de la lista; una línea que no puede leer se omite. En ambos casos, lo que estaba mal (el archivo y la línea) se escribe en el registro de la sesión (`logs/sessions/` en la carpeta de datos), con un aviso cuando un texto sería difícil de leer sobre su fondo.

### El más corto

Tres líneas: un nombre, el tema del que parte y un color de acento. Pulka deduce el resto (el anillo de foco, los interruptores, los botones, la pestaña elegida), manteniendo el texto legible.

```ini
name = Mint
inherit = dark
accent = #3ddc97
```

### Qué puede decir un archivo

```ini
# Shown in the list
name = Dusk
author = You

# What it starts from: light, dark, one of the palettes above
# (builtin:ocean, builtin:sand, builtin:amethyst, builtin:high-contrast-dark,
# builtin:high-contrast-light) or another file of the folder. Dark if absent.
inherit = dark

# A few colours, from which every other one is worked out
background = #1b1626
surface = #251e33
text = #f1ecf8
accent = #ff8fab
warning = #ffc861
danger = #ff6b6b
```

- Los colores se escriben `#rgb`, `#rrggbb`, `#rrggbbaa`, `rgb(r, g, b)` o `rgba(r, g, b, a)` (`a` de 0 a 1).
- Las secciones `[light]` y `[dark]` contienen lo que es solo para un tema: con las dos, el archivo sigue *Preferencias › Apariencia › Tema*.
- `[colors]` define cualquier color suelto por su clave (la lista está en la [guía de temas de Aurore](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#every-key)), como `cadran/text3` para el texto más discreto o `aurore/sidebar/background` para la barra lateral.
- `counterpart = other.theme` (o una paleta, `builtin:ocean`), en un archivo hecho para un solo tema: el archivo con el otro tema, el mismo aspecto en claro o en oscuro. Elegir el otro tema cambia a él.
- `icon = moon` es el motivo que muestra su fila en la lista de paletas: `snowflake`, `heart`, `lantern`, `blossom`, `sun`, `wave`, `leaf`, `pumpkin`, `tree`, `firework`, `gem`, `dune`, `contrast`, `moon`, `bolt`, `sparkle` (el predeterminado), o cualquier otro de los [iconos de Aurore](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-format).
- `background_image = picture.jpg` pone una imagen detrás de cada pantalla; las imágenes y las claves que las usan están [más abajo](#carpetas-de-tema-e-imágenes).
- `@include other.inc` lee en ese punto las líneas de otro archivo de la carpeta (llámalo `.inc`, para que no aparezca en la lista).
- Las líneas que empiezan por `#` son comentarios; una línea posterior prevalece sobre una anterior.

### Los colores propios de Pulka

Además de las claves de Aurore, un archivo puede definir los colores del dial de la pantalla de carga:

| Clave | Qué |
|---|---|
| `pulka/dial/line` | Sus anillos y minutos, dibujados tenues |
| `pulka/dial/track` | La pista del día |
| `pulka/dial/teal` | Su resplandor y el arco del día, tenues |

Por lo demás, la pantalla de carga toma el fondo del tema (o su imagen de fondo) y su texto. El logotipo de Pulka conserva sus propios colores, salvo que el tema traiga un logotipo propio (más abajo).

### Dos temas en un archivo

Este es claro en el tema claro y oscuro en el tema oscuro:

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

## Carpetas de tema e imágenes

Un tema con imágenes es una carpeta en `themes/`, con el nombre del tema, que contiene su archivo `theme.theme` y sus imágenes (PNG o JPEG), junto a él o en subcarpetas:

```
config/boreale/pulka/themes/
├── mint.theme          # un solo archivo
└── nightfall/          # una carpeta de tema
    ├── theme.theme
    ├── night.jpg
    └── logo-dark.png
```

Una imagen se nombra respecto al archivo del tema y debe quedarse en la carpeta del tema: una ruta absoluta, un `..` que salga de ella o un enlace a un archivo fuera de ella se rechaza, y la línea se omite (el registro de la sesión dice cuál). Cada clave siguiente puede escribirse arriba, para los dos temas, o en `[light]` o `[dark]` para uno; `none` quita una imagen que el tema hereda. Sin estas claves, nada cambia.

**El fondo**

| Clave | Valores | Qué |
|---|---|---|
| `background_image` | una imagen, o `none` | Detrás de cada pantalla, la pantalla de carga incluida |
| `background_fit` | `cover` (el predeterminado), `contain`, `tile`, `center` | `cover` llena la pantalla, recortada en sus bordes; `contain` la muestra entera; `tile` la repite; `center` la pone en el centro tal cual |
| `background_dim` | de 0 a 1 (0,35 de forma predeterminada) | Un velo del color de fondo del tema sobre la imagen, para que el texto se lea: 0 muestra la imagen tal cual |
| `surface_opacity` | de 0 a 1 (1 de forma predeterminada) | Cuán opacas son las tarjetas, los mosaicos, los chips, la barra lateral y las hojas sobre la imagen: por debajo de 1, la imagen se transparenta un poco a través de ellos |

Una imagen recargada o clara pide un velo más fuerte (de 0,5 a 0,7). El registro de la sesión avisa cuando el texto se leería mal sobre la imagen bajo su velo.

**El logotipo, los iconos y las imágenes de Pulka**

| Clave | Qué |
|---|---|
| `logo` | La marca de Pulka en la cabecera y en Acerca de, y su icono en la pantalla de carga, ajustados a su cuadrado |
| `icon.<name>` | Uno de los iconos de las pantallas (`settings`, `info`, `gamepad`…: [los nombres](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#logos-and-images)); `icon.<name>.tint = true` dibuja una forma blanca (o negra) en el color del icono en cada momento |
| `image.pulka/cover/placeholder` | La imagen de un juego sin carátula ([las imágenes propias de Pulka](#las-imágenes-propias-de-pulka)) |
| `preview` | La miniatura del tema en la lista de paletas, en lugar de la muestra de sus colores: una imagen cuadrada, de 72 × 72 como mínimo |

**Decoraciones**

| Clave | Qué |
|---|---|
| `backdrop.header`, `backdrop.sidebar`, `backdrop.dialog` | Una imagen sobre la cabecera, la barra lateral o el panel de los diálogos y las hojas, bajo su texto: que sea tenue |
| `decor.top`, `decor.bottom` | Una franja a lo largo del borde superior o inferior de la pantalla, detrás de las pantallas (carámbanos, una guirnalda, una ventisca de nieve): un PNG con transparencia, dentro de las primeras 30 unidades de la cabecera o las últimas 20 del pie |
| `<key>_fit`, `<key>_opacity`, `decor.top_height`, `decor.bottom_height` | Cómo llena cada una su área (como `background_fit`), su opacidad, la altura de una franja |
| `particles` | `snow`, `leaves`, `petals`, `embers`, `confetti`, `sparkles`, `hearts`, `bubbles`, o `none` |
| `particles_density` | `low` (el predeterminado), `medium`, `high`, o de 0 a 1 |
| `particles_color` | Hasta cinco colores, separados por comas (los de la paleta de forma predeterminada) |
| `particles_speed`, `particles_layer` | de 0,25 a 4 veces más rápido; `back` (el predeterminado: detrás de las pantallas, entre las tarjetas) o `front` (sobre ellas, más tenues) |

Las partículas siguen las mismas reglas que las de las paletas estacionales (más arriba): solo se mueven mientras se permite el movimiento, nunca con *Menos movimiento* ni en las manos con *Automático*, y se detienen tras un minuto sin pulsar ningún botón. La [guía de temas](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#theme-folders-and-pictures) de Aurore tiene todos los detalles.

### Las imágenes propias de Pulka

Una carpeta de tema (más arriba) puede sustituir estas imágenes de Pulka (`image.<key> = file.png`, en la carpeta del tema, PNG o JPEG):

| Clave | Qué | Sin ella |
|---|---|---|
| `pulka/cover/placeholder` | Lo que muestra un juego sin carátula, en la Biblioteca, el Catálogo, la pestaña Inicio, las Descargas y en su página: la imagen llena el cuadrado de la carátula (recortada en sus bordes, centrada, con las esquinas redondeadas); de 512 × 512 como máximo | Un mando de juego sobre el fondo de la carátula |

El `logo` del tema ocupa el lugar de la marca de Pulka en la cabecera y en Acerca de, y de su icono en la pantalla de carga (sobre el mismo resplandor).

### Un ejemplo: Nightfall

En el repositorio de Pulka hay una carpeta de tema completa, un cielo iluminado por la luna de noche y al amanecer: [`docs/examples/themes/nightfall`](https://github.com/boreale-labs/Pulka/tree/main/docs/examples/themes/nightfall). Sus imágenes las dibuja `tools/make_example_theme.py`, de unas pocas decenas de KB cada una:

```
nightfall/
├── theme.theme
├── night.jpg, day.jpg             # el fondo, de noche y al amanecer
├── logo-dark.png, logo-light.png  # el logotipo, 256 × 256
├── cover.png                      # un juego sin carátula, 512 × 512
├── preview.png                    # su miniatura en la lista de paletas, 128 × 128
└── stars-night.png, stars-day.png # el tenue patrón de los diálogos, en mosaico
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

Para instalarlo: copia la carpeta `nightfall` entera en `config/boreale/pulka/themes/` de la tarjeta SD (`sd:/config/boreale/pulka/themes/nightfall/theme.theme`) y elige después *Nightfall* en *Preferencias › Apariencia › Paleta*. Tiene los dos temas: *Preferencias › Apariencia › Tema* elige la noche o el amanecer. Para empezar un tema propio, cópialo con otro nombre de carpeta, cambia su `name` y sustituye las imágenes.

## Si algo se ve mal

- La paleta no aparece en la lista: comprueba que el archivo termina en `.theme`, que está en `config/boreale/pulka/themes/` de la tarjeta SD, y mira el registro de la sesión para saber qué no pudo leer Pulka.
- Una carpeta de tema no aparece en la lista: su archivo debe llamarse `theme.theme`, justo dentro de la carpeta; una imagen que nombra y que no está allí también la deja fuera (el registro dice cuál).
- Una imagen no se muestra: debe ser un PNG o un JPEG (no WebP) dentro de la carpeta del tema, con el nombre tal como está escrito (mayúsculas y minúsculas incluidas).
- Sin partículas: solo se mueven con *Preferencias › Apariencia › Efectos visuales* en *Siempre completos*, o en *Automático* en la tele, y se pausan tras un minuto sin pulsar ningún botón.
- Un texto es difícil de leer: el registro dice qué color sobre qué fondo, y por cuánto; cambia uno de los dos.
- Para volver a los colores propios de Pulka: *Preferencias › Apariencia › Paleta › Predeterminada*.
