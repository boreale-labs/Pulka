<!-- translated from docs/downloads.md, sha256 e237f62e0449 -->
# Descargas

La página de un juego en el *Catálogo* agrega sus paquetes a las **Descargas**: su juego base, sus actualizaciones y su contenido adicional, cada uno un paquete. Se instalan uno tras otro. Cada paquete se instala a medida que llega, leído desde el servidor por rangos firmados (las solicitudes `Range` del cliente Lantern): no se escribe nada antes en la tarjeta SD, así que no ocupa más espacio que su instalación. Un paquete descargado por adelantado (ve abajo) se lee desde su archivo en la tarjeta SD, que el cliente verificó con el tamaño y el SHA-256 del servidor al escribirlo, y que se elimina una vez instalado el paquete.

## La cola

Cada juego muestra sus paquetes, con su progreso, su velocidad y el tiempo restante; las **Descargas** de la barra lateral muestran cuántos quedan y dónde están, desde cualquier pestaña.

- Ⓐ en un juego o un paquete: **Pausar** o **Reanudar** el paquete, **Reintentar**, o **Quitar** (lo que ya instaló se elimina).
- Las acciones propias de la cola: **Pausar todo**, **Reanudar todo**, **Quitar los instalados**.
- Un paquete que ya está en la consola no se instala de nuevo.

La cola se guarda en la tarjeta SD (`sd:/config/boreale/pulka/queue.json`). Una descarga interrumpida (Pulka cerrado, la consola apagada) queda en pausa en el siguiente inicio, y su instalación continúa desde donde se detuvo una vez reanudada.

## Cuando una descarga se detiene

Una conexión perdida o un servidor que no puede responder por ahora: Pulka lo intenta de nuevo por sí solo tres veces, desde donde se detuvo, y luego el paquete dice por qué falló y qué hacer:

