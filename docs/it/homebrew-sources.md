<!-- translated from docs/homebrew-sources.md, sha256 4d01820edb50 -->
# Fonti di homebrew

Una fonte è un elenco di homebrew che qualcuno pubblica su un sito. Pulka legge [Bivouac](https://bivouac.boreale.dev/) dal primo avvio: l'indice del progetto Boréale, che apre ogni file elencato e dice che cosa ha trovato. Puoi aggiungere altre fonti nello stesso formato. Non serve alcun server di libreria.

## Dove si trovano

Nel **Catalogo** e nella **Libreria** scegli **Homebrew**. Quelli dei tuoi server e delle tue fonti sono fianco a fianco; il primo pulsante ne tiene solo uno, il successivo una categoria. Il nome della fonte è scritto su ogni homebrew che non viene da Bivouac. Lo stesso homebrew in due fonti ha due voci: sono due file.

L'ordine è il voto, il migliore per primo. **Ordina e filtra** ha gli altri.

## Prima di installare

Un homebrew può fare qualsiasi cosa sulla console. La sua scheda gli dà un **voto su cinque**, in base a fatti verificati dalla sua fonte, e dice in una riga che cosa sapere prima di installarlo: apri la riga per il resto.

| Che cosa si legge | Che cosa significa |
|---|---|
| Agisce sul sistema | Agisce sull'avvio della console, sul suo software di sistema, sul suo hardware o sui suoi file di sistema. Il segno è lo stesso per tutti: viene da ciò che l'homebrew fa, mai da ciò che il suo autore ammette. |
| Ciò che il suo autore documenta | Un'informazione, con il modo di proteggersi. Non toglie nulla all'homebrew: né il voto né il posto. |
| Non ancora valutato | Manca una risposta per dare un voto. Non è nulla contro l'homebrew. |
| Rischi non esaminati | Nessuno ha guardato. Non è né un brutto segno né una promessa. |
| Nessun rischio noto | Qualcuno ha cercato e non ne ha trovati. Non è una promessa. |

Quando un errore può bloccare la console o danneggiarla, Pulka lo chiede una sola volta, tenendo premuto il pulsante.

## Installare e aggiornare

Il file viene dalla pagina del suo autore. Pulka confronta dimensione e SHA-256 con quelli dati dalla fonte prima di scrivere qualsiasi cosa, e non installa nulla se sono diversi. Ciò di cui un homebrew ha bisogno viene proposto insieme. Un file di impostazioni già presente in `sd:/config/` non viene mai sovrascritto. Un percorso fuori da `sd:/switch/` e `sd:/config/` viene mostrato prima. Un file che Pulka non sa aprire (un `.7z`) resta a te: la sua pagina si apre come codice QR.

- **Gli aggiornamenti** vengono dalla fonte da cui l'homebrew è stato installato, mai da un'altra. **Aggiorna tutto** prende quelli dei server e delle fonti.
- **Riavvio**: un homebrew che parte con la console funziona dopo un riavvio. Pulka lo dice.
- **Non più nella sua fonte**: resta sulla scheda SD e funziona ancora, senza aggiornamenti.
- **Installato a mano**: Pulka riconosce il file esatto di una fonte e può **seguirne gli aggiornamenti**. Se coincide solo il nome, chiede prima di sostituire qualcosa.
- **Non più mantenuto**: la scheda mette in alto i sostituti, il meglio valutato per primo.

## Il tuo accampamento, tra il telefono e la console

«Il mio accampamento» è l'elenco degli homebrew che tieni sul sito di Bivouac. Nel menu degli homebrew, **Il mio accampamento Bivouac** lo passa nei due sensi con un codice QR.

- **Invia al telefono**: il codice contiene gli homebrew installati qui che Bivouac conosce. Scansionalo e Bivouac li apre sul telefono. Oltre una novantina di homebrew, il codice contiene i primi e lo schermo lo dice.
- **Ricevi dal telefono**: scansiona il codice, poi conferma sul telefono, che deve essere sulla stessa rete locale. La console mostra allora ciò che è arrivato, con il voto di ciascuno. Niente è spuntato: scegli tu, poi arrivano le stesse domande di ogni installazione.

Per ricevere, Pulka ascolta sulla rete locale solo finché quella schermata è aperta, cinque minuti al massimo, per un solo accampamento e con un codice casuale ogni volta. Ne prende solo un elenco di nomi. Quella connessione non è cifrata: qualcuno sulla stessa rete potrebbe leggere quei nomi.

## Aggiungere una fonte

*Connessioni › Fonti di homebrew › Aggiungi una fonte* accetta un indirizzo `https://`. Pulka lo legge e mostra nome e sito prima che tu accetti. Bivouac non controlla nulla delle altre fonti: aggiungi solo quelle di persone di cui ti fidi.

Ogni fonte si può disattivare, rileggere o rimuovere; Bivouac si può solo disattivare. Pulka legge una fonte al massimo una volta al giorno e tiene l'ultima copia per quando non risponde. Quando una fonte dice di essersi spostata, Pulka chiede prima di seguirla. L'elenco è in `sd:/config/boreale/pulka/sources.json`.

## Pubblicare una fonte

Una fonte sono alcuni file JSON su un sito qualsiasi: [il formato](https://github.com/boreale-labs/Bivouac/blob/main/docs/source.md) è aperto. Pulka non elenca nulla che serva alla pirateria e non si installa mai da una fonte.
