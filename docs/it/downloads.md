<!-- translated from docs/downloads.md, sha256 e237f62e0449 -->
# Download

La pagina di un gioco nel *Catalogo* aggiunge i suoi pacchetti ai **Download**: il suo gioco base, i suoi aggiornamenti e i suoi contenuti aggiuntivi, ciascuno un pacchetto. Vengono installati uno dopo l'altro. Ogni pacchetto viene installato man mano che arriva, letto dal server per intervalli firmati (le richieste `Range` del client Lantern): nulla viene scritto prima sulla scheda SD, quindi non occupa spazio oltre alla sua installazione. Un pacchetto scaricato in anticipo (vedi sotto) viene letto dal suo file sulla scheda SD, che il client ha verificato rispetto alla dimensione e allo SHA-256 del server mentre veniva scritto, e che viene eliminato una volta installato il pacchetto.

## La coda

Ogni gioco mostra i suoi pacchetti, con il loro avanzamento, la loro velocità e il tempo rimasto; i **Download** della barra laterale mostrano quanti ne restano e a che punto sono, da qualsiasi scheda.

- Ⓐ su un gioco o su un pacchetto: **Pausa** o **Riprendi**, **Riprova**, oppure **Rimuovi** (ciò che ha già installato viene eliminato).
- Le azioni della coda stessa: **Metti tutto in pausa**, **Riprendi tutto**, **Rimuovi gli installati**.
- Un pacchetto già presente sulla console non viene installato di nuovo.

La coda è conservata sulla scheda SD (`sd:/config/boreale/pulka/queue.json`). Un download interrotto (Pulka chiuso, console spenta) viene messo in pausa al successivo avvio, e la sua installazione prosegue da dove si era fermata una volta ripreso.

## Quando un download si ferma

Una connessione persa o un server che per ora non può rispondere: Pulka riprova da solo tre volte, da dove si era fermato, poi il pacchetto dice perché non è riuscito e che cosa fare:

| Dice | Che cosa fare |
|---|---|
| connessione persa, server non disponibile | **Riprova** quando il server è tornato. Un server con due indirizzi: **Usa l'altro indirizzo del server**. |
| accesso negato | Il nome utente o la password: **Modifica il server**. |
| non più sul server | Il pacchetto è stato rinominato o spostato: **Cercalo nel catalogo** lo ritrova. |
| chiave del server non attendibile | Il server mostra un'altra chiave: dimentica la vecchia nel suo profilo, poi fidati di nuovo. Vedi [Certificati](servers.md#certificati). |
| spazio libero insufficiente | Libera dello spazio sulla scheda SD, poi **Riprova**. |
| pacchetto danneggiato | Un contenuto del pacchetto non è come dovrebbe: il file sul server potrebbe essere danneggiato. |

Un contenuto non firmato da Nintendo ferma il suo pacchetto: potrebbe essere stato modificato o danneggiato. **Installa comunque** prosegue, a tuo rischio.

## Installare da un URL

*Aiuto e info › Sviluppatore › Installa da un URL* installa un pacchetto da un indirizzo HTTPS in background: nessuna finestra blocca lo schermo, la pillola nell'intestazione mostra *Installazione di nome · 34 %* insieme al riepilogo dei download, e una notifica dice quando è finita o non è riuscita. Scegli di nuovo la stessa voce per annullarla (sulla console non ne resta nulla). Una sola installazione alla volta: la coda dei download la aspetta, e viene rifiutata mentre un download si installa.

## Le Switch 2 Edition

Una **Switch 2 Edition** è la versione per Switch 2 di un gioco della prima Switch. Un server la elenca sotto quel gioco, non come un altro gioco: il Catalogo mostra una sola copertina, e la pagina del gioco ha una riga per il **Gioco base** e una per la **Switch 2 Edition**.

- **Su una Switch 2**, scegli quale installare nella pagina del gioco. *Installa tutto* prende la Switch 2 Edition quando il server ce l'ha; la riga *Gioco base* installa invece il gioco della prima Switch.
- **Su una prima Switch**, l'edizione non viene mai proposta: la console non può avviarla. Una prima Switch non mostra ciò che è fatto solo per Switch 2: le Switch 2 Edition e i giochi per Switch 2, i loro aggiornamenti e contenuti aggiuntivi, i pacchetti NUP e gli homebrew proposti solo per Switch 2. Ciò che non si può riconoscere resta visibile.
- Una volta installata, la Libreria indica *Switch 2 Edition* accanto alla versione del gioco. Gli aggiornamenti e i contenuti aggiuntivi del gioco sono elencati come prima.

## Pacchetti NUP

Un server può offrire un gioco come pacchetto **NUP**, il formato letto dai launcher della Switch 2. Pulka non lo installa mai: lo **scarica nella cartella `/Games/` della scheda SD**, e il launcher che hai installato (N Launcher, NX2 BreRun…) lo avvia.

