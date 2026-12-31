<!-- translated from docs/home-assistant.md, sha256 c6782d365af5 -->
# Home Assistant e l'agente Boréale

Pulka può dire a [Home Assistant](https://www.home-assistant.io/) che cosa sta facendo: i download rimasti, quello in corso, lo spazio libero della scheda SD. Lo fa tramite l'**agente Boréale**, un piccolo programma che gira in background sulla console e mantiene un'unica connessione al tuo broker MQTT per ogni homebrew Boréale (oggi PlayGuard e Pulka). Ogni homebrew vi aggiunge le proprie informazioni e i propri comandi; l'agente pubblica da sé quelli della console.

Ti servono un broker MQTT (l'app Mosquitto di Home Assistant va bene), l'[integrazione Boréale](https://github.com/boreale-labs/boreale-ha) in Home Assistant e Atmosphère sulla console (l'agente è un sysmodule).

## Che cosa compare in Home Assistant

- **Dal solo agente**, senza alcun homebrew aperto: l'hardware, l'alimentazione, la rete e la memoria della console, se è online e quando è stata vista l'ultima volta, e le notifiche degli homebrew Boréale.
- **Con Pulka**: *Download Pulka rimasti*, *Avanzamento del download Pulka*, *Ultima installazione Pulka*, *Spazio libero della scheda SD (Pulka)*, *Pulka sta scaricando* e *Problema di download Pulka*, e i pulsanti *Metti in pausa i download Pulka* e *Riprendi i download Pulka*. Compaiono mentre Pulka è aperto e diventano non disponibili quando si chiude. I pulsanti mettono in pausa la coda e la fanno riprendere. Il gioco in corso di download e il motivo dell'ultimo errore vengono inviati insieme, perché l'integrazione li mostri. Un download interrotto che Pulka ritenta da solo conta come rimanente, non come fallito, finché non rinuncia.
- **Con PlayGuard**: il filtro famiglia, il tempo di gioco, i giochi e i comandi da Home Assistant, come dice la sua documentazione.

## Configurarlo da Pulka

1. **Connessioni › Home Assistant › Connessione al broker**: attiva *Connettiti al broker* e indica l'indirizzo e la porta del broker, *Connessione sicura (TLS)* se ne usa una, e l'utente e la password che si aspetta. Queste impostazioni sono condivise: PlayGuard e l'agente leggono lo stesso file (`sd:/config/boreale/link.conf`), quindi le imposti una volta sola.
2. **Connessioni › Componenti**, poi di nuovo **Agente Boréale**: scegli **Installa**. Pulka porta con sé una copia dell'agente, la mette sulla scheda SD, la avvia e verifica che risponda; se quella nuova non risponde, viene rimessa la precedente. **Avvia con la console** la mantiene in esecuzione dopo un riavvio.
3. In Home Assistant, aggiungi l'integrazione Boréale: trova da sola la console sul broker.

La stessa pagina propone poi **Aggiorna** quando è uscito un agente più recente, **Ferma ora** o **Avvia ora**, **Torna alla versione precedente** e **Rimuovi**. Fermare o aggiornare fa lasciare il broker all'agente in modo pulito, così Home Assistant vede la console andare offline invece di aspettare un timeout.

## Quale versione dell'agente

L'agente ha i propri numeri di versione, distinti da quelli di Pulka. **Verifica ora** e **Verifica ogni giorno**, nella schermata precedente, chiedono a GitHub le sue release; nulla viene installato senza di te. Pulka propone solo un agente con cui può comunicare. **Versioni e compatibilità** elenca le ultime e dice quando bisogna aggiornare prima Pulka.

L'agente incluso in una build di sviluppo di Pulka può venire da un commit e non da una release: in quel caso appare come `main` seguito da quel commit. Non si aggiorna da solo; quando esce una release più recente, **Torna alle release** la installa.

## Pubblicare lo stato di Pulka

*Connessioni › Home Assistant › Pubblica lo stato di Pulka (agente Boréale)* decide se Pulka parla o no con l'agente. Disattivato, resta in silenzio: niente download, niente spazio libero, niente pulsante, e le sue entità diventano non disponibili. L'agente e gli altri homebrew non ne sono toccati.

## Da sapere

- Ciò che l'agente e Pulka pubblicano va solo al *tuo* broker.
- La password del broker è conservata in `link.conf` sulla scheda SD. Pulka la cifra per questa console quando tutti gli homebrew registrati sulla scheda e l'agente sanno aprirla (per ora mai su Switch 2); fino ad allora resta in chiaro. Un homebrew di un altro autore che legge il file da sé non ottiene più una password cifrata. Usa un utente che raggiunga solo i topic di questa console, e TLS quando il broker lo permette.
- Anche un broker MQTT senza TLS richiede il tuo consenso: la sua password passa in chiaro e chi la legge può inviare ordini. Se il broker è su Internet, ogni ordine va confermato sulla console. Per questo l'agente deve essere aggiornato; Pulka avvisa quando è troppo vecchio.
- L'agente è installato da Pulka o da PlayGuard, quello che usi per primo; entrambi gestiscono lo stesso.