| Dice | Qué hacer |
|---|---|
| conexión perdida, servidor no disponible | **Reintentar** cuando el servidor vuelva. Un servidor con dos direcciones: **Usar la otra dirección del servidor**. |
| acceso rechazado | El nombre de usuario o la contraseña: **Editar el servidor**. |
| ya no está en el servidor | El paquete cambió de nombre o de lugar: **Buscarlo en el catálogo** lo encuentra de nuevo. |
| clave del servidor no aceptada | El servidor muestra otra clave: olvida la anterior en su perfil y vuelve a confiar en él. Ve [Certificados](servers.md#certificados). |
| no hay suficiente espacio libre | Libera espacio en la tarjeta SD y luego **Reintentar**. |
| paquete dañado | Un contenido del paquete no es el que debería ser: el archivo en el servidor puede estar dañado. |

Un contenido que no está firmado por Nintendo detiene su paquete: puede haber sido modificado o dañado. **Instalar de todas formas** continúa, bajo tu propio riesgo.

## Instalar desde una URL

*Ayuda e info › Desarrollador › Instalar desde una URL* instala un paquete desde una dirección HTTPS en segundo plano: ningún diálogo bloquea la pantalla, la píldora del encabezado muestra *Instalando nombre · 34 %* con el resumen de las descargas, y un aviso indica cuándo termina o falla. Vuelve a elegir la misma entrada para cancelar (no queda nada de ella en la consola). Una instalación cada vez: la cola de descargas la espera, y se rechaza mientras se instala una descarga.

## Las Switch 2 Editions

Una **Switch 2 Edition** es la versión para Switch 2 de un juego de la primera Switch. Un servidor la coloca bajo ese juego, no como otro juego: el Catálogo muestra una sola carátula, y la página del juego tiene una línea para el **Juego base** y otra para la **Switch 2 Edition**.

- **En una Switch 2**, elige cuál instalar en la página del juego. *Instalar todo* toma la Switch 2 Edition cuando el servidor la tiene; la línea *Juego base* instala en su lugar el juego de la primera Switch.
- **En una primera Switch**, la edición nunca se ofrece: la consola no puede ejecutarla. Una primera Switch no muestra lo que está hecho solo para Switch 2: las Switch 2 Edition y los juegos de Switch 2, sus actualizaciones y contenidos adicionales, los paquetes NUP y el homebrew ofrecido solo para Switch 2. Lo que no se puede saber se sigue mostrando.
- Una vez instalada, la Biblioteca indica *Switch 2 Edition* junto a la versión del juego. Las actualizaciones y los contenidos adicionales del juego se muestran como antes.

## Paquetes NUP

Un servidor puede ofrecer un juego como paquete **NUP**, el formato que leen los launchers de la Switch 2. Pulka nunca lo instala: lo **descarga en la carpeta `/Games/` de la tarjeta SD**, y el launcher que instalaste (N Launcher, NX2 BreRun…) lo ejecuta.

- Los paquetes NUP son solo para Switch 2: una primera Switch no muestra ni los paquetes ni sus opciones. Un juego que el servidor ofrece como NUP y como paquete instalable aparece una sola vez, como instalable.
- **Juegos de Switch en una Switch 2**: la consola no puede instalarlos, así que Pulka deposita en la misma carpeta un NSP, NSZ, XCI o XCZ que no requiera nada más. Si ningún launcher de la tarjeta lee un **NSZ o XCZ**, Pulka ofrece antes de descargarlo **convertirlo** a NSP o XCI, o descargarlo tal como está. Al convertir se verifica cada contenido con su SHA-256, no se pide ninguna clave ni se cambia ninguna firma, y después se borra el archivo descargado. La tarjeta necesita espacio para los dos a la vez.
- El archivo se escribe como `/Games/<juego> [<id>][v<versión>].nup.part` y se renombra cuando su SHA-256 coincide con el del servidor: una descarga interrumpida no deja nada que un launcher tome por un juego completo, y continúa donde se quedó.
- Una tarjeta FAT32 no admite archivos de 4 GiB o más. **Dividir los paquetes NUP grandes en partes** está en **Automático** por defecto: Pulka consulta la tarjeta una vez (fija brevemente un archivo temporal a 4 GiB y lo borra) y escribe un paquete mayor en partes `….nup.001`, `….nup.002`… en una tarjeta FAT32, y en un solo archivo en una exFAT. Si no se puede saber (menos de unos 4 GiB libres), se usan partes. Elige **Siempre en partes** o **Nunca (un solo archivo)** para forzarlo.
- **Abrir en…** (en la página de un juego dejado, cuando Pulka se inició desde el menú de homebrew) lista los launchers encontrados en la tarjeta (`/switch/seedswap.nro`, `/switch/kgi/kgi.nro`, `/switch/nx2-flow/nx2-flow.nro`, `/switch/n-launcher/n-launcher.nro`, `/switch/nx2-brerun/nx2-brerun.nro`), cierra Pulka e inicia el que elijas. Solo se muestran los launchers que leen los archivos del juego. NX2 BreRun revisa `/Games/` y `/nx2-flow/games/` y no tiene ajuste para otra carpeta. nx2-flow y N Launcher leen una sola carpeta cada uno: cuando no es la carpeta de depósito, Pulka ofrece configurarla (la línea `games=` de `/nx2-flow/menu.cfg` o `/switch/n-launcher/menu.cfg`). El launcher deja entonces de mostrar los juegos de su carpeta anterior. Pulka no mueve ni elimina ningún archivo, y un juego preparado por nx2-flow deja de iniciar si mueves su archivo. Las demás líneas se conservan, se guarda una sola vez una copia como `menu.cfg.pulka.bak` (cópiala sobre `menu.cfg` para deshacer), y un archivo que Pulka no entiende por completo se deja como está: Pulka indica entonces qué carpeta elegir en el launcher. Para SeedSwap, Pulka ofrece agregar la carpeta de depósito a `dump_dirs` en `config/seedswap/config.ini` cuando SeedSwap no la lee: las demás líneas quedan como están, se guarda una copia como `config.ini.pulka.bak`, y no se escribe nada cuando el archivo supera los 4096 bytes que lee SeedSwap. SeedSwap lee los archivos `.nup` que están directamente en una carpeta, no las partes (`.nup.001`) ni las subcarpetas. La entrada solo aparece cuando uno de estos launchers está en la tarjeta. Se puede escribir otra carpeta para los paquetes en *Preferencias › Descargas › Carpeta de los paquetes NUP › Otra carpeta…*. **KaiHEN Game Installer** (`/switch/kgi/kgi.nro`), un fork de SeedSwap, lee los mismos formatos; para él, Pulka agrega de la misma forma la carpeta de depósito a `dump_dirs` en `config/kgi/config.ini`.
- Una versión más reciente del mismo juego sustituye a los archivos antiguos solo cuando está completa y verificada. **Quitar de Games** (en la página del juego) borra los archivos, nunca las partidas guardadas del launcher.
- La lista de lo depositado es `sd:/config/boreale/pulka/placed.json`. No se instala nada: el juego no figura en la lista de la consola.

## Copias de partidas

*Preferencias › Descargas › Copias de partidas* guarda las partidas de tus juegos en la tarjeta SD, en `sd:/config/boreale/pulka/saves/<title id>/`. **Copiar ahora todas las partidas** copia la partida de cada juego, de cada usuario de la consola; con **Copiar las partidas al abrir Pulka** (desactivado al principio) se hace en cada arranque, y la copia antes de una actualización (activada) cubre el juego que se va a actualizar. Una partida que no ha cambiado no se vuelve a copiar, se conservan las 10 últimas copias de cada usuario, y `history.json` al lado indica cuándo se hizo cada una, de quién es, la versión del juego y una huella de su contenido. **Copias en la tarjeta SD** las lista por juego con el espacio que ocupan; desde ahí o desde el menú del juego se puede restaurar una. Copiar solo lee las partidas; los datos que un juego descarga por su cuenta (BCAT) quedan fuera de la copia de todo.

**Volver a poner una copia.** La partida actual se copia primero en la tarjeta y esa copia se vuelve a leer; solo entonces se reemplaza, y lo escrito también se vuelve a leer. Si la copia necesita más espacio, la partida se amplía antes. Si la consola se queda sin energía o Pulka se detiene a medias, Pulka lo dice al abrirse de nuevo y ofrece volver a poner la partida de antes o dejar todo como está. No se escribe nada hasta que elijas.

### Si vienes de JKSV o Checkpoint

**Importar copias de JKSV y Checkpoint** añade a las copias de cada juego las que estas aplicaciones dejaron en la tarjeta SD, donde **Restaurar una copia guardada** las encuentra, con el nombre de la aplicación. Sus archivos solo se leen: no se cambia ni se borra nada de ellos, y no se escribe ninguna partida. El juego y el perfil salen de lo que escribió la aplicación: la nota que JKSV pone en la copia o, si no la hay, el nombre de la carpeta y una copia nombrada como la nombra JKSV; para Checkpoint, el identificador del juego de la carpeta y el apodo tras la fecha. Una copia cuyo juego o perfil no se pueda saber, ilegible o sin archivos se deja fuera y se nombra. Una segunda pasada no añade lo que ya está, y estas copias no cuentan entre las 10 ni se borran.

### Enviarlas a un servidor

**Enviar a un servidor** (desactivado al principio) envía las copias a uno de tus servidores, para que no estén solo en la tarjeta SD. Pulka pregunta antes y nombra el servidor. Se cifran en la consola con una clave de tu **frase de recuperación**, la misma que la de las [copias cifradas de Pulka](servers.md): el servidor no puede leerlas, pero ve el juego, la fecha, el tamaño y el nombre de la consola. Desde entonces, después de cada copia sale la copia más reciente de cada juego y usuario que el servidor no tiene, y las partidas se copian cada vez que se abre Pulka. Un envío interrumpido sigue donde estaba. **Sincronizar ahora** copia y envía al momento; **Frase de recuperación** vuelve a mostrar las palabras. Se necesita un servidor que acepte partidas cifradas y el derecho a partidas en tu cuenta. Una cuenta llena no borra nada: Pulka lo avisa, y tú borras copias antiguas en la página web del servidor. Nunca se escribe en una partida de la consola. Entre las partidas de un juego en el servidor, las enviadas así aparecen como **Cifrada** y allí solo se pueden borrar.

## Ajustes

Bajo la cola, y en [`config.json`](../config.md):

- La consola nunca entra en suspensión por sí sola mientras hay descargas (no hay nada que ajustar). *Preferencias › Controles y reposo › Mantener la consola despierta* la mantiene despierta mientras Pulka está abierto. Con *Luz de los controles* activada, la luz HOME de un Joy-Con derecho o de un Pro Controller pulsa durante una descarga y parpadea si una falló, hasta que abras esta pantalla; con *Respuesta háptica*, el control vibra cuando una descarga termina o falla.
- **Compartir homebrews con la red** (desactivado de forma predeterminada): consulta [Servidores › Homebrew](servers.md#homebrew).
- **Conexiones por descarga**, de 1 a 8 (4 de forma predeterminada): cuántos fragmentos de un paquete (de 2 a 8 MB cada uno, según la velocidad real y la memoria libre de la consola) se descargan a la vez de un servidor de biblioteca. Se instalan en orden, a medida que llegan, y un fragmento interrumpido continúa donde se detuvo. Si la red o el servidor no dan abasto, Pulka abre menos conexiones y luego vuelve a su ajuste. Iniciado desde el Álbum, abre dos como máximo. Una instalación desde una URL y la descarga de un paquete NUP abren la misma cantidad y continúan con una sola si falla una solicitud.
- **Descargar por adelantado**: mientras un paquete se instala, el siguiente o los dos siguientes se descargan en la tarjeta SD, cuando tiene espacio para ellos y su instalación; su instalación comienza entonces desde el archivo. Cada uno ocupa su tamaño dos veces en la tarjeta SD hasta que se instala (desactivado de forma predeterminada).
- **Tengo un launcher para los paquetes NUP** (desactivado por defecto) y **Dividir los paquetes NUP grandes en partes** (Automático por defecto): consulta *Paquetes NUP* más arriba.

## Antes de la primera instalación

Los juegos instalados así necesitan sys-patch o sigpatches para arrancar. Cuando Pulka no encuentra ninguno en la consola, lo dice antes de instalar y pregunta si quieres continuar.

Volver al [README](../../README.md).
