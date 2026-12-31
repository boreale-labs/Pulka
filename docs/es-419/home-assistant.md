<!-- translated from docs/home-assistant.md, sha256 c6782d365af5 -->
# Home Assistant y el agente Boréale

Pulka puede contarle a [Home Assistant](https://www.home-assistant.io/) lo que está haciendo: las descargas pendientes, la que está en curso, el espacio libre de la tarjeta SD. Lo hace a través del **agente Boréale**, un pequeño programa que se ejecuta en segundo plano en la consola y mantiene una sola conexión con tu broker MQTT para todos los homebrews de Boréale (hoy PlayGuard y Pulka). Cada homebrew le suma su propia información y sus propias órdenes; el agente publica por sí solo las de la propia consola.

Necesita un broker MQTT (la app Mosquitto de Home Assistant sirve), la [integración Boréale](https://github.com/boreale-labs/boreale-ha) en Home Assistant y Atmosphère en la consola (el agente es un sysmodule).

## Qué aparece en Home Assistant

- **Solo del agente**, sin ningún homebrew abierto: el hardware, la energía, la red y el almacenamiento de la consola, si está en línea y cuándo se vio por última vez, y las notificaciones de los homebrews de Boréale.
- **Con Pulka**: *Descargas de Pulka pendientes*, *Progreso de la descarga de Pulka*, *Última instalación de Pulka*, *Espacio libre de la tarjeta SD (Pulka)*, *Pulka está descargando* y *Problema de descarga de Pulka*, y los botones *Pausar las descargas de Pulka* y *Reanudar las descargas de Pulka*. Aparecen mientras Pulka está abierto y pasan a no disponibles cuando se cierra. Los botones pausan la cola y la reanudan. El juego que se está descargando y el motivo de la última falla se envían con ellos para que la integración los muestre. Una descarga cortada que Pulka vuelve a intentar por sí solo cuenta como pendiente, no como fallida, hasta que desiste.
- **Con PlayGuard**: el control parental, el tiempo de juego, los juegos y las órdenes desde Home Assistant, como dice su propia documentación.

## Configurarlo desde Pulka

1. **Conexiones › Home Assistant › Conexión con el broker**: activa *Conectar con el broker* e indica la dirección y el puerto del broker, *Conexión segura (TLS)* si usa una, y el usuario y la contraseña que espera. Estos ajustes son compartidos: PlayGuard y el agente leen el mismo archivo (`sd:/config/boreale/link.conf`), así que los configuras una sola vez.
2. **Conexiones › Componentes** y otra vez **Agente Boréale**: elige **Instalar**. Pulka lleva una copia del agente, la pone en la tarjeta SD, la inicia y comprueba que responde; si el nuevo no responde, se vuelve a poner el anterior. **Iniciar con la consola** lo mantiene en ejecución después de un reinicio.
3. En Home Assistant, agrega la integración Boréale: encuentra sola la consola en el broker.

La misma página ofrece más adelante **Actualizar** cuando salió un agente más reciente, **Detener ahora** o **Iniciar ahora**, **Volver a la versión anterior** y **Quitar**. Detenerlo o actualizarlo hace que el agente deje el broker limpiamente, de modo que Home Assistant ve la consola pasar a fuera de línea en lugar de esperar un tiempo de espera agotado.

## Qué versión del agente

El agente tiene sus propios números de versión, distintos de los de Pulka. **Verificar ahora** y **Verificar cada día**, en la pantalla anterior, consultan sus versiones publicadas en GitHub; nada se instala sin ti. Pulka solo ofrece un agente con el que puede comunicarse. **Versiones y compatibilidad** muestra las últimas y dice cuándo hay que actualizar antes Pulka.

El agente que viene con una compilación de desarrollo de Pulka puede provenir de un commit y no de una versión publicada: entonces aparece como `main` y ese commit. No se actualiza solo; cuando sale una versión más reciente, **Volver a las versiones publicadas** la instala.

## Publicar el estado de Pulka

*Conexiones › Home Assistant › Publicar el estado de Pulka (agente Boréale)* decide si Pulka habla con el agente. Desactivado, se queda en silencio: ni descargas, ni espacio libre, ni botón, y sus entidades pasan a no disponibles. El agente y los demás homebrews no se ven afectados.

## Conviene saber

- Lo que publican el agente y Pulka va solo a *tu* broker.
- La contraseña del broker se guarda en `link.conf` en la tarjeta SD. Pulka la cifra para esta consola en cuanto todos los homebrews registrados en la tarjeta y el agente pueden abrirla (por ahora, nunca en Switch 2); hasta entonces queda en texto plano. Un homebrew de otro autor que lea el archivo por su cuenta ya no obtiene una contraseña cifrada. Usa un usuario que solo llegue a los topics de esta consola, y TLS cuando el broker lo permita.
- Un broker MQTT sin TLS también requiere tu permiso: su contraseña viaja sin cifrar y quien la lea puede enviar órdenes. Si el broker está en Internet, cada orden se confirma en la consola. Para eso el agente debe estar actualizado; Pulka avisa cuando es demasiado antiguo.
- El agente lo instala Pulka o PlayGuard, el que use primero; ambos administran el mismo.