- I pacchetti NUP sono solo per Switch 2: una prima Switch non mostra né i pacchetti né le loro impostazioni. Un gioco che il server offre sia come NUP sia come pacchetto installabile compare una sola volta, come installabile.
- **Giochi Switch su Switch 2**: la console non può installarli, quindi Pulka mette nella stessa cartella un NSP, NSZ, XCI o XCZ che non richiede altro. Se nessun launcher sulla scheda legge un **NSZ o XCZ**, Pulka propone prima del download di **convertirlo** in NSP o XCI, oppure di scaricarlo così com'è. Nella conversione ogni contenuto è verificato con il suo SHA-256, non viene richiesta alcuna chiave né modificata alcuna firma, poi il file scaricato viene eliminato. Sulla scheda serve spazio per entrambi insieme.
- Il file viene scritto come `/Games/<gioco> [<id>][v<versione>].nup.part` e rinominato solo quando il suo SHA-256 coincide con quello del server: un download interrotto non lascia nulla che un launcher scambi per un gioco completo, e riprende da dove si era fermato.
- Una scheda FAT32 non contiene file da 4 GiB o più. **Dividi in parti i pacchetti NUP grandi** è su **Automatico** per impostazione predefinita: Pulka interroga la scheda una volta (imposta per un attimo un file temporaneo a 4 GiB, poi lo elimina) e scrive un pacchetto più grande in parti `….nup.001`, `….nup.002`… su una scheda FAT32, in un solo file su una exFAT. Se la scheda non può essere riconosciuta (meno di circa 4 GiB liberi), si usano le parti. Scegli **Sempre in parti** o **Mai (un solo file)** per forzare la scelta.
- **Apri in…** (nella pagina di un gioco depositato, quando Pulka è stato avviato dal menu degli homebrew) elenca i launcher trovati sulla scheda (`/switch/seedswap.nro`, `/switch/kgi/kgi.nro`, `/switch/nx2-flow/nx2-flow.nro`, `/switch/n-launcher/n-launcher.nro`, `/switch/nx2-brerun/nx2-brerun.nro`), chiude Pulka e avvia quello che scegli. Vengono elencati solo i launcher che leggono i file del gioco. NX2 BreRun scansiona `/Games/` e `/nx2-flow/games/` e non ha un'impostazione per un'altra cartella. nx2-flow e N Launcher leggono ciascuno una sola cartella: quando non è la cartella di deposito, Pulka propone di impostarla (la riga `games=` di `/nx2-flow/menu.cfg` o di `/switch/n-launcher/menu.cfg`). Il launcher non elenca più i giochi della cartella precedente. Pulka non sposta e non elimina alcun file, e un gioco preparato da nx2-flow non si avvia più se sposti il suo file. Le altre righe restano, ne viene conservata una sola volta una copia come `menu.cfg.pulka.bak` (rimettila al posto di `menu.cfg` per annullare), e un file che Pulka non comprende del tutto resta com'è: Pulka indica allora quale cartella scegliere nel launcher. Per SeedSwap, Pulka propone di aggiungere la cartella di deposito a `dump_dirs` in `config/seedswap/config.ini` quando SeedSwap non la legge: le altre righe restano come sono, ne viene conservata una copia come `config.ini.pulka.bak`, e non viene scritto nulla se il file supera i 4.096 byte che SeedSwap legge. SeedSwap legge i file `.nup` che si trovano direttamente in una cartella, non le parti (`.nup.001`) né le sottocartelle. La voce compare solo quando uno di questi launcher è sulla scheda. In *Preferenze › Download › Cartella dei pacchetti NUP › Un'altra cartella…* si può digitare un'altra cartella per i pacchetti. **KaiHEN Game Installer** (`/switch/kgi/kgi.nro`), un fork di SeedSwap, legge gli stessi formati; per esso Pulka aggiunge allo stesso modo la cartella di deposito a `dump_dirs` in `config/kgi/config.ini`.
- Una versione più recente dello stesso gioco sostituisce i file precedenti solo quando è completa e verificata. **Rimuovi da Games** (nella pagina del gioco) elimina i file, mai i salvataggi del launcher.
- L'elenco di ciò che è stato depositato è `sd:/config/boreale/pulka/placed.json`. Non viene installato nulla: il gioco non è nell'elenco della console.

## Copie dei salvataggi

*Preferenze › Download › Copie dei salvataggi* conserva i salvataggi dei tuoi giochi sulla scheda SD, in `sd:/config/boreale/pulka/saves/<title id>/`. **Copia ora tutti i salvataggi** copia il salvataggio di ogni gioco, per ogni utente della console; con **Copia i salvataggi all’apertura di Pulka** (inizialmente disattivata) succede a ogni avvio, e la copia prima di un aggiornamento (attiva) riguarda il gioco che sta per essere aggiornato. Un salvataggio invariato non viene ricopiato, restano le ultime 10 copie di ogni utente, e `history.json` accanto dice quando è stata fatta ciascuna, di chi è, la versione del gioco e un’impronta del contenuto. **Copie sulla scheda SD** le elenca per gioco con lo spazio occupato; da lì o dal menu del gioco si può ripristinarne una. La copia legge soltanto i salvataggi; i dati che un gioco scarica da sé (BCAT) restano fuori dalla copia completa.

