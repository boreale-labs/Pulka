<!-- translated from docs/servers.md, sha256 5c5f1e98a31f -->
# Server della libreria

Pulka installa da un server della libreria che gestisci tu, su un computer o un NAS, e che parla [Lantern](https://lantern.boreale.dev): legge il catalogo del server, poi ne scarica i pacchetti, ciascuno verificato rispetto alla dimensione e allo SHA-256 che il server ha annunciato. Si possono conservare fino a 16 server, ciascuno con il proprio indirizzo.

Lantern è l'unico protocollo che Pulka parla. Un server che ne parla un altro (AeroFoil, Ownfoil, un indice JSON, quello di Tinfoil) ha bisogno di un bridge che lo serva come Lantern: [lantern-bridge](https://github.com/boreale-labs/lantern-bridge).

Pulka non invia mai a un server il numero di serie della console, e non dice nulla di ciò che contiene senza il tuo consenso (*Condivisione con il server*, più sotto).

## Aggiungere un server

**Connessioni › Server Lantern** li elenca, ciascuno con il suo stato, ed è lì che se ne aggiunge uno, si accede, lo si rinomina, sposta o rimuove. La stessa schermata è in PlayGuard: i server sono quelli di tutte le app Boréale. **Aggiungi un server**, in *Home* e nel *Catalogo* finché non ce n'è nessuno, e **Gestisci questo server**, nella pillola **Server** del *Catalogo*, portano anch'essi lì.

Per aggiungerne uno:

- **Cerca in questa rete** invia una richiesta di individuazione sulla rete della console (porta UDP 47115) ed elenca i server Lantern che rispondono.
- **Digita il suo indirizzo**: l'indirizzo del server. `https://`, sulla tua rete o via Internet; `http://` solo per un server della tua rete locale, [senza crittografia](#senza-crittografia).

Poi Pulka vi accede. La pagina di un server raccoglie il resto:

- ciò che Pulka ha lì: **Il mio account**, **Giochi inviati qui**, **La lista dei desideri del tuo account** e **Informazioni su questo server**, ciascuno mostrato quando il server lo offre;
- [**Servizi**](#servizi): cosa è attivo o no con questo server;
- **Accedi**, o **Accedi di nuovo**;
- **Nome**, come lo mostra il Catalogo;
- **Indirizzi**: **In questa rete** e **Via Internet**, almeno uno dei due, e **Quale indirizzo**: **Automatico** usa quello di rete quando il server vi risponde, altrimenti quello Internet; oppure sempre uno dei due;
- **Posto nell'elenco** e **Scarica anche altrove**, con due o più server;
- **Rimuovi questo server**, da tutte le app Boréale della console.

## Senza crittografia

Un server Lantern in `http://` è accettato solo sulla rete locale, mai su Internet, e solo con il tuo consenso: rifiuta, questa volta o sempre per quel server. La sua scheda mostra allora *Non crittografato* e dalla sua pagina si può ritirare il consenso. Un server abbinato in `https://` non viene mai chiamato in `http://`, e ricerca e inviti restano in `https://`. Chi è sulla tua rete può leggere ciò che passa, codice di abbinamento compreso, e modificare ciò che la console scarica e installa.

Anche un broker MQTT senza TLS richiede il tuo consenso: la sua password passa in chiaro e chi la legge può inviare ordini. Se il broker è su Internet, ogni ordine va confermato sulla console. Per questo l'agente deve essere aggiornato; Pulka avvisa quando è troppo vecchio.

## Più server

Con due o più server, la pillola **Server** del *Catalogo* dice anche che cosa viene mostrato, e Pulka conserva questa scelta da un avvio all'altro:

- **Tutti i server**: un solo catalogo per tutti. Un gioco che hanno più server appare una volta sola, con gli aggiornamenti e i DLC di ciascuno, e ogni pacchetto arriva da un server che lo ha. Il riquadro accanto alle copertine nomina i server che hanno il gioco e che cosa ha ciascuno, e dice quando è esattamente lo stesso file.
- **Per server**: una fila di copertine per ogni server, con il numero dei suoi giochi e se è stato raggiunto su questa rete o via Internet. **Vedi tutti**, in fondo a una fila, mostra solo quel server.
- **Un solo server**, con il suo nome: solo i suoi giochi, con le sue sezioni, i suoi messaggi e i suoi servizi.

Il nome, l'immagine, la descrizione e il voto di un gioco vengono dal primo server che li ha, e i successivi completano ciò che manca. **Posto nell'elenco**, nella pagina di un server, cambia quest'ordine; non sceglie da dove si scarica un gioco. Un server che non risponde non blocca nulla: i giochi degli altri ci sono, e la pillola, o la sua fila, dice perché mancano i suoi e permette di riprovare. **Richieste** si rivolge al server che scegli, e Pulka ti dice prima se un altro dei tuoi server ha già il gioco. Nessun server viene a sapere che ne hai un altro, e ciascuno riceve solo il proprio accesso.

**Quando un server si ferma durante un download**, Pulka continua da un altro che ha esattamente lo stesso file, dal byte in cui si era fermato: nulla viene scaricato due volte. Ciò che dà ciascuno viene controllato con le impronte del gioco stesso, e una parte che non corrisponde viene richiesta di nuovo a un solo server. Se nessun altro server ha quel file, si usa un altro pacchetto della stessa versione, e ciò che è già installato resta. Il download in corso, poi il suo menu, dicono chi si è fermato e che cosa ha dato ciascuno. Un server con *Scarica anche altrove* disattivato nella sua pagina ne resta fuori.

**Quando due dei tuoi server hanno lo stesso file grande** (100 MB o più) e ne elencano le parti, possono inviarlo insieme. Pulka comincia con uno, lo misura, poi prova l'altro accanto: ogni connessione prende la parte successiva dal server che la darebbe per primo, e il numero di connessioni resta quello che hai scelto. Il secondo viene tenuto solo se il download va almeno un quinto più veloce; altrimenti viene lasciato in pace, quindi due non sono mai più lenti di uno. Se smette di rispondere, chiede di tornare più tardi o invia una parte sbagliata, il primo continua da solo. Ogni server vede solo il proprio accesso. Il download in corso dice chi lo invia. Non c'è nulla da regolare: un server per cui il download da altri è disattivato resta fuori anche da questo.

**Quando un server ne indica un altro tuo**, un secondo con gli stessi account (SPEC § 26), Pulka chiede una sola volta se aggiungere anche quello, con il suo nome, il suo indirizzo e il server che lo indica: subito dopo l'abbinamento del primo, o dalla campana. Non c'è nulla da scrivere di nuovo: il primo server garantisce per questa console, e Pulka non dà nulla all'altro prima di aver controllato che sia quello indicato. Una volta aggiunto, è un server come gli altri: i tuoi giochi continuano da lì quando il primo non funziona. Se dici di no, non viene più chiesto: **Server non aggiunti**, sotto l'elenco in *Connessioni › Server Lantern*, lo tiene in elenco e lo aggiunge se cambi idea. Se cambia indirizzo, Pulka prende da solo quello nuovo quando dimostra di essere lo stesso server, altrimenti te lo chiede.

**Quando un server ha dei mirror**, copie dei suoi file su altre macchine che indica con ogni file (SPEC § 19.7), Pulka legge prima da quelli, quello consigliato dal server prima degli altri, passa a un altro quando uno rallenta e torna al server per ciò che nessuno dà. Un mirror non vede mai il tuo accesso al server. Quando il server dà l'impronta di ogni pezzo di un file (SPEC § 22.1), Pulka controlla ogni pezzo prima di installarlo o scriverlo, chiunque l'abbia inviato: quello che non corrisponde viene richiesto altrove, da solo. Il menu del pacchetto, nei *Download*, dice quanto è arrivato dai mirror. Mentre il server fa aspettare il turno alla tua console, un file che i suoi mirror hanno arriva da loro nel frattempo, e il tuo posto resta per gli altri.

**Quando il server non risponde** (spento o connessione interrotta), Pulka può continuare con i suoi mirror se il server lo permette (SPEC § 27). Finché risponde, dà a questa console un lasciapassare, valido fino a una data che sceglie lui e rinnovato col tempo, che apre i file a cui il tuo account ha diritto. Pulka lo conserva con il catalogo. Quando il server tace, un download in corso continua dai mirror da dove era arrivato, il *Catalogo* mostra i giochi del server com'erano e lo dice, e Pulka torna al server appena risponde. Il tuo accesso non viene mai inviato a un mirror e tutto ciò che arriva viene controllato. Un server in manutenzione, o che rifiuta questa console, non viene aggirato. *Connessioni › Quando un server non risponde* disattiva tutto questo e dice per ogni server fino a quando è possibile. Un file di più di 16 MB di cui il server non elenca i pezzi aspetta il server.

**Da una console vicina.** Un server può anche lasciare che le sue console si diano a vicenda i giochi che hanno installato (SPEC § 27.4). *Connessioni › Quando un server non risponde › Dare i miei giochi installati* fa di questa console una che dà: alle console del tuo account, o a tutte quelle del server. Pulka rilegge il gioco installato e lo consegna com'era sul server, ogni pezzo verificato prima di partire: solo sulla tua rete locale, solo finché Pulka è aperto, solo a una console che mostra il lasciapassare del server, e non sotto il 20% di batteria salvo in carica. *Prendere dalle console vicine* fa sì che questa console chieda loro ciò che il server non dà più; viene interpellata solo una console con una scheda firmata dal server, e tutto ciò che arriva è verificato. Entrambe le opzioni sono disattivate finché non le attivi. I giochi installati prima di questa versione, e quelli che la console non può ricomporre in modo identico (pacchetti compressi, la maggior parte delle immagini di scheda di gioco), non vengono dati.

**Senza alcun router.** *Collegamento diretto, senza router* (disattivato finché non lo attivi) aggiunge *Collega due console* nella stessa schermata. Con le console vicine, premi *Dare giochi* su una e *Ricevere giochi* sull’altra: si collegano via radio, mostrano lo stesso codice e quella che riceve prende dall’altra ciò che attende nei suoi download. Metti prima i giochi nei download: il catalogo resta visibile senza server. Valgono gli stessi permessi di una console vicina e ogni parte è verificata. Entrambe lasciano il Wi-Fi e poi ci tornano. Non si apre mai se il filtro famiglia limita la comunicazione. Non ancora provato su console.

| Due server insieme | Server spento, dai suoi mirror |
|---|---|
| ![Due server insieme](../../images/screenshots/together.png) | ![Server spento, dai suoi mirror](../../images/screenshots/away.png) |

| Quando un server non risponde | Collega due console |
|---|---|
| ![Quando un server non risponde](../../images/screenshots/nearby.png) | ![Collega due console](../../images/screenshots/link.png) |

## Abbinamento

Un server fa entrare una console una volta che una persona ha dato il suo consenso dal lato del server:

1. Pulka mostra un codice QR, l'indirizzo del server e un codice, con l'impronta della chiave del server quando il certificato è proprio del server.
2. Inquadra il codice QR con un telefono, oppure apri l'indirizzo e inserisci lì il codice. Accedi, controlla che il codice (e la chiave) sia lo stesso sui due schermi, poi fai entrare questa console.
3. Pulka viene informato e conserva ciò che il server gli ha dato: un token, legato a una chiave che questa console ha creato solo per questo server. Ogni richiesta è firmata con quella chiave, quindi una copia del solo token non apre nulla.

**Nome di questa console**, nella stessa schermata, è il nome con cui il server la elenca: cambialo lì prima di dare il consenso. Sulla console non si digita mai una password.

**Ho un codice d'invito** fa a meno del telefono: inserisci il codice che ti ha dato la persona che gestisce il server. Quando il server ha un certificato proprio, confronta prima la chiave mostrata con la sua: l'invito viene inviato solo al server che ha quella chiave.

Il token e la chiave sono conservati in `sd:/config/boreale/lantern.json`, sigillati per questa console (cifrati e autenticati con chiavi derivate da quelle della console stessa): una copia della scheda SD non apre nulla altrove. *Disconnetti*, in *Il mio account*, chiede al server di ritirare l'accesso di questa console, poi li cancella qualunque sia la risposta; eliminare il server o cambiarne l'indirizzo fa lo stesso. Se il server non è raggiungibile, Pulka lo dice: questa console resta nella sua lista dei dispositivi finché non la togli da lì.

**Sessione chiusa.** Quando il server non accetta più questa console (per esempio perché è stata tolta dalla sua lista dei dispositivi), Pulka dice che la tua sessione è stata chiusa e propone di accedere di nuovo. Nome, indirizzi e impostazioni del server restano.

## Il tuo account sul server

**Il mio account**, nel pulsante **Server** del *Catalogo* quando il server ha gli account, o nella pagina del server, mostra ciò che il server dice di te: il tuo nome lì e cosa puoi fare, i tuoi dispositivi e la tua attività recente, che puoi cancellare. La pagina dell'account del server si apre sul telefono con un codice QR, e anche **Disconnetti** è lì. **Informazioni su questo server**, nella pagina del server, mostra l'indirizzo del server, il suo software, la sua chiave e ciò che dice di sé. **Sincronizza**, nello stesso punto, rilegge il catalogo e i messaggi di questo server e gli invia quanto dovuto: ciò che hai accettato di condividere e il backup del giorno.

**Messaggi**, nello stesso pulsante quando il server li accetta, serve a scrivere a chi lo gestisce e a leggerne le risposte e gli annunci. La campanella avvisa quando ce ne sono da leggere. Un messaggio può avere un'immagine e fino a tre pulsanti: un gioco o un homebrew del server, una schermata di Pulka, una risposta da inviare, un link mostrato come codice QR. Non si apre nulla finché non ne premi uno, nessun pulsante installa qualcosa da solo, e quello per cui Pulka non ha nulla non viene mostrato. Pulka cerca nuovi messaggi all'avvio, poi ogni cinque minuti, e ogni 45 secondi finché la loro schermata è aperta. Un messaggio può anche apparire come breve avviso o come banner in cima a *Home*, o a schermo intero all'avvio di Pulka se lo permetti per quel server; mai sopra un'altra schermata o un gioco, né durante un'installazione. *Impostazioni dei messaggi*, nella loro schermata, decide tutto questo server per server, per tutte le app Boréale, e il server sa quali hai visto solo se accetti. Un messaggio che non è partito resta sulla schermata con il motivo, da inviare di nuovo o modificare; rimuoverne uno lo toglie solo dalla tua vista. Se questa console non può ancora leggerli, la campanella e la schermata propongono **Accedi di nuovo**. *Il mio account* è anche nelle *Connessioni*, una volta fatto l'accesso.

**Accesso fatto prima.** All'accesso, Pulka chiede al server il catalogo, i cheat, i salvataggi, le richieste, l'account e i messaggi; il server concede ciò che ha e ciò che accetti. Pulka chiede anche di potervi conservare i propri backup cifrati (più sotto). Un accesso non guadagna diritti in seguito. Una console che ha fatto l'accesso prima che Pulka chiedesse l'account continua a funzionare come prima, e la campanella propone **Accedi di nuovo** per vederlo; se lasci stare, non cambia altro. Fatto di nuovo l'accesso, quello vecchio viene ritirato dal server. Lo stesso vale per i backup: una console che ha fatto l'accesso prima che Pulka li chiedesse accede di nuovo una volta sola.

## Un accesso sospeso

Chi gestisce un server può sospendere l'accesso di una console. Le schermate di Pulka di quel server allora lo dicono, con ciò che resta chiuso nel frattempo e a chi rivolgersi, e non propongono un nuovo accesso, che non cambierebbe nulla. L'avviso scompare da solo quando la sospensione è tolta. Il codice di accesso sullo schermo resta lo stesso finché è valido: se esci dalla schermata e la riapri, mostra lo stesso.

Se ha indicato il motivo e la data di fine, le schermate dicono anche quelli, e i suoi messaggi restano aperti, da leggere e a cui rispondere, se il server li tiene aperti. La console conserva la chiave del dispositivo di un server dopo la disconnessione e la invia di nuovo a un nuovo abbinamento, così la sospensione non si toglie in questo modo.

## Servizi

La pagina di un server elenca cosa può fare con questa console; ogni riga dice **Attivo**, **Non attivo**, **Proposto dal server** o **Obbligatorio**:

- **Backup crittografati**: quelli di Pulka. Li conserva un solo server alla volta: attivarli altrove li sposta lì.
- **Salvataggi dei giochi**: i salvataggi che invii a quel server. Pulka chiede una volta, nominando il server, prima che parta il primo. Una volta attivo, **Gestisci** invia le copie da sé e apre i salvataggi che il server conserva; **Disattiva** non ne invia più. Un server può non accettare nuovi salvataggi: quelli che ha restano disponibili.
- **Condivisione con il server**: ciò che hai accettato di dirgli.
- **Messaggi**: cosa il server può sapere dei messaggi che hai visto. I messaggi si leggono da **Il mio account**.

Un server può richiedere i backup o i salvataggi: lo dice prima di chiedere un codice di accesso, e una console già connessa non viene mai bloccata. Disattivare un servizio accettato come obbligatorio avvisa prima: Pulka non usa più quel server finché non è di nuovo attivo.

## Backup cifrati di Pulka

Quando il server lo offre e chi lo gestisce lo ha attivato, **Backup cifrati** (*Connessioni*, o la pagina del server) vi conserva una copia di Pulka: le sue impostazioni, la tua lista dei desideri e i giochi che non vuoi più vedere suggeriti. È cifrata sulla console prima di partire: il server non può leggerla. Mai inclusi: i tuoi server e i loro accessi, una chiave, o gli indirizzi che hai digitato (database dei titoli, server dell'ora).

La prima volta Pulka chiede il tuo consenso e mostra una **frase di recupero** da scrivere su carta; tre dei suoi gruppi vengono richiesti di nuovo. Senza di essa, e senza una console che la conserva ancora, nessuno può aprire questi backup. È la stessa per tutti gli homebrew Boréale della console: se PlayGuard ne ha già una, non c'è nulla di nuovo da scrivere. Poi ne parte al massimo uno al giorno, all'avvio di Pulka se qualcosa è cambiato, o subito con *Esegui il backup ora*. Se il server ne rifiuta uno, lo dice la campanella. Con l'agente installato (Switch 1), un backup ancora in partenza quando Pulka viene chiuso lo termina l'agente, e la schermata dice quando puoi chiuderlo. Quello che non è partito resta in attesa in *I miei backup*, con *Invia ora*; all'avvio successivo Pulka dice se l'agente l'ha inviato, e dopo tre giorni l'agente rinuncia. Serve un server il cui certificato sia garantito da un'autorità pubblica, non uno la cui chiave è stata fissata.

La schermata indica il backup più grande che il server accetta e quanti ne conserva per console. Mentre uno viene inviato, mostra la fase, ciò che ha già lasciato la console e ciò che contiene (le impostazioni, la lista dei desideri, i giochi da non suggerire, ciascuno con la sua dimensione). Puoi lasciare la schermata: l'invio continua finché Pulka resta aperto, e non ne parte un secondo. Chiudere Pulka lo interrompe. *Vedi il contenuto*, su un backup già presente, elenca le stesse cose per quello.

*Cosa contengono i miei backup*, in quella schermata, sceglie cosa vi entra: le impostazioni, la lista dei desideri, i giochi da non suggerire (all'inizio tutti e tre, almeno uno). Un elenco vuoto viene lasciato fuori. Se una parte scelta non si legge, non parte nessun backup e la campanella lo dice, così quelli incompleti non scacciano mai quelli completi. Il ripristino cambia solo ciò che il backup contiene; il resto rimane sulla console com'è. Un server può chiedere di sapere quali tipi di dati contiene un backup, con la versione di Pulka, mai il loro contenuto: lo sa solo se accetti, e un server che lo richiede non prende nuovi backup senza.

Ripristinarne uno sostituisce le impostazioni di Pulka, la lista dei desideri e i giochi da non suggerire; i server restano come sono. Un backup che non si apre per intero, o fatto da un Pulka più recente, non cambia nulla. Su un'altra console li apre la frase di recupero. *Interrompi i backup* chiede se tenere o cancellare quelli sul server. Se il backup contiene almeno due tipi di dati, il ripristino chiede prima quali recuperare, e scarica solo quelli.

## Condivisione con il server

Quando chi gestisce il server chiede che cosa c'è sulla tua console, una sola schermata lo dice dopo l'accesso o all'avvio di Pulka: che cosa la console invierebbe, che cosa ne fa il server e per quanto tempo, poi **Attiva tutto**, **Scegli** o **No, grazie**. Nulla parte prima del tuo consenso, e con un server che non chiede nulla non viene proposto nulla. Pulka può dire il sistema (la versione, il modello della console, Atmosphère e l'agente Boréale), i giochi, gli aggiornamenti e i contenuti aggiuntivi installati con le loro versioni, gli homebrew della scheda SD con il nome e la versione che si danno, e quali messaggi hai visto. Quando il server lo chiede, Pulka può anche dire a che velocità sono andati i tuoi download da quel server su 4 settimane: quanti, la loro velocità abituale, che cosa li ha rallentati, Wi-Fi e il suo segnale o cavo, memoria della console o scheda SD. Mai il gioco né il giorno, e nessun server riceve i dati di un altro. Sono conservati sulla scheda SD solo dopo il tuo consenso, e cancellati se cambi idea; **Vedi le velocità inviate**, sulla stessa schermata, mostra esattamente che cosa parte. Mai il numero di serie, chi gioca, quando o per quanto tempo, il nome di un file o lo spazio rimasto. Il server conosce la console con il nome che le hai dato all'accesso e con un identificativo estratto a caso solo per quel server. Tenere una cronologia della console e contare i tuoi giochi nelle classifiche hanno ciascuno la propria riga: *Scegli* lascia fuori ciò che non vuoi.

Poi Pulka lo invia al massimo una volta al giorno, e dopo una modifica; mai da solo mentre un gioco è aperto. **Condivisione con il server** (*Connessioni*, o la pagina del server) mostra che cosa è attivo e interrompe una cosa o tutto: ciò che spegni viene cancellato dal server. Anche uscire dall'account, eliminare il server o cambiarne l'indirizzo cancella tutto lì, e conserva i tuoi backup cifrati. Se in quel momento il server non è raggiungibile, Pulka lo dice: rimuovi questa console dal tuo account lì, e ciò che condivideva se ne va con essa.

Un server può **richiedere** parte di tutto questo e **proporre** altre righe. Prima di dare un codice di accesso, una schermata mostra ciò che chiede: le righe richieste sono bloccate, quelle proposte partono attivate e nulla viene inviato finché non scegli. Se rifiuti, non viene inviato nulla, nemmeno il rifiuto, e nessun codice viene chiesto. Un server a cui avevi già effettuato l'accesso e che inizia a richiedere qualcosa lo dice, subito o dalla data che indica. Finché non accetti, il suo *Catalogo* dice *In attesa del tuo consenso*; dopo un rifiuto, Pulka non lo chiama più e non lo conta come un errore. **Vedi cosa chiede**, nel *Catalogo*, ripropone la domanda in qualsiasi momento. Disattivare più tardi una riga richiesta prima ti avvisa. Una versione di Pulka precedente non può accedere a un server che richiede qualcosa. Un download, dei trucchi, dei salvataggi, una richiesta o un homebrew chiesti a un server così dicono lo stesso e portano a quella schermata: appena accetti, quello che avevi chiesto riprende. Nel frattempo un download resta in coda, o prende il file da un altro dei tuoi server che ce l'ha, e nessuna schermata si apre da sola per questo.

## Giochi inviati a questa console

Dal tuo account sul server, o da un'altra app che ne ha il permesso, puoi inviare un gioco a questa console invece di cercarlo qui. **Giochi inviati qui**, che si apre dalla campanella, dal primo elenco della *Home* o da *Connessioni*, mostra che cosa è arrivato: ogni gioco con la sua copertina, chi l'ha inviato, le sue dimensioni con aggiornamenti e contenuti aggiuntivi, e lo spazio che resta sulla scheda SD. Si può anche partire da Atlas, dalla pagina di un gioco: [la guida del Bridge](https://bridge.lantern.boreale.dev/it/send/?utm_source=github&utm_medium=docs) mostra i passi, da Atlas alla console.

- **Scarica** lo aggiunge ai *Download*, come qualsiasi gioco del *Catalogo*.
- **No, grazie** lo rifiuta: esce dall'elenco.
- Se lo spazio non basta, il gioco dice quanto ne manca: liberane, oppure rifiutalo.

**Quando viene inviato un gioco** (sotto i giochi, o **Giochi inviati qui** nella pagina del server) si sceglie server per server, solo per questa console: **Chiedimi prima**, come all'inizio; **Scaricalo subito**, tranne un gioco che richiede la tua risposta, per esempio perché è fatto per un sistema più recente; oppure **Non accettarne**, che rifiuta anche quelli in attesa. Con un limite di età sull'account, Pulka chiede sempre prima.

Pulka guarda all'avvio, poi ogni minuto finché è aperto. Il server viene a sapere che fine fa ogni gioco inviato, e nient'altro: visto, in download, installato, rifiutato, oppure non riuscito e perché. Una risposta data mentre il server non è raggiungibile resta sulla scheda SD e viene comunicata più tardi; un download interrotto riprende da dove si era fermato. Una console che ha effettuato l'accesso prima che Pulka potesse ricevere giochi lo effettua di nuovo una sola volta: lo propone la campanella.

## Una sola lista dei desideri con il tuo account

Su un server che lo offre, la tua lista dei desideri in Pulka e quella del tuo account diventano una sola: un gioco desiderato sulla pagina del server, su Atlas o su un'altra console appare qui, e viceversa. Pulka chiede prima, per ogni server, nella campanella e in *Connessioni*:

- **Avere una sola lista**: le due liste vengono unite, poi un gioco aggiunto o tolto da una parte lo è anche dall'altra.
- **Tenerla su questa console**: non viene inviato né letto nulla.

**La lista dei desideri del tuo account**, che si apre dall'ultimo riquadro della lista dei desideri della *Home* o da *Connessioni*, la mostra per intero, prima i giochi che i tuoi server hanno; Ⓐ apre un gioco, Ⓧ lo toglie. Un gioco che nessun server ha ancora resta lì, e la campanella avvisa quando un server ce l'ha.

Vengono inviati solo i giochi che desideri, mai ciò che è installato. Ciò che cambi mentre il server non è raggiungibile resta sulla scheda SD e viene comunicato più tardi. **Smettere di condividerla** lascia a ciascuna parte i suoi giochi; **Smettere ed eliminarla dal server** la chiude anche per gli altri tuoi dispositivi. Se la lista è stata eliminata sul server, questa console tiene la propria e chiede prima di inviarla di nuovo. Una console che ha fatto l'accesso prima che Pulka lo sapesse fare accede di nuovo una sola volta: la campanella lo propone.

## Cosa offre un server

Il catalogo è fatto dalle sezioni del server e dai suoi giochi, con le loro dimensioni e versioni, e dal suo messaggio del giorno. Quando il server conserva schede dei titoli, Pulka chiede quelle dei primi 300 giochi: il loro editore, la data, i generi e l'icona completano ciò che Nlib API non conosce (un gioco di cui non ha una pagina, o l'assenza di rete), e l'icona compare in *Download*. La pagina del gioco usa anche l'immagine larga della scheda come banner, il suo testo breve come introduzione (quello di Nlib API lo sostituisce quando ne ha uno), le sue classificazioni per età e, quando il server lo indica, il nome della versione accanto al suo numero e lo spazio che il gioco occupa una volta installato. Un server offre più o meno di questo, e Pulka mostra ciò che offre. Una volta letto il suo catalogo, la sua pillola **Server** nel *Catalogo* ha fino a tre righe in più, e la pagina di un gioco fino a due (nel *Catalogo*, e nella *Libreria* per un gioco di quel server):

La pagina di un gioco mostra anche ciò che la scheda del server dice in più, quando ce l'ha: i voti della critica e dei giocatori, la popolarità (con la crescita della settimana), i giochi più simili che il server può darti, gli altri negozi che lo vendono, la descrizione lunga e le schermate quando Nlib API non ne ha, e la fonte di ogni testo e immagine. Un riassunto di Wikipedia mostra sempre il suo credito: la licenza (CC BY-SA 4.0) e la pagina. Ⓐ su un negozio o una fonte ne mostra l'indirizzo come codice QR per un telefono; altrimenti non viene aperto né inviato nulla. La scheda viene riletta a ogni apertura di una pagina.

- **Cheat**: i cheat del server, per gioco e per build. **Installa** scrive il file di una build dove Atmosphère lo cerca, `sd:/atmosphere/contents/<title id>/cheats/<build id>.txt`; **Installa tutte le build** le scrive tutte, e Atmosphère carica quella che corrisponde alla versione del gioco. I codici di una build si possono mostrare, e un file si può rimuovere.
- **Copie dei salvataggi**: i salvataggi di un utente (scelto prima quando la console ne ha diversi) e le copie che ne ha il server. **Copia ora questo salvataggio** invia il salvataggio del gioco, con una nota per riconoscerlo; **Rimetti su questa console** sostituisce il salvataggio con una copia. Il salvataggio sostituito viene prima conservato sulla scheda SD, in `sd:/config/boreale/pulka/saves/<title id>/`, e rimesso a posto se qualcosa va storto. Un gioco deve essere stato giocato almeno una volta sulla console perché ci sia un salvataggio in cui metterne uno. Non viene scritto nulla prima di aver riletto quella copia, e anche ciò che è stato scritto viene riletto. Un salvataggio non si può rimettere su una Switch 2 (la scrittura non è stata provata lì), né con un gioco aperto.
- **Richieste**: i giochi che hai richiesto al server e a che punto è ciascuno: *In attesa*, *Ora sul server* o *Rifiutata*. Quando chi gestisce il server dice perché ha rifiutato una richiesta, le sue parole seguono; premi la riga per leggerle per intero. **Richiedi un gioco** ne trova uno dal nome nei database dei titoli, o dal suo title id.

Ciò che una persona può fare dipende dagli ambiti (scope) che il server ha dato a questa console quando si è abbinata.

## Homebrew

Accanto a quelli dei server, il Catalogo elenca gli homebrew di Bivouac e delle fonti che aggiungi: vedi [Fonti di homebrew](homebrew-sources.md).

Il *Catalogo* elenca gli homebrew che un server offre per la console (SPEC § 8) quando la sua pillola *Mostra* dice *Homebrew*: il nome, la versione e l'autore, e se la console lo ha o ha un aggiornamento. La *Libreria* mostra, con la stessa pillola, gli homebrew che la console ha, e *Home* ottiene un riquadro con quanti hanno un aggiornamento (contati anche nel badge di Home). **Installa** scarica il pacchetto per intero, ne verifica la dimensione e lo SHA-256 rispetto a ciò che il server ha annunciato, poi lo scrive dove dice il profilo Switch: un singolo `.nro` in `sd:/switch/<id>/<id>.nro`, un overlay in `sd:/switch/.overlays/`, un archivio estratto nella sua cartella. Ogni file di un archivio è verificato rispetto al manifest del pacchetto prima che uno qualsiasi venga spostato a posto. Un pacchetto che scrive fuori dalle proprie cartelle (sotto `sd:/atmosphere/`, per esempio) mostra prima ogni percorso e si installa solo se sei d'accordo. Un **aggiornamento** di un singolo file riutilizza ciò che la copia sulla scheda SD contiene già: quando il pacchetto offre un indice dei blocchi (SPEC § 22), vengono scaricati solo i blocchi che differiscono, ciascuno verificato, e il file intero è verificato alla fine (un server senza indice, o un indice che non corrisponde, dà il file intero come prima). Quando il server offre dei peer (SPEC § 19), la console chiede prima, al massimo una volta al minuto, alle altre console abbinate della rete se una ha già il pacchetto: ciò che un peer dà è verificato blocco per blocco e per intero come qualsiasi download, con un'autorizzazione che nomina questo solo file e nulla delle credenziali del server, e un peer che non lo ha o che fallisce viene saltato (vedi sotto per il verso opposto). Quando l'installazione è finita, il messaggio dice da dove è venuto il pacchetto: il peer che lo ha dato, o quanto poco un aggiornamento ha dovuto scaricare. Un **aggiornamento** rimuove anche i file che la nuova versione non include più; **Rimuovi** elimina ciò che l'homebrew ha scritto e le cartelle che ha lasciato vuote. Un **port** (un motore ricostruito per far girare un gioco, SPEC § 8.6) richiede file della tua copia del gioco: il menu del port ha **Verifica i dati del gioco**, che cerca ogni file richiesto dove la voce indica (sotto `sd:/switch/<port>/`, per esempio), lo legge e dice quali mancano, ciascuno con dove trovarlo nella tua copia, oppure se un file è stato solo trovato e non verificato. Del gioco non viene mai scaricato nulla. Una voce la cui cartella dei dati si trova fuori dai posti che il profilo Switch consente per i port non è elencata. Ciò che è installato è conservato in `sd:/config/boreale/pulka/homebrew.json`. Con *Download › Condividi gli homebrew con la rete* attivo (è disattivato finché non lo attivi), questa console dà anche i file degli homebrew che ha installato interi da un server alle altre console abbinate della stessa rete privata (SPEC § 19.4): risponde alle loro ricerche di peer, e serve un file solo a una richiesta che porta un'autorizzazione di breve durata del server che nomina, per quel solo file, e solo a indirizzi della tua rete, un download alla volta. Non serve mai un salvataggio, una chiave, un gioco o un'impostazione. Ciò che tiene è elencato in `sd:/config/boreale/pulka/peers.json`.

**Fidarsi di un'altra console.** Quando un'altra console della tua rete ha il file che installi, Pulka chiede prima di prendere qualsiasi cosa da lì (SPEC § 19.6): **Rifiuta** (la scelta predefinita, e ciò che fa B: il file arriva dal server), **Fidati una volta** (solo questa installazione) o **Fidati sempre (fissa)** (da ora in poi, senza chiedere). Mostra l'impronta del certificato con cui risponde l'altra console: confrontala con *Impronta di questa console*, in *Connessioni › Scambio con altre console* di quella console. Se una console fissata mostra un altro certificato, o non cifra più la connessione, la domanda torna con il motivo. Una che non dice chi è può essere usata una volta, mai fissata. Le console fissate sono in *Connessioni › Scambio con altre console › Console attendibili*, dove puoi dimenticarne una. Una console che condivide i suoi file lo fa in HTTPS, con una chiave creata su di essa e conservata sigillata sulla sua scheda SD, quindi la sua impronta resta la stessa.

**Filtro famiglia.** Quando il filtro famiglia della console limita la comunicazione con altri utenti, Pulka rifiuta questo scambio in entrambi i sensi: non risponde alle ricerche di un'altra console, non le dà nulla, non ne cerca e non prende nulla da nessuna, nemmeno da una console fissata. Lo dicono *Connessioni › Scambio con altre console* e la fine di un'installazione. Lo scambio riprende da solo finché le restrizioni sono sospese con il PIN della console, o appena questa viene disattivata. Se il filtro famiglia non può essere letto, lo scambio viene rifiutato lo stesso. Il tuo server della libreria non è un'altra persona: le installazioni da lì, i suoi salvataggi e la sua ricerca in rete non cambiano. Pulka legge soltanto questa impostazione: non la modifica mai e non chiede mai il PIN.

**Fatto per Switch 1 o Switch 2.** Entrambe le console usano file `.nro`, e uno fatto per l'altra console potrebbe non funzionare. Prima di scaricare un homebrew, dal server o da un'altra console, Pulka legge l'inizio del suo programma: gli strumenti per Switch 2 vi contrassegnano ciò che producono. Su una Switch 1, un homebrew contrassegnato per Switch 2 viene rifiutato. Su una Switch 2, Pulka avvisa se non è contrassegnato per essa, e si può installarlo comunque. Quando il server elenca lo stesso homebrew (stesso nome, stesso autore) anche per la tua console, Pulka propone quello. I programmi di un archivio vengono controllati una volta scaricato, prima che un file sia messo al suo posto. Quando nulla dice per quale console è, Pulka lo dice e non tira a indovinare. Su una Switch 2, gli homebrew che un server propone solo per Switch 1 sono nascosti: *Preferenze › Mostra gli homebrew per Switch 1* li mostra di nuovo, in fondo all'elenco e con lo stesso avviso. Quelli già sulla scheda SD restano in elenco. Su una Switch 1 non viene mostrato ciò che è proposto solo per Switch 2.

**Un pacchetto per un sistema più recente.** Quando il server dice che un pacchetto richiede un sistema più recente di quello della console, Pulka lo segnala prima del download, con entrambe le versioni, e puoi scaricarlo comunque. Lo rifiuta solo quando è il pacchetto stesso a dichiarare quella versione. Una versione illeggibile viene ignorata.

## Download

Un pacchetto viene installato man mano che arriva: l'installer chiede al server gli intervalli (range) di cui ha bisogno, ciascuno una richiesta firmata del client dell'SDK, quindi l'installazione prosegue mentre il pacchetto si scarica e non occupa spazio oltre a sé stessa. I contenuti sono verificati dall'installer mentre li legge; lo SHA-256 del file intero è verificato solo per un pacchetto scaricato in anticipo, che il client scrive sulla scheda SD (un download interrotto riprende da dove si era fermato, con il file prima sottoposto di nuovo a hash) e che viene installato da quel file una volta completo.

## Un server in manutenzione

Chi gestisce un server può metterlo in manutenzione per un po' (SPEC § 4.4). In quel caso niente è guasto: Pulka dice *In manutenzione*, fino a quando se il server indica un'ora, e le parole lasciate dal suo operatore. Il *Catalogo* resta com'era all'ultima lettura. Ciò che chiedi nel frattempo aspetta nei *Download* insieme a quelli in corso, e tutto riprende da solo, da dove si era fermato, quando il server torna. Se un altro dei tuoi server ha lo stesso file, Pulka lo prende da lì, e ciò che viene dagli altri server non aspetta. Una manutenzione prevista è annunciata nel menu del server e nelle notifiche, con un promemoria un quarto d'ora prima. **Riprova** interroga subito il server.

## Certificati

Ogni connessione è HTTPS con il certificato verificato; nessuna impostazione disattiva il controllo.

- Un server con un certificato di un'autorità nota (Let's Encrypt, per esempio) è considerato attendibile così com'è.
- Un server **sulla tua rete** con un certificato proprio: l'abbinamento mostra l'impronta della sua chiave, accanto al codice. Confrontala con quella che mostra il server; una volta abbinato, il server è considerato attendibile con quella sola chiave (fissata).
- Se reinstallato, o se riceve un nuovo certificato, il server mostra un'altra chiave: Pulka la rifiuta. Scegli **Il mio account** nella pagina del server, poi **Disconnetti**, e accedi di nuovo, dopo aver confrontato la nuova chiave.

## Dove sono conservati i server

`sd:/config/boreale/servers.json`: il nome di ogni server, i suoi indirizzi e il suo `uid`. Le sue credenziali sono in `lantern.json`, per quell'`uid`.

I server sono di tutte le app Boréale della console: ciò che si aggiunge, si collega, si modifica o si elimina in Pulka vale anche in PlayGuard, e viceversa, con un solo accesso per server che ha i diritti di entrambe. Il server elenca quindi la console una sola volta, come *Boréale* e quattro caratteri se non le dai un nome. Ciò che accetti di inviare resta proprio di ogni app. Disconnettersi in una disconnette entrambe. Un'app non ancora aggiornata tiene il proprio elenco fino all'aggiornamento.

Torna al [README](../../README.md).
