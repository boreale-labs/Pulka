<!-- translated from docs/homebrew-sources.md, sha256 4d01820edb50 -->
# Fuentes de homebrew

Una fuente es una lista de homebrew que alguien publica en un sitio web. Pulka lee [Bivouac](https://bivouac.boreale.dev/) desde el primer inicio: el índice del proyecto Boréale, que abre cada archivo de la lista y dice qué ha encontrado. Puedes añadir otras fuentes con el mismo formato. No necesitan ningún servidor de biblioteca.

## Dónde aparecen

En el **Catálogo** y la **Biblioteca**, elige **Homebrew**. El de tus servidores y el de tus fuentes están juntos; el primer botón deja solo uno de ellos, el siguiente una categoría. El nombre de la fuente está escrito en cada homebrew que no viene de Bivouac. El mismo homebrew en dos fuentes tiene dos líneas: son dos archivos.

El orden es la nota, la mejor primero. **Ordenar y filtrar** tiene los demás.

## Antes de instalar

Un homebrew puede hacer cualquier cosa en la consola. Su ficha le pone una **nota sobre cinco**, según hechos que su fuente ha comprobado, y dice en una línea qué conviene saber antes de instalarlo: abre la línea para ver el resto.

| Qué se dice | Qué significa |
|---|---|
| Actúa sobre el sistema | Actúa sobre el arranque de la consola, su software de sistema, su hardware o sus archivos de sistema. La señal es la misma para todos: viene de lo que hace el homebrew, nunca de lo que admite su autor. |
| Lo que documenta su autor | Una información, con la manera de protegerse. No le quita nada al homebrew: ni su nota ni su sitio. |
| Aún sin nota | Falta una respuesta para poner una nota. No es nada en contra del homebrew. |
| Riesgos sin revisar | Nadie ha mirado. No es mala señal ni una promesa. |
| Ningún riesgo conocido | Alguien ha buscado y no ha encontrado ninguno. No es una promesa. |

Cuando un error puede bloquear la consola o dañarla, Pulka lo pregunta una sola vez, manteniendo el botón.

## Instalar y actualizar

El archivo viene de la página de su autor. Pulka compara su tamaño y su SHA-256 con lo que da la fuente antes de escribir nada, y no instala nada si difieren. Lo que un homebrew necesita se ofrece con él. Un archivo de ajustes que ya esté en `sd:/config/` nunca se sobrescribe. Una ruta fuera de `sd:/switch/` y `sd:/config/` se muestra primero. Un archivo que Pulka no sabe abrir (un `.7z`) queda en tus manos: su página se abre como código QR.

- **Las actualizaciones** vienen de la fuente desde la que se instaló el homebrew, nunca de otra. **Actualizar todo** incluye las de los servidores y las de las fuentes.
- **Reinicio**: un homebrew que arranca con la consola funciona después de reiniciarla. Pulka lo dice.
- **Ya no está en su fuente**: se queda en la tarjeta SD y sigue funcionando, sin actualizaciones.
- **Instalado a mano**: Pulka reconoce el archivo exacto de una fuente y puede **seguir sus actualizaciones**. Si solo coincide el nombre, pregunta antes de sustituir nada.
- **Sin mantenimiento**: la ficha pone arriba los sustitutos, el mejor valorado primero.

## Tu campamento, entre el teléfono y la consola

«Mi campamento» es la lista de homebrew que guardas en el sitio de Bivouac. En el menú de los homebrew, **Mi campamento de Bivouac** lo pasa en ambos sentidos con un código QR.

- **Enviar al teléfono**: el código contiene los homebrew instalados aquí que Bivouac conoce. Escanéalo y Bivouac los abre en el teléfono. A partir de unos noventa homebrew, el código contiene los primeros y la pantalla lo dice.
- **Recibir del teléfono**: escanea el código y confirma en el teléfono, que debe estar en la misma red local. La consola muestra entonces lo que ha llegado, con la nota de cada uno. Nada está marcado: tú eliges, y luego vienen las mismas preguntas que en cualquier instalación.

Para recibir, Pulka solo escucha en la red local mientras esa pantalla está abierta, cinco minutos como máximo, para un solo campamento y con un código aleatorio cada vez. Solo toma una lista de nombres. Esa conexión no está cifrada: alguien de la misma red podría leer esos nombres.

## Añadir una fuente

*Conexiones › Fuentes de homebrew › Añadir una fuente* admite una dirección `https://`. Pulka la lee y muestra su nombre y su sitio antes de que aceptes. Bivouac no comprueba nada de las demás fuentes: añade solo las de personas de confianza.

Cada fuente se puede desactivar, volver a leer o eliminar; Bivouac solo se puede desactivar. Pulka lee una fuente una vez al día como mucho y guarda la última copia para cuando no responda. Si una fuente dice que se ha mudado, Pulka pregunta antes de seguirla. La lista está en `sd:/config/boreale/pulka/sources.json`.

## Publicar una fuente

Una fuente son unos archivos JSON en cualquier sitio web: [el formato](https://github.com/boreale-labs/Bivouac/blob/main/docs/source.md) es abierto. Pulka no lista nada que sirva a la piratería y nunca se instala a sí mismo desde una fuente.