**Rimettere una copia.** Il salvataggio attuale viene prima copiato sulla scheda e quella copia riletta; solo allora viene sostituito, e anche quanto scritto viene riletto. Se la copia richiede più spazio, il salvataggio viene prima ingrandito. Se la console resta senza corrente o Pulka si ferma a metà, Pulka lo dice alla riapertura e propone di rimettere il salvataggio di prima o di lasciare tutto com'è. Nulla viene scritto finché non scegli.

### Se arrivi da JKSV o Checkpoint

**Importa le copie di JKSV e Checkpoint** aggiunge alle copie di ogni gioco quelle lasciate da queste app sulla scheda SD, dove **Ripristina una copia salvata** le trova con il nome dell’app. I loro file vengono solo letti: nulla viene modificato o cancellato, e nessun salvataggio viene scritto. Il gioco e il profilo vengono da ciò che l’app ha scritto: la nota che JKSV mette nella copia, altrimenti il nome della cartella e una copia chiamata come la chiama JKSV; per Checkpoint, l’ID del gioco nella cartella e il soprannome dopo la data. Una copia di cui non si può sapere il gioco o il profilo, illeggibile o senza file resta fuori ed è indicata. Un secondo passaggio non aggiunge ciò che c’è già, e queste copie non contano fra le 10 né vengono cancellate.

### Inviarle a un server

**Invia a un server** (all’inizio disattivato) manda le copie a uno dei tuoi server, perché non stiano solo sulla scheda SD. Pulka prima chiede, nominando il server. Sono cifrate sulla console con una chiave ricavata dalla tua **frase di recupero**, la stessa dei [backup cifrati di Pulka](servers.md): il server non può leggerle, ma vede il gioco, la data, la dimensione e il nome della console. Da allora, dopo ogni copia parte la copia più recente di ogni gioco e utente che il server non ha, e i salvataggi vengono copiati a ogni apertura di Pulka. Un invio interrotto riprende da dov’era. **Sincronizza ora** copia e invia subito; **Frase di recupero** mostra di nuovo le parole. Servono un server che accetti salvataggi cifrati e il diritto ai salvataggi sul tuo account. Un account pieno non cancella nulla: Pulka lo dice, e tu elimini i vecchi salvataggi dalla pagina web del server. Non si scrive mai in un salvataggio della console. Tra i salvataggi di un gioco sul server, quelli inviati così sono segnati **Cifrato** e lì si possono solo eliminare.

## Impostazioni

Sotto la coda, e in [`config.json`](../config.md):

- La console non va mai in sospensione da sola durante i download (nulla da impostare). *Preferenze › Controller e riposo › Tieni la console sveglia* la tiene sveglia finché Pulka è in esecuzione. Con *Preferenze › Controller e riposo › Luce dei controller*, la luce HOME di un Joy-Con destro o di un Pro Controller pulsa durante un download e lampeggia se è fallito, finché non apri questa schermata; con *Feedback aptico*, il controller vibra quando un download finisce o fallisce.
- **Condividi gli homebrew con la rete** (disattivato in modo predefinito): vedi [Server › Homebrew](servers.md#homebrew).
- **Connessioni per download**, da 1 a 8 (4 in modo predefinito): quanti blocchi di un pacchetto (da 2 a 8 MB ciascuno, in base alla velocità reale e alla memoria libera della console) sono scaricati contemporaneamente da un server della libreria. Sono installati in ordine, man mano che arrivano, e un blocco interrotto riprende da dove si era fermato. Quando la rete o il server non tengono il passo, Pulka apre meno connessioni, poi torna alla sua impostazione. Avviato dall'album, ne apre al massimo due. Un'installazione da un URL e il download di un pacchetto NUP ne aprono altrettante e continuano con una sola quando una richiesta fallisce.
- **Scarica in anticipo**: mentre un pacchetto si installa, il successivo o i due successivi vengono scaricati sulla scheda SD, quando c'è spazio per loro e per la loro installazione; la loro installazione parte poi dal file. Ognuno occupa il doppio della sua dimensione sulla scheda SD finché non è installato (disattivato in modo predefinito).
- **Ho un launcher per i pacchetti NUP** (disattivato di default) e **Dividi in parti i pacchetti NUP grandi** (Automatico di default): vedi *Pacchetti NUP* sopra.

## Prima della prima installazione

I giochi installati in questo modo hanno bisogno di sys-patch o delle sigpatch per avviarsi. Quando Pulka non ne trova nessuno sulla console, lo dice prima di installare e chiede se proseguire.

Torna al [README](../../README.md).
