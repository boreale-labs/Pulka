<!-- translated from docs/servers.md, sha256 5c5f1e98a31f -->
# Servidores de biblioteca

Pulka instala desde un servidor de biblioteca que administras tú, en una computadora o un NAS, y que hable [Lantern](https://lantern.boreale.dev): lee el catálogo del servidor y luego descarga de él los paquetes, cada uno verificado con el tamaño y el SHA-256 que el servidor anunció. Se pueden conservar hasta 16 servidores, cada uno con su propia dirección.

Lantern es el único protocolo que habla Pulka. Un servidor que hable otro (AeroFoil, Ownfoil, un índice JSON, el de Tinfoil) necesita un puente que lo sirva como Lantern: [lantern-bridge](https://github.com/boreale-labs/lantern-bridge).

Pulka nunca envía a un servidor el número de serie de la consola, y no dice nada de lo que hay en ella sin tu acuerdo (*Compartir con el servidor*, más abajo).

## Agregar un servidor

**Conexiones › Servidores Lantern** los enumera, cada uno con su estado, y es donde se agrega uno, se inicia sesión en él, se le cambia el nombre, se mueve o se quita. La misma pantalla está en PlayGuard: los servidores son los de todas las apps Boréale. **Agregar un servidor**, en *Inicio* y en el *Catálogo* mientras no haya ninguno, y **Administrar este servidor**, en la píldora **Servidor** del *Catálogo*, también llevan allí.

Para agregar uno:

- **Buscar en esta red** envía una solicitud de descubrimiento por la red de la consola (puerto UDP 47115) y enumera los servidores Lantern que responden.
- **Escribir su dirección**: la dirección del servidor. `https://`, en tu red o por Internet; `http://` solo para un servidor de tu red local, [sin cifrado](#sin-cifrado).

Después, Pulka inicia sesión en él. La página de cada servidor reúne lo demás:

- lo que Pulka tiene allí: **Mi cuenta**, **Juegos enviados aquí**, **La lista de deseos de tu cuenta** y **Acerca de este servidor**, cada uno visible cuando el servidor lo ofrece;
- [**Servicios**](#servicios): lo que se activa o no con este servidor;
- **Iniciar sesión**, o **Volver a iniciar sesión**;
- **Nombre**, tal como lo muestra el Catálogo;
- **Direcciones**: **En esta red** y **Por Internet**, al menos una de ellas, y **Qué dirección**: **Automática** usa la de la red cuando el servidor responde en ella y, si no, la de Internet; o siempre una de las dos;
- **Puesto en la lista** y **Descargar también de otros**, con dos servidores o más;
- **Quitar este servidor**, de todas las apps Boréale de la consola.

## Sin cifrado

Un servidor Lantern en `http://` solo se acepta en la red local, nunca en Internet, y solo con tu permiso: rechazar, esta vez o siempre para ese servidor. Su tarjeta indica entonces *Sin cifrar*, y en su página se puede retirar el permiso. Un servidor emparejado en `https://` nunca se llama en `http://`, y la búsqueda y las invitaciones siguen en `https://`. Quien esté en tu red puede leer lo que pasa, incluido el código de emparejamiento, y cambiar lo que la consola descarga e instala.

Un broker MQTT sin TLS también requiere tu permiso: su contraseña viaja sin cifrar y quien la lea puede enviar órdenes. Si el broker está en Internet, cada orden se confirma en la consola. Para eso el agente debe estar actualizado; Pulka avisa cuando es demasiado antiguo.

## Varios servidores

Con dos servidores o más, la píldora **Servidor** del *Catálogo* dice también qué se muestra, y Pulka conserva esa elección de un inicio a otro:

- **Todos los servidores**: un solo catálogo para todos. Un juego que tienen varios servidores aparece una vez, con las actualizaciones y los DLC de cada uno, y cada paquete viene de un servidor que lo tiene. El panel junto a las carátulas nombra los servidores que tienen el juego y lo que tiene cada uno, y dice cuándo es exactamente el mismo archivo.
- **Por servidor**: una fila de carátulas por servidor, con cuántos juegos tiene y si se llegó a él en esta red o por Internet. **Ver todo**, al final de una fila, muestra solo ese servidor.
- **Un solo servidor**, por su nombre: solo sus juegos, con sus secciones, sus mensajes y sus servicios.

El nombre, la imagen, la descripción y la nota de un juego vienen del primer servidor que los tiene, y los siguientes completan lo que falta. **Puesto en la lista**, en la página de un servidor, cambia ese orden; no decide de dónde se descarga un juego. Un servidor que no responde no bloquea nada: los juegos de los demás están ahí, y la píldora, o su fila, dice por qué faltan los suyos y permite reintentarlo. **Peticiones** se dirige al servidor que elijas, y Pulka te dice antes si otro de tus servidores ya tiene el juego. Ningún servidor se entera de que tienes otro, y cada uno recibe solo su propio acceso.

**Cuando un servidor falla durante una descarga**, Pulka sigue desde otro que tenga exactamente el mismo archivo, en el byte donde se detuvo: nada se descarga dos veces. Lo que entrega cada uno se comprueba con las huellas del propio juego, y una parte que no coincide se vuelve a pedir a un solo servidor. Si ningún otro servidor tiene ese archivo, se usa otro paquete de la misma versión y lo ya instalado se conserva. La descarga en curso, y luego su menú, dicen quién falló y qué entregó cada uno. Un servidor con *Descargar también de otros* desactivado en su página queda fuera de esto.

**Cuando dos de tus servidores tienen el mismo archivo grande** (100 MB o más) y listan sus partes, los dos pueden enviarlo al mismo tiempo. Pulka empieza con uno, lo mide y luego prueba el otro a su lado: cada conexión pide la parte siguiente al servidor que la entregaría antes, y la cantidad de conexiones sigue siendo la que elegiste. El segundo solo se conserva si la descarga va al menos una quinta parte más rápido; si no, se lo deja tranquilo, así que dos nunca son más lentos que uno. Si deja de responder, pide volver más tarde o envía una parte incorrecta, el primero sigue solo. Cada servidor solo ve su propio acceso. La descarga en curso dice quién la envía. No hay nada que ajustar: un servidor con la descarga desde otros desactivada también queda fuera de esto.

**Cuando un servidor indica otro tuyo**, un segundo con las mismas cuentas (SPEC § 26), Pulka pregunta una sola vez si quieres agregarlo también, con su nombre, su dirección y el servidor que lo indica: justo después de emparejar el primero, o desde la campana. No hay que volver a escribir nada: el primer servidor responde por esta consola, y Pulka no le da nada al otro antes de comprobar que es el indicado. Una vez agregado, es un servidor como los demás: tus juegos siguen desde allí cuando el primero no funciona. Si dices que no, no se vuelve a preguntar: **Servidores no agregados**, bajo la lista en *Conexiones › Servidores Lantern*, lo guarda y lo agrega si cambias de idea. Si cambia de dirección, Pulka toma la nueva por sí solo cuando demuestra que es el mismo servidor, y si no, te pregunta.

**Cuando un servidor tiene espejos**, copias de sus archivos en otras máquinas que indica con cada archivo (SPEC § 19.7), Pulka lee primero de ellos, el que el servidor recomienda antes que los demás, pasa a otro cuando uno va más lento y vuelve al servidor para lo que ninguno da. Un espejo nunca ve tu acceso al servidor. Cuando el servidor da la huella de cada trozo de un archivo (SPEC § 22.1), Pulka comprueba cada trozo antes de instalarlo o escribirlo, lo envíe quien lo envíe: el que no coincide se pide en otro sitio, solo ese. El menú del paquete, en las *Descargas*, dice cuánto llegó por los espejos. Mientras el servidor hace que tu consola espere su turno, un archivo que tengan sus espejos llega desde ellos mientras tanto, y tu lugar se conserva para los demás.

**Cuando el servidor no responde** (apagado o sin conexión), Pulka puede seguir con sus espejos si el servidor lo permite (SPEC § 27). Mientras responde, da a esta consola un pase, válido hasta una fecha que él elige y renovado con el tiempo, que abre los archivos a los que tu cuenta tiene derecho. Pulka lo guarda con el catálogo. Cuando el servidor calla, una descarga en curso sigue desde sus espejos en el punto donde estaba, el *Catálogo* muestra los juegos del servidor tal como estaban y lo dice, y Pulka vuelve al servidor en cuanto responde. Tu acceso nunca se envía a un espejo y todo lo que llega se comprueba. Un servidor en mantenimiento, o que rechaza esta consola, no se elude. *Conexiones › Cuando un servidor no responde* lo desactiva y dice para cada servidor hasta cuándo es posible. Un archivo de más de 16 MB cuyos trozos el servidor no detalla espera al servidor.

**Desde una consola cercana.** Un servidor también puede dejar que sus consolas se den entre sí los juegos que instalaron (SPEC § 27.4). *Conexiones › Cuando un servidor no responde › Dar mis juegos instalados* hace que esta consola dé: a las consolas de tu cuenta, o a todas las del servidor. Pulka vuelve a leer el juego instalado y lo entrega tal como lo tenía el servidor, cada trozo comprobado antes de salir: solo en tu red local, solo mientras Pulka esté abierto, solo a una consola que muestre el pase del servidor, y no por debajo del 20 % de batería salvo si está cargando. *Tomar de las consolas cercanas* hace que esta consola les pida lo que el servidor ya no da; solo se pregunta a una consola con una tarjeta firmada por el servidor, y todo lo recibido se comprueba. Ambas opciones están desactivadas hasta que las actives. Los juegos instalados antes de esta versión, y los que la consola no puede recomponer de forma idéntica (paquetes comprimidos, la mayoría de las imágenes de cartucho), no se dan.

**Sin ningún router.** *Enlace directo, sin router* (desactivado hasta que lo actives) añade *Enlazar dos consolas* en la misma pantalla. Con las consolas juntas, pulsa *Dar juegos* en una y *Recibir juegos* en la otra: se enlazan por radio, muestran el mismo código y la que recibe toma de la otra lo que espera en sus descargas. Pon antes los juegos en las descargas: el catálogo se sigue viendo sin el servidor. Valen los mismos permisos que con una consola cercana y cada trozo se comprueba. Las dos salen de su Wi-Fi mientras dura y vuelven después. Nunca se abre si el control parental restringe la comunicación. Aún no probado en consolas.

| Dos servidores al mismo tiempo | Servidor apagado, desde sus espejos |
|---|---|
| ![Dos servidores al mismo tiempo](../../images/screenshots/together.png) | ![Servidor apagado, desde sus espejos](../../images/screenshots/away.png) |

| Cuando un servidor no responde | Enlazar dos consolas |
|---|---|
| ![Cuando un servidor no responde](../../images/screenshots/nearby.png) | ![Enlazar dos consolas](../../images/screenshots/link.png) |

## Emparejamiento

Un servidor deja entrar a una consola una vez que una persona dio su acuerdo en el lado del servidor:

1. Pulka muestra un código QR, la dirección del servidor y un código, con la huella de la clave del servidor cuando su certificado es propio.
2. Escanea el código QR con un celular, o abre la dirección e ingresa allí el código. Inicia sesión, comprueba que el código (y la clave) sea el mismo en las dos pantallas y deja entrar a esta consola.
3. Pulka recibe el aviso y conserva lo que el servidor le dio: un token, ligado a una clave que esta consola creó solo para este servidor. Cada solicitud se firma con esa clave, así que una copia del token por sí sola no abre nada.

**Nombre de esta consola**, en la misma pantalla, es el nombre con el que el servidor la muestra en su lista: cámbialo ahí antes de aceptar. En la consola nunca se escribe ninguna contraseña.

**Tengo un código de invitación** evita el celular: ingresa el código que te dio la persona que administra el servidor. Cuando el servidor tiene un certificado propio, compara antes la clave mostrada con la suya: la invitación solo se envía al servidor que tiene esa clave.

El token y la clave se guardan en `sd:/config/boreale/lantern.json`, sellados para esta consola (cifrados y autenticados con claves derivadas de las de la propia consola): una copia de la tarjeta SD no abre nada en otro lugar. *Cerrar sesión*, en *Mi cuenta*, le pide al servidor que retire el acceso de esta consola y después los borra, responda lo que responda; eliminar el servidor o cambiar su dirección hace lo mismo. Si no se puede contactar al servidor, Pulka lo dice: esta consola sigue en su lista de dispositivos hasta que la quites allí.

**Sesión cerrada.** Cuando el servidor deja de aceptar esta consola (porque se quitó de su lista de dispositivos, por ejemplo), Pulka dice que tu sesión se cerró y ofrece iniciarla de nuevo. El nombre, las direcciones y los ajustes del servidor se conservan.

## Tu cuenta en el servidor

**Mi cuenta**, en el botón **Servidor** del *Catálogo* cuando el servidor tiene cuentas, o en la página del servidor, muestra lo que el servidor dice de ti: tu nombre allí y lo que puedes hacer, tus dispositivos y tu actividad reciente, que puedes borrar. La página de cuenta del servidor se abre en tu teléfono con un código QR, y **Cerrar sesión** también está ahí. **Acerca de este servidor**, en la página del servidor, muestra la dirección del servidor, su software, su clave y lo que dice de sí mismo. **Sincronizar**, ahí mismo, vuelve a leer el catálogo y los mensajes de este servidor y le envía lo pendiente: lo que aceptaste compartir y el respaldo del día.

**Mensajes**, en el mismo botón cuando el servidor los acepta, sirve para escribirles a quienes lo gestionan y leer sus respuestas y anuncios. La campana avisa cuando hay alguno por leer. Un mensaje puede llevar una imagen y hasta tres botones: un juego o un homebrew del servidor, una pantalla de Pulka, una respuesta para enviar, un enlace en forma de código QR. Nada se abre hasta que presionas uno, ningún botón instala nada por sí solo, y el que no le sirve a Pulka no se muestra. Pulka busca mensajes nuevos al iniciarse, luego cada cinco minutos, y cada 45 segundos mientras su pantalla está abierta. También pueden mostrarse como un aviso breve o un banner en la parte superior de *Inicio*, o a pantalla completa al iniciarse Pulka si lo permites para ese servidor; nunca sobre otra pantalla o un juego, ni durante una instalación. *Configuración de los mensajes*, en su pantalla, lo decide todo servidor por servidor, para todas las apps de Boréale, y el servidor solo sabe cuáles viste si lo aceptas. Un mensaje que no se pudo enviar se queda en la pantalla con el motivo, para enviarlo de nuevo o cambiarlo; quitar uno solo lo elimina de tu vista. Si esta consola todavía no puede leerlos, la campana y la pantalla ofrecen **Iniciar sesión de nuevo**. *Mi cuenta* también está en *Conexiones*, una vez iniciada la sesión.

**Sesión iniciada antes.** Al iniciar sesión, Pulka le pide al servidor el catálogo, los trucos, las partidas guardadas, los pedidos, la cuenta y los mensajes; el servidor concede lo que tiene y lo que aceptas. Pulka también pide poder guardar ahí sus propios respaldos cifrados (más abajo). Un acceso no gana permisos después. Una consola que inició sesión antes de que Pulka pidiera la cuenta sigue funcionando como antes, y la campana ofrece **Iniciar sesión de nuevo** para verla; si no lo haces, nada más cambia. Una vez iniciada la sesión de nuevo, su acceso anterior se retira del servidor. Lo mismo vale para los respaldos: una consola que inició sesión antes de que Pulka los pidiera vuelve a iniciarla una sola vez.

## Un acceso suspendido

Quien administra un servidor puede suspender el acceso de una consola. Las pantallas de Pulka de ese servidor lo dicen entonces, con lo que queda cerrado mientras tanto y a quién preguntar, y no ofrecen un nuevo inicio de sesión, que no cambiaría nada. Desaparece solo cuando se levanta la suspensión. El código de inicio de sesión en pantalla se conserva mientras sea válido: si sales de la pantalla y la vuelves a abrir, muestra el mismo.

Si indicó el motivo y la fecha de fin, las pantallas también los muestran, y sus mensajes siguen abiertos, para leer y responder, si el servidor los mantiene abiertos. La consola conserva su clave de dispositivo de un servidor después de cerrar sesión y la vuelve a enviar al vincularse de nuevo, para que la suspensión no se levante así.

## Servicios

La página de un servidor enumera lo que puede hacer con esta consola; cada línea dice **Activado**, **Desactivado**, **Propuesto por el servidor** u **Obligatorio**:

- **Copias de seguridad cifradas**: las de Pulka. Solo un servidor a la vez las guarda: activarlas en otro las mueve allí.
- **Partidas guardadas**: las partidas que envías a ese servidor. Pulka pregunta una vez, nombrando el servidor, antes de que salga la primera. Una vez activado, **Gestionar** envía las copias solas y abre las partidas que guarda el servidor; **Desactivar** deja de enviar. Un servidor puede no admitir partidas nuevas: las que tiene siguen disponibles.
- **Compartir con el servidor**: lo que aceptaste decirle.
- **Mensajes**: lo que el servidor puede saber de los mensajes que viste. Los mensajes se leen desde **Mi cuenta**.

Un servidor puede exigir los respaldos o las partidas: lo dice antes de pedir un código de inicio de sesión, y una consola ya conectada nunca queda bloqueada. Desactivar un servicio que aceptaste como obligatorio avisa primero: Pulka deja entonces de usar ese servidor hasta que vuelva a estar activado.

## Respaldos cifrados de Pulka

Cuando el servidor lo ofrece y quien lo administra lo activó, **Respaldos cifrados** (*Conexiones*, o la página del servidor) guarda ahí una copia de Pulka: su configuración, tu lista de deseos y los juegos que no quieres que se te sugieran. Se cifra en la consola antes de salir: el servidor no puede leerla. Nunca incluye tus servidores ni sus accesos, ninguna clave, ni las direcciones que escribiste (bases de títulos, servidores de hora).

La primera vez, Pulka pide tu consentimiento y muestra una **frase de recuperación** para anotarla en papel; vuelve a pedir tres de sus grupos. Sin ella, y sin una consola que todavía la tenga, nadie puede abrir estos respaldos. Es la misma para todos los homebrews Boréale de la consola: si PlayGuard ya tiene una, no hay nada nuevo que anotar. Después sale uno al día como máximo, al iniciar Pulka si algo cambió, o de inmediato con *Hacer una copia ahora*. La campana avisa si el servidor rechaza uno. Con el agente instalado (Switch 1), el agente termina un respaldo que todavía se está enviando cuando se cierra Pulka, y la pantalla dice cuándo puedes cerrarlo. El que no pudo salir espera en *Mis copias de seguridad*, con *Enviar ahora*; en el siguiente inicio, Pulka dice si el agente lo envió, y este desiste a los tres días. Se necesita un servidor cuyo certificado avale una autoridad pública, no uno cuya clave se haya fijado.

La pantalla indica el respaldo más grande que acepta el servidor y cuántos guarda por consola. Mientras se envía uno, muestra el paso, lo que ya salió de la consola y lo que contiene (la configuración, la lista de deseos, los juegos que no sugerir, cada uno con su tamaño). Puedes salir de la pantalla: el envío sigue mientras Pulka esté abierto, y no se inicia otro. Cerrar Pulka lo detiene. *Ver su contenido*, en un respaldo ya guardado, muestra la misma lista para él.

*Qué contienen mis copias*, en esa pantalla, elige lo que entra: la configuración, la lista de deseos, los juegos que no sugerir (los tres al principio, al menos uno). Una lista vacía se deja fuera. Si una parte elegida no se puede leer, no se envía ningún respaldo y la campana lo dice, para que los incompletos no desplacen a los completos. Restaurar solo cambia lo que el respaldo contiene; el resto se queda en la consola como está. Un servidor puede pedir saber qué tipos de datos contiene un respaldo, con la versión de Pulka, nunca su contenido: solo se le dice si aceptas, y un servidor que lo exige no admite respaldos nuevos sin ello.

Restaurar uno reemplaza la configuración de Pulka, la lista de deseos y los juegos que no sugerir; los servidores se quedan como están. Un respaldo que no se abre entero, o hecho por un Pulka más reciente, no cambia nada. En otra consola, la frase de recuperación los abre. *Detener las copias* pregunta si conservar o borrar los del servidor. Si el respaldo contiene dos tipos de datos o más, al restaurarlo primero se pregunta cuáles recuperar, y solo se descargan esos.

## Compartir con el servidor

Cuando quienes administran el servidor preguntan qué hay en tu consola, una sola pantalla lo dice al iniciar sesión o al abrir Pulka: lo que la consola enviaría, lo que el servidor hace con eso y durante cuánto tiempo, y después **Activar todo**, **Elegir** o **No, gracias**. Nada sale antes de que aceptes, y con un servidor que no pregunta no se propone nada. Pulka puede decir el sistema (su versión, el modelo de la consola, Atmosphère y el agente Boréale), los juegos, actualizaciones y contenidos adicionales instalados con sus versiones, los homebrews de la tarjeta SD por el nombre y la versión que se dan a sí mismos, y qué mensajes viste. Cuando el servidor lo pide, Pulka también puede decir a qué velocidad fueron tus descargas de ese servidor durante 4 semanas: cuántas, su velocidad habitual, qué las ralentizó, Wi-Fi y su señal o cable, memoria de la consola o tarjeta SD. Nunca el juego ni el día, y ningún servidor recibe las cifras de otro. Solo se guardan en la tarjeta SD cuando aceptas, y se borran si cambias de opinión; **Ver las velocidades enviadas**, en la misma pantalla, muestra exactamente lo que sale. Nunca el número de serie, quién juega, cuándo ni cuánto tiempo, el nombre de un archivo ni el espacio libre. El servidor conoce la consola por el nombre que le diste al iniciar sesión y por un identificador sacado al azar solo para ese servidor. Guardar un historial de la consola y contar tus juegos en las clasificaciones tienen cada uno su línea: *Elegir* deja afuera lo que no quieras.

Después, Pulka lo envía una vez al día como máximo, y tras un cambio; nunca por sí solo mientras hay un juego abierto. **Compartir con el servidor** (*Conexiones*, o la página del servidor) muestra lo que está activado y detiene una cosa o todo: lo que apagas se borra del servidor. Cerrar sesión, eliminar el servidor o cambiar su dirección también borra todo ahí, y conserva tus respaldos cifrados. Si en ese momento no se puede contactar al servidor, Pulka lo dice: quita esta consola de tu cuenta ahí, y lo que compartía se va con ella.

Un servidor puede **exigir** parte de esto y **proponer** otras líneas. Antes de dar un código de inicio de sesión, una pantalla muestra lo que pide: las líneas exigidas están bloqueadas, las propuestas empiezan activadas y no se envía nada hasta que elijas. Si rechazas, no se envía nada, ni siquiera el rechazo, y no se pide ningún código. Un servidor en el que ya habías iniciado sesión y que empieza a exigir algo lo dice, de inmediato o a partir de la fecha que indique. Hasta que aceptes, su *Catálogo* dice *Esperando tu consentimiento*; si rechazas, Pulka deja de llamarlo y no lo cuenta como una falla. **Ver lo que pide**, en el *Catálogo*, vuelve a mostrar la pregunta cuando quieras. Desactivar después una línea exigida te avisa antes. Una versión de Pulka anterior a esto no puede iniciar sesión en un servidor que exige algo. Una descarga, trucos, partidas, una solicitud o un homebrew pedidos a un servidor así dicen lo mismo y llevan a esa pantalla: en cuanto aceptes, lo que pediste continúa. Mientras tanto, una descarga sigue en la cola, o toma el archivo de otro de tus servidores que lo tenga, y ninguna pantalla se abre sola por ella.

## Juegos enviados a esta consola

Desde tu cuenta en el servidor, o desde otra aplicación que tenga permiso, puedes enviar un juego a esta consola en lugar de buscarlo aquí. **Juegos enviados aquí**, que se abre desde la campana, la primera lista de *Inicio* o *Conexiones*, muestra lo que llegó: cada juego con su portada, quién lo envió, su tamaño con sus actualizaciones y contenidos adicionales, y el espacio que queda en la tarjeta SD. También puede empezar en Atlas, desde la página de un juego: [la guía del Bridge](https://bridge.lantern.boreale.dev/es-419/send/?utm_source=github&utm_medium=docs) muestra los pasos, de Atlas a la consola.

- **Descargar** lo añade a las *Descargas*, como cualquier juego del *Catálogo*.
- **No, gracias** lo rechaza: sale de la lista.
- Si no hay espacio suficiente, el juego dice cuánto falta: libera espacio o recházalo.

**Cuando se envía un juego** (debajo de los juegos, o **Juegos enviados aquí** en la página del servidor) se elige servidor por servidor, solo para esta consola: **Preguntarme antes**, como al principio; **Descargarlo de inmediato**, salvo un juego que necesite tu respuesta, por ejemplo uno hecho para un sistema más reciente; o **No aceptar ninguno**, que también rechaza los que esperan. Con un límite de edad en la cuenta, Pulka siempre pregunta antes.

Pulka mira al iniciar y luego cada minuto mientras está abierto. El servidor sabe qué pasa con cada juego enviado, y nada más: visto, descargándose, instalado, rechazado, o fallido y por qué. Una respuesta dada cuando el servidor no responde se guarda en la tarjeta SD y se comunica más tarde; una descarga interrumpida sigue donde se quedó. Una consola que inició sesión antes de que Pulka pudiera recibir juegos la inicia de nuevo una sola vez: la campana lo propone.

## Una sola lista de deseos con tu cuenta

En un servidor que lo ofrece, tu lista de deseos de Pulka y la de tu cuenta pasan a ser una: un juego deseado en la página del servidor, en Atlas o en otra consola aparece aquí, y al revés. Pulka pregunta antes, para cada servidor, en la campana y en *Conexiones*:

- **Tener una sola lista**: las dos listas se juntan y, después, un juego agregado o quitado en un lado también lo está en el otro.
- **Dejarla en esta consola**: no se envía ni se lee nada.

**La lista de deseos de tu cuenta**, que se abre desde la última casilla de la lista de deseos de *Inicio* o desde *Conexiones*, la muestra entera, primero los juegos que tienen tus servidores; Ⓐ abre un juego, Ⓧ lo quita. Un juego que aún no tiene ningún servidor se queda en ella, y la campana avisa cuando uno lo tiene.

Solo se envían los juegos que deseas, nunca lo que está instalado. Lo que cambias mientras no se puede contactar con el servidor se guarda en la tarjeta SD y se envía después. **Dejar de compartirla** deja a cada lado sus juegos; **Parar y borrarla del servidor** la termina también para tus otros dispositivos. Si la lista se borró en el servidor, esta consola conserva la suya y pregunta antes de volver a enviarla. Una consola que inició sesión antes de que Pulka supiera hacerlo inicia sesión otra vez, una sola: la campana lo propone.

## Lo que ofrece un servidor

El catálogo son las secciones del servidor y sus juegos, con sus tamaños y versiones, y su mensaje del día. Cuando el servidor guarda fichas de títulos, Pulka pide las de los primeros 300 juegos: su editor, su fecha, sus géneros y su ícono completan lo que Nlib API no conoce (un juego del que no tiene página, o sin red), y el ícono aparece en *Descargas*. La página del juego usa además la imagen ancha de la ficha como banner, su texto corto como introducción (el de Nlib API lo sustituye cuando lo tiene), sus clasificaciones por edad y, cuando el servidor lo indica, el nombre de la versión junto a su número y el espacio que ocupa el juego una vez instalado. Un servidor ofrece más o menos que eso, y Pulka muestra lo que ofrece. Una vez leído su catálogo, su píldora **Servidor** en el *Catálogo* tiene hasta tres líneas más, y la ficha de un juego hasta dos (en el *Catálogo*, y en la *Biblioteca* para un juego de ese servidor):

La página de un juego también muestra lo que la ficha del servidor dice además, cuando lo tiene: las calificaciones de la prensa y de los jugadores, la popularidad (con el alza de la semana), los juegos más parecidos que el servidor puede darte, otras tiendas donde se vende, su descripción larga y capturas cuando Nlib API no las tiene, y de quién es cada texto e imagen. Un resumen de Wikipedia siempre muestra su crédito: la licencia (CC BY-SA 4.0) y la página. Ⓐ sobre una tienda o una fuente muestra su dirección como código QR para un teléfono; si no, no se abre ni se envía nada. La ficha se vuelve a leer cada vez que se abre una página.

- **Trucos**: los trucos (cheats) del servidor, por juego y build. **Instalar** escribe el archivo de una build donde Atmosphère lo busca, `sd:/atmosphere/contents/<title id>/cheats/<build id>.txt`; **Instalar todas las builds** las escribe todas, y Atmosphère carga la que corresponde a la versión del juego. Se pueden mostrar los códigos de una build y quitar un archivo.
- **Copias de partidas**: las partidas guardadas de un usuario (se elige primero cuando la consola tiene varios) y las copias que el servidor tiene de ellas. **Hacer ahora una copia de esta partida** envía la partida del juego, con una nota para distinguirla; **Volver a poner en esta consola** reemplaza la partida con una copia. La partida que reemplaza se conserva antes en la tarjeta SD, en `sd:/config/boreale/pulka/saves/<title id>/`, y se vuelve a poner si algo sale mal. Un juego debe haberse jugado una vez en la consola para tener una partida donde poner otra. No se escribe nada hasta haber releído esa copia, y lo escrito también se relee. No se puede volver a poner una partida en una Switch 2 (su escritura no está probada ahí) ni con un juego abierto detrás.
- **Peticiones**: los juegos que le pediste al servidor y en qué estado está cada uno: *En espera*, *Ya en el servidor* o *Rechazada*. Cuando quienes administran el servidor dicen por qué rechazaron una petición, sus palabras aparecen a continuación; presiona la línea para leerlas completas. **Pedir un juego** encuentra uno por su nombre en las bases de datos de títulos, o por su title id.

Lo que una persona puede hacer depende de los permisos (scopes) que el servidor le dio a esta consola al emparejarse.

## Homebrew

Junto al de los servidores, el Catálogo muestra el homebrew de Bivouac y de las fuentes que agregues: consulta [Fuentes de homebrew](homebrew-sources.md).

El *Catálogo* lista el homebrew que un servidor ofrece para la consola (SPEC § 8) cuando su píldora *Mostrar* dice *Homebrew*: su nombre, versión y autor, y si la consola lo tiene o tiene una actualización. La *Biblioteca* muestra, con la misma píldora, el homebrew que la consola tiene, e *Inicio* recibe un mosaico con cuántos tienen una actualización (también contados en la insignia de Inicio). **Instalar** descarga el paquete completo, verifica su tamaño y su SHA-256 con lo que el servidor anunció, y luego lo escribe donde dice el perfil de Switch: un único `.nro` en `sd:/switch/<id>/<id>.nro`, un overlay en `sd:/switch/.overlays/`, un archivo comprimido descomprimido en su propia carpeta. Cada archivo de un archivo comprimido se verifica con el manifiesto del paquete antes de que alguno se mueva a su lugar. Un paquete que escribe fuera de sus propias carpetas (bajo `sd:/atmosphere/`, por ejemplo) muestra primero cada ruta e instala solo si estás de acuerdo. Una **actualización** de un solo archivo reutiliza lo que ya contiene la copia de la tarjeta SD: cuando el paquete ofrece un índice de fragmentos (SPEC § 22), solo se descargan los fragmentos que difieren, cada uno verificado, y el archivo completo se verifica al final (un servidor sin índice, o un índice que no coincide, entrega el archivo completo como antes). Cuando el servidor ofrece pares (SPEC § 19), la consola pregunta primero, una vez por minuto como máximo, a las demás consolas emparejadas de la red si alguna ya tiene el paquete: lo que da un par se verifica fragmento por fragmento y en conjunto como cualquier descarga, con una autorización que nombra este único archivo y nada de las credenciales del servidor, y un par que no lo tiene o falla se omite (ve abajo el caso inverso). Cuando termina la instalación, el mensaje dice de dónde vino el paquete: el par que lo dio, o qué poco tuvo que descargar una actualización. Una **actualización** también quita los archivos que la nueva versión ya no incluye; **Quitar** elimina lo que escribió el homebrew y las carpetas que dejó vacías. Un **port** (un motor reconstruido para ejecutar un juego, SPEC § 8.6) necesita archivos de tu propia copia del juego: el menú del port tiene **Comprobar los datos del juego**, que busca cada archivo requerido donde dice la entrada (bajo `sd:/switch/<port>/`, por ejemplo), lo lee e indica cuáles faltan, cada uno con dónde encontrarlo en tu copia, o si un archivo solo se encontró y no se verificó. Nunca se descarga nada del juego. Una entrada cuya carpeta de datos queda fuera de los lugares que el perfil de Switch permite para los ports no aparece en la lista. Lo que está instalado se guarda en `sd:/config/boreale/pulka/homebrew.json`. Con *Descargas › Compartir homebrews con la red* activado (está desactivado hasta que lo actives), esta consola también da los archivos de homebrew que instaló completos desde un servidor a las demás consolas emparejadas de la misma red privada (SPEC § 19.4): responde a sus búsquedas de pares y sirve un archivo solo a una solicitud que lleve una autorización de corta duración del servidor que nombra, para ese único archivo, y solo a direcciones de tu propia red, una descarga a la vez. Nunca sirve una partida guardada, una clave, un juego ni un ajuste. Lo que guarda se lista en `sd:/config/boreale/pulka/peers.json`.

**Confiar en otra consola.** Cuando otra consola de tu red tiene el archivo que instalas, Pulka pregunta antes de tomar nada de ella (SPEC § 19.6): **Rechazar** (la opción predeterminada, y lo que hace B: el archivo viene del servidor), **Confiar una vez** (solo esta instalación) o **Confiar siempre (fijar)** (de ahora en adelante, sin preguntar). Muestra la huella del certificado con el que responde la otra consola: compárala con *Huella de esta consola*, en *Conexiones › Intercambio con otras consolas* de esa consola. Si una consola fijada muestra otro certificado o deja de cifrar su conexión, se vuelve a preguntar, con el motivo. Una que no dice quién es puede usarse una vez, nunca fijarse. Las consolas fijadas están en *Conexiones › Intercambio con otras consolas › Consolas de confianza*, donde puedes olvidar una. Una consola que comparte sus archivos lo hace por HTTPS, con una clave creada en ella y guardada sellada en su tarjeta SD, así que su huella no cambia.

**Control parental.** Cuando el control parental de la consola restringe la comunicación con otros usuarios, Pulka rechaza este intercambio en ambos sentidos: no responde a las búsquedas de otra consola, no le da nada, no busca ninguna y no toma nada de ella, ni siquiera de una consola fijada. Lo indican *Conexiones › Intercambio con otras consolas* y el final de una instalación. El intercambio se reanuda solo mientras las restricciones están levantadas con el PIN de la consola, o en cuanto esta se desactiva. Si no se puede leer el control parental, el intercambio también se rechaza. Tu propio servidor de biblioteca no es otra persona: las instalaciones desde él, sus partidas guardadas y su búsqueda en la red no cambian. Pulka solo lee este ajuste: nunca lo cambia ni pide el PIN.

**Hecho para Switch 1 o Switch 2.** Las dos consolas usan archivos `.nro`, y uno hecho para la otra consola puede no funcionar. Antes de descargar un homebrew, del servidor o de otra consola, Pulka lee el principio de su programa: las herramientas de Switch 2 marcan ahí lo que generan. En una Switch 1, se rechaza un homebrew marcado para Switch 2. En una Switch 2, Pulka avisa si no está marcado para ella, y puedes instalarlo de todos modos. Cuando el servidor también ofrece el mismo homebrew (mismo nombre, mismo autor) para tu consola, Pulka propone ese en su lugar. Los programas de un archivo comprimido se comprueban una vez descargado, antes de colocar ningún archivo. Cuando nada indica para qué consola es, Pulka lo dice y no adivina. En una Switch 2, el homebrew que un servidor ofrece solo para Switch 1 se oculta: *Preferencias › Mostrar homebrew de Switch 1* lo vuelve a mostrar, al final de la lista y con el mismo aviso. El que ya está en la tarjeta SD sigue en la lista. En una Switch 1 no se muestra lo ofrecido solo para Switch 2.

**Un paquete para un sistema más reciente.** Cuando el servidor dice que un paquete necesita un sistema más reciente que el de la consola, Pulka lo indica antes de la descarga, con ambas versiones, y puedes descargarlo de todos modos. Solo lo rechaza cuando el propio paquete declara esa versión. Una versión ilegible se ignora.

## Descargas

Un paquete se instala a medida que llega: el instalador le pide al servidor los rangos que necesita, cada uno una solicitud firmada del cliente del SDK, de modo que la instalación continúa mientras el paquete se descarga y no ocupa más espacio que él mismo. El contenido lo verifica el instalador a medida que lo lee; el SHA-256 del archivo completo solo se verifica para un paquete descargado por adelantado, que el cliente escribe en la tarjeta SD (una descarga interrumpida se reanuda donde se detuvo, con el archivo verificado de nuevo antes) y que se instala desde ese archivo una vez completo.

## Un servidor en mantenimiento

Quien administra un servidor puede ponerlo en mantenimiento durante un tiempo (SPEC § 4.4). Entonces nada está dañado: Pulka dice *En mantenimiento*, hasta cuándo si el servidor da una hora, y las palabras que dejó su operador. El *Catálogo* se queda como se leyó la última vez. Lo que pidas mientras tanto espera en *Descargas* junto con lo que estaba en curso, y todo continúa solo, desde donde se detuvo, cuando el servidor vuelve. Si otro de tus servidores tiene el mismo archivo, Pulka lo toma de él, y lo que viene de los demás servidores no espera. Un mantenimiento previsto se anuncia en el menú del servidor y en las notificaciones, con un recordatorio un cuarto de hora antes. **Reintentar** pregunta al servidor enseguida.

## Certificados

Cada conexión es HTTPS con su certificado verificado; ningún ajuste desactiva la verificación.

- Un servidor con un certificado de una autoridad conocida (Let's Encrypt, por ejemplo) es de confianza tal como está.
- Un servidor **en tu red** con un certificado propio: el emparejamiento muestra la huella de su clave, junto al código. Compárala con la que muestra el servidor; una vez emparejado, el servidor es de confianza solo con esa clave (fijada).
- Si se reinstala o recibe un certificado nuevo, el servidor muestra otra clave: Pulka la rechaza. Elige **Mi cuenta** en la página del servidor, después **Cerrar sesión**, e inicia sesión de nuevo, después de comparar la nueva clave.

## Dónde se guardan los servidores

`sd:/config/boreale/servers.json`: el nombre, las direcciones y el `uid` de cada servidor. Sus credenciales están en `lantern.json`, por ese `uid`.

Los servidores son de todas las apps Boréale de la consola: lo que se agrega, se conecta, se cambia o se elimina en Pulka queda igual en PlayGuard, y al revés, con un solo acceso por servidor que tiene los permisos de las dos. Por eso el servidor muestra la consola una sola vez, como *Boréale* y cuatro caracteres si no le pones nombre. Lo que aceptas enviar sigue siendo propio de cada app. Cerrar sesión en una la cierra en las dos. Una app sin actualizar conserva su propia lista hasta que se actualice.

Volver al [README](../../README.md).
