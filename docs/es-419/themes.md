<!-- translated from docs/themes.md, sha256 178e37a40bad -->
# Temas

Pulka toma cada color de su tema: el tema claro u oscuro, y encima una **paleta**. La paleta puede ser la propia de Pulka, una de las paletas que lo acompañan, o un tema propio: un archivo de colores, o una carpeta que además trae imágenes (un fondo, un logo, la imagen de un juego sin portada, decoraciones). Un cambio se ve de inmediato, en todas las pantallas, sin reiniciar.

## Elegir una paleta

*Preferencias › Apariencia › Paleta* lista:

- **Predeterminada**: los colores propios de Pulka, azul marino o blanco frío.
- Las paletas que vienen con Pulka:

  | Paleta | Tema | Cómo se ve |
  |---|---|---|
  | Paisaje | claro y oscuro | La noche de auroras boreales sobre un lago, o su amanecer en el tema claro, como en los sitios web de Boréale, detrás de cada pantalla; las tarjetas la dejan entrever un poco |
  | Alto contraste oscuro | oscuro | Blanco sobre negro, un aro de foco amarillo, más grueso |
  | Alto contraste claro | claro | Negro sobre blanco, un aro de foco azul profundo, más grueso |
  | Océano | oscuro | Azul profundo, un acento azul cielo |
  | Amatista | claro y oscuro | Violeta, según el tema elegido |
  | Arena | claro | Papel cálido, un acento terracota |
  | Invierno, Día de San Valentín, Año Nuevo lunar, Primavera, Verano, Otoño, Halloween, Navidad, Nochevieja | claro y oscuro | Una por cada estación y festividad: escarcha y plata, rosa, laca roja y oro, flores de cerezo, mar y atardecer, arce, calabaza en una noche violeta, pino y oro, medianoche y champán |
  | Según la estación | claro y oscuro | La del día, según el calendario: Halloween desde el 17 de octubre, Navidad en diciembre, y así sucesivamente. Cambia sola: el día en que empieza una estación o una festividad, las pantallas toman su paleta a medianoche, o en cuanto la consola se reactiva. Las estaciones son las del hemisferio norte; la [guía de temas](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-seasons) de Aurore tiene los días exactos |

- Tus propios temas (más abajo), por sus nombres.

Cada fila muestra una muestra de los colores de la paleta, su fondo con su superficie como un anillo y su motivo en su acento (un copo de nieve para Invierno, una calabaza para Halloween, una ola para Océano…), o la miniatura propia del tema cuando la tiene.

Las estaciones y las festividades también tienen unas pocas partículas que flotan suavemente detrás de las pantallas: nieve para Invierno y Navidad, pétalos para Primavera, hojas para Otoño, brasas para Halloween, confeti para Nochevieja, corazones para el Día de San Valentín, destellos dorados para el Año Nuevo lunar (ninguna en Verano). Solo se mueven mientras se permite el movimiento: con *Preferencias › Apariencia › Efectos visuales* en *Menos movimiento*, o en *Automático* con la consola en las manos, la paleta se muestra sin ellas. Tras un minuto sin presionar ningún botón se desvanecen y se detienen, y vuelven con la siguiente pulsación.

La misma lista está al final de *Preferencias › Apariencia › Tema* y del botón de tema del encabezado (o **−**, y luego *Tema*). Una paleta hecha para un solo tema (Océano, Arena, las de alto contraste) también cambia Pulka a ese tema; una hecha para ambos sigue a *Preferencias › Apariencia › Tema*. Elegir entonces el otro tema también cambia la paleta: a su otra mitad cuando la tiene (Alto contraste claro y Alto contraste oscuro), y si no, de vuelta a Predeterminada; el selector de tema indica cuál de las dos de antemano. La elección se guarda en [`config.json`](../config.md) (`theme_file`).

## Tus propios temas

Un tema es un pequeño archivo de texto cuyo nombre termina en `.theme`, o, cuando tiene imágenes, una carpeta que contiene su archivo, llamado `theme.theme`, y sus imágenes ([más abajo](#carpetas-de-tema-e-imágenes)). Ponlo en la carpeta `themes` de la carpeta de datos de Pulka:

- en la consola: `sd:/config/boreale/pulka/themes/` (crea la carpeta: Pulka no lo hace);
- en el simulador de escritorio: `pulka_data/themes/`, junto a `config.json`.

Luego abre de nuevo *Preferencias › Apariencia › Paleta*: el tema aparece listado por su `name`. Un archivo que Pulka no puede leer en absoluto se deja fuera de la lista; una línea que no puede leer se omite. En ambos casos, lo que estaba mal (el archivo y la línea) se escribe en el registro de la sesión (`logs/sessions/` en la carpeta de datos), con una advertencia cuando un texto sería difícil de leer sobre su fondo.

### El más corto

Tres líneas: un nombre, el tema del que parte y un color de acento. Pulka deduce el resto (el aro de foco, los interruptores, los botones, la pestaña elegida), manteniendo el texto legible.

```ini
name = Mint
inherit = dark
accent = #3ddc97
```

### Lo que puede decir un archivo

```ini
# Se muestra en la lista
name = Dusk
author = You

# De qué parte: light, dark, una de las paletas de arriba
# (builtin:ocean, builtin:sand, builtin:amethyst, builtin:high-contrast-dark,
# builtin:high-contrast-light) u otro archivo de la carpeta. Oscuro si falta.
inherit = dark

# Unos pocos colores, de los que se deducen todos los demás
background = #1b1626
surface = #251e33
text = #f1ecf8
accent = #ff8fab
warning = #ffc861
danger = #ff6b6b
```

- Los colores se escriben `#rgb`, `#rrggbb`, `#rrggbbaa`, `rgb(r, g, b)` o `rgba(r, g, b, a)` (`a` de 0 a 1).
- Las secciones `[light]` y `[dark]` contienen lo que es solo para un tema: con ambas, el archivo sigue a *Preferencias › Apariencia › Tema*.
- `[colors]` define cualquier color individual por su clave (la lista está en la [guía de temas de Aurore](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#every-key)), como `cadran/text3` para el texto más discreto o `aurore/sidebar/background` para la barra lateral.
- `counterpart = other.theme` (o una paleta, `builtin:ocean`), en un archivo hecho para un solo tema: el archivo con el otro tema, el mismo aspecto en claro u oscuro. Elegir el otro tema cambia a él.
- `icon = moon` es el motivo que muestra su fila en la lista de paletas: `snowflake`, `heart`, `lantern`, `blossom`, `sun`, `wave`, `leaf`, `pumpkin`, `tree`, `firework`, `gem`, `dune`, `contrast`, `moon`, `bolt`, `sparkle` (el predeterminado), o cualquier otro de los [íconos de Aurore](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-format).
- `background_image = picture.jpg` pone una imagen detrás de cada pantalla; las imágenes y las claves que las usan están [más abajo](#carpetas-de-tema-e-imágenes).
- `@include other.inc` lee en ese lugar las líneas de otro archivo de la carpeta (nómbrelo `.inc`, para que no aparezca en la lista).
- Las líneas que empiezan con `#` son comentarios; una línea posterior prevalece sobre una anterior.

### Los colores propios de Pulka

Además de las claves de Aurore, un archivo puede definir los colores del dial de la pantalla de carga:

| Clave | Qué |
|---|---|
| `pulka/dial/line` | Sus anillos y minutos, dibujados tenues |
| `pulka/dial/track` | El carril del día |
| `pulka/dial/teal` | Su resplandor y el arco del día, tenues |

Por lo demás, la pantalla de carga toma el fondo del tema (o su imagen de fondo) y su texto. El logo de Pulka conserva sus propios colores, a menos que el tema traiga un logo propio (más abajo).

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

Un tema con imágenes es una carpeta dentro de `themes/`, con el nombre del tema, que contiene su archivo `theme.theme` y sus imágenes (PNG o JPEG), junto a él o en subcarpetas:

```
config/boreale/pulka/themes/
├── mint.theme          # un solo archivo
└── nightfall/          # una carpeta de tema
    ├── theme.theme
    ├── night.jpg
    └── logo-dark.png
```

Una imagen se nombra en relación con el archivo del tema y debe quedarse dentro de la carpeta del tema: una ruta absoluta, un `..` que salga de ella o un enlace a un archivo fuera de ella se rechaza, y la línea se omite (el registro de la sesión dice cuál). Cada clave de abajo se puede escribir al principio, para ambos temas, o en `[light]` o `[dark]` para uno solo; `none` quita una imagen que el tema hereda. Sin estas claves, nada cambia.

**El fondo**

| Clave | Valores | Qué |
|---|---|---|
| `background_image` | una imagen, o `none` | Detrás de cada pantalla, la pantalla de carga incluida |
| `background_fit` | `cover` (el predeterminado), `contain`, `tile`, `center` | `cover` llena la pantalla, recortada en sus bordes; `contain` la muestra entera; `tile` la repite; `center` la pone en el medio tal cual |
| `background_dim` | de 0 a 1 (0.35 de forma predeterminada) | Un velo del color de fondo del tema sobre la imagen, para que el texto se lea: 0 muestra la imagen tal cual |
| `surface_opacity` | de 0 a 1 (1 de forma predeterminada) | Qué tan opacas son las tarjetas, los mosaicos, los chips, la barra lateral y las fichas sobre la imagen: por debajo de 1, la imagen se transparenta un poco a través de ellos |

Una imagen cargada o brillante pide un velo más fuerte (0.5 a 0.7). El registro de la sesión advierte cuando el texto se leería mal sobre la imagen bajo su velo.

**El logo, los íconos y las imágenes de Pulka**

| Clave | Qué |
|---|---|
| `logo` | La marca de Pulka en el encabezado y en Información, y su ícono en la pantalla de carga, ajustados a su cuadrado |
| `icon.<name>` | Uno de los íconos de las pantallas (`settings`, `info`, `gamepad`…: [los nombres](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#logos-and-images)); `icon.<name>.tint = true` dibuja una forma blanca (o negra) en el color del momento del ícono |
| `image.pulka/cover/placeholder` | La imagen de un juego sin portada ([las imágenes propias de Pulka](#las-imágenes-propias-de-pulka)) |
| `preview` | La miniatura del tema en la lista de paletas, en lugar de la muestra de sus colores: una imagen cuadrada, de al menos 72 × 72 |

**Decoraciones**

| Clave | Qué |
|---|---|
| `backdrop.header`, `backdrop.sidebar`, `backdrop.dialog` | Una imagen sobre el encabezado, la barra lateral, o el panel de los diálogos y las fichas, bajo su texto: mantenla tenue |
| `decor.top`, `decor.bottom` | Una franja a lo largo del borde superior o inferior de la pantalla, detrás de las pantallas (carámbanos, una guirnalda, un banco de nieve): un PNG con transparencia, dentro de las primeras 30 unidades del encabezado o las últimas 20 del pie |
| `<key>_fit`, `<key>_opacity`, `decor.top_height`, `decor.bottom_height` | Cómo llena cada una su área (como `background_fit`), su opacidad, la altura de una franja |
| `particles` | `snow`, `leaves`, `petals`, `embers`, `confetti`, `sparkles`, `hearts`, `bubbles`, o `none` |
| `particles_density` | `low` (el predeterminado), `medium`, `high`, o de 0 a 1 |
| `particles_color` | Hasta cinco colores, separados por comas (de la paleta de forma predeterminada) |
| `particles_speed`, `particles_layer` | de 0.25 a 4 veces más rápido; `back` (el predeterminado: detrás de las pantallas, entre las tarjetas) o `front` (sobre ellas, más tenue) |

Las partículas siguen las mismas reglas que las de las paletas de estación (arriba): solo se mueven mientras se permite el movimiento, nunca con *Menos movimiento* ni con la consola en las manos en *Automático*, y se detienen tras un minuto sin presionar ningún botón. La [guía de temas](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#theme-folders-and-pictures) de Aurore tiene todos los detalles.

### Las imágenes propias de Pulka

Una carpeta de tema (arriba) puede reemplazar estas imágenes de Pulka (`image.<key> = file.png`, en la carpeta del tema, PNG o JPEG):

| Clave | Qué | Sin ella |
|---|---|---|
| `pulka/cover/placeholder` | Lo que muestra un juego sin portada, en la Biblioteca, el Catálogo, la pestaña Inicio, las Descargas y en su página: la imagen llena el cuadrado de la portada (recortada en sus bordes, centrada, con las esquinas redondeadas); de 512 × 512 como máximo | Un control sobre el fondo de la portada |

El `logo` del tema ocupa el lugar de la marca de Pulka en el encabezado y en Información, y de su ícono en la pantalla de carga (sobre el mismo resplandor).

### Un ejemplo: Nightfall

Una carpeta de tema completa, un cielo iluminado por la luna de noche y al amanecer, está en el repositorio de Pulka: [`docs/examples/themes/nightfall`](https://github.com/boreale-labs/Pulka/tree/main/docs/examples/themes/nightfall). Sus imágenes las dibuja `tools/make_example_theme.py`, de unas pocas decenas de KB cada una:

```
nightfall/
├── theme.theme
├── night.jpg, day.jpg             # el fondo, de noche y al amanecer
├── logo-dark.png, logo-light.png  # el logo, 256 × 256
├── cover.png                      # un juego sin portada, 512 × 512
├── preview.png                    # su miniatura en la lista de paletas, 128 × 128
└── stars-night.png, stars-day.png # el patrón tenue de los diálogos, en mosaico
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

Para instalarlo: copia toda la carpeta `nightfall` en `config/boreale/pulka/themes/` de la tarjeta SD (`sd:/config/boreale/pulka/themes/nightfall/theme.theme`), y luego elige *Nightfall* en *Preferencias › Apariencia › Paleta*. Tiene ambos temas: *Preferencias › Apariencia › Tema* elige la noche o el amanecer. Para empezar un tema propio, cópialo con otro nombre de carpeta, cambia su `name` y reemplaza las imágenes.

## Si algo se ve mal

- La paleta no aparece en la lista: comprueba que el archivo termina en `.theme`, está en `config/boreale/pulka/themes/` de la tarjeta SD, y consulta el registro de la sesión para ver qué no pudo leer Pulka.
- Una carpeta de tema no aparece en la lista: su archivo debe llamarse `theme.theme`, justo dentro de la carpeta; una imagen que nombra y que no está allí también la deja fuera (el registro dice cuál).
- Una imagen no se muestra: debe ser un PNG o un JPEG (no WebP) dentro de la carpeta del tema, nombrada tal como está escrita (mayúsculas y minúsculas incluidas).
- Sin partículas: solo se mueven con *Preferencias › Apariencia › Efectos visuales* en *Siempre completos*, o en *Automático* en la TV, y se detienen tras un minuto sin presionar ningún botón.
- Un texto es difícil de leer: el registro dice qué color sobre qué fondo, y por cuánto; cambia uno de los dos.
- Para volver a los colores propios de Pulka: *Preferencias › Apariencia › Paleta › Predeterminada*.
