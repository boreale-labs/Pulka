<!-- translated from docs/downloads.md, sha256 e237f62e0449 -->
# Downloads

Die Seite eines Spiels im *Katalog* fügt seine Pakete den **Downloads** hinzu: sein Basisspiel, seine Updates und seine Zusatzinhalte, jedes ein Paket. Sie werden eines nach dem anderen installiert. Jedes Paket wird installiert, während es ankommt, vom Server über signierte Bereiche gelesen (die `Range`-Anfragen des Lantern-Clients): Nichts wird zuerst auf die SD-Karte geschrieben, sodass es über seine Installation hinaus keinen Platz braucht. Ein im Voraus geladenes Paket (siehe unten) wird aus seiner Datei auf der SD-Karte gelesen, die der Client beim Schreiben gegen Größe und SHA-256 des Servers geprüft hat und die gelöscht wird, sobald das Paket installiert ist.

## Die Warteschlange

Jedes Spiel zeigt seine Pakete, mit ihrem Fortschritt, ihrer Geschwindigkeit und der verbleibenden Zeit; die **Downloads** der Seitenleiste zeigen aus jedem Tab, wie viele übrig sind und wo sie stehen.

- Ⓐ auf einem Spiel oder einem Paket: **Pausieren** oder **Fortsetzen**, **Erneut versuchen** oder **Entfernen** (was bisher installiert wurde, wird gelöscht).
- Die eigenen Aktionen der Warteschlange: **Alle pausieren**, **Alle fortsetzen**, **Installierte entfernen**.
- Ein Paket, das schon auf der Konsole ist, wird nicht noch einmal installiert.

Die Warteschlange wird auf der SD-Karte gespeichert (`sd:/config/boreale/pulka/queue.json`). Ein abgebrochener Download (Pulka geschlossen, die Konsole ausgeschaltet) wird beim nächsten Start pausiert, und seine Installation läuft nach dem Fortsetzen dort weiter, wo sie stehen blieb.

## Wenn ein Download stoppt

Eine verlorene Verbindung oder ein Server, der vorerst nicht antworten kann: Pulka versucht es dreimal von selbst erneut, von dort, wo es stehen blieb, dann sagt das Paket, warum es fehlgeschlagen ist und was zu tun ist:

| Es heißt | Was zu tun ist |
|---|---|
| Verbindung verloren, Server nicht verfügbar | **Erneut versuchen**, sobald der Server wieder da ist. Ein Server mit zwei Adressen: **Andere Adresse des Servers verwenden**. |
| Zugriff verweigert | Der Benutzername oder das Passwort: **Server bearbeiten**. |
| nicht mehr auf dem Server | Das Paket wurde umbenannt oder verschoben: **Im Katalog suchen** findet es wieder. |
| Serverschlüssel nicht vertraut | Der Server zeigt einen anderen Schlüssel: Vergessen Sie den alten in seinem Profil und vertrauen Sie dann erneut. Siehe [Zertifikate](servers.md#zertifikate). |
| nicht genug freier Speicher | Schaffen Sie Platz auf der SD-Karte, dann **Erneut versuchen**. |
| beschädigtes Paket | Ein Inhalt des Pakets ist nicht, wie er sein sollte: Die Datei auf dem Server könnte beschädigt sein. |

Ein Inhalt, der nicht von Nintendo signiert ist, stoppt sein Paket: Er könnte verändert oder beschädigt worden sein. **Trotzdem installieren** macht weiter, auf eigenes Risiko.

## Von einer URL installieren

*Hilfe und Info › Entwickler › Von einer URL installieren* installiert ein Paket von einer HTTPS-Adresse im Hintergrund: Kein Dialog blockiert den Bildschirm, die Pille in der Kopfzeile zeigt *Name wird installiert · 34 %* mit der Zusammenfassung der Downloads, und eine Kurzmeldung sagt, wann die Installation fertig oder fehlgeschlagen ist. Wählen Sie denselben Eintrag erneut, um sie abzubrechen (nichts davon bleibt auf der Konsole). Es läuft immer nur eine Installation: Die Warteschlange der Downloads wartet auf sie, und sie wird abgelehnt, während ein Download installiert wird.

## Switch 2 Editions

Eine **Switch 2 Edition** ist die Switch-2-Fassung eines Spiels der ersten Switch. Ein Server führt sie unter diesem Spiel, nicht als eigenes Spiel: Der Katalog zeigt ein einziges Cover, und die Seite des Spiels hat eine Zeile für das **Hauptspiel** und eine für die **Switch 2 Edition**.

- **Auf einer Switch 2** wählst du auf der Seite des Spiels, welche installiert wird. *Alles installieren* nimmt die Switch 2 Edition, wenn der Server sie hat; die Zeile *Hauptspiel* installiert stattdessen das Spiel der ersten Switch.
- **Auf einer ersten Switch** wird die Edition nie angeboten: Die Konsole kann sie nicht starten. Eine erste Switch zeigt nicht an, was nur für die Switch 2 gemacht ist: Switch 2 Editions und Switch-2-Spiele, ihre Updates und Zusatzinhalte, NUP-Pakete und nur für die Switch 2 angebotene Homebrew. Was sich nicht erkennen lässt, bleibt sichtbar.
- Nach der Installation zeigt die Bibliothek *Switch 2 Edition* neben der Version des Spiels. Updates und Zusatzinhalte des Spiels werden wie bisher aufgeführt.

## NUP-Pakete

Ein Server kann ein Spiel als **NUP**-Paket anbieten, das Format, das die Launcher der Switch 2 lesen. Pulka installiert es nie: es **lädt es in den Ordner `/Games/` der SD-Karte herunter**, und der Launcher, den Sie installiert haben (N Launcher, NX2 BreRun…), startet es.

- NUP-Pakete gibt es nur für die Switch 2: Eine erste Switch zeigt weder sie noch ihre Einstellungen an. Ein Spiel, das der Server als NUP und als installierbares Paket anbietet, erscheint nur einmal, als installierbares.
- **Switch-Spiele auf der Switch 2**: Die Konsole kann sie nicht installieren, Pulka legt ein NSP, NSZ, XCI oder XCZ ohne weitere Anforderungen im selben Ordner ab. Liest kein Launcher auf der Karte ein **NSZ oder XCZ**, bietet Pulka vor dem Herunterladen an, es in NSP oder XCI **umzuwandeln** oder unverändert zu laden. Beim Umwandeln wird jeder Inhalt über seine SHA-256 geprüft, kein Schlüssel verlangt und keine Signatur geändert; danach wird die geladene Datei gelöscht. Die Karte braucht Platz für beide Dateien zugleich.
- Die Datei wird als `/Games/<Spiel> [<id>][v<Version>].nup.part` geschrieben und erst umbenannt, wenn ihr SHA-256 dem des Servers entspricht: ein abgebrochener Download hinterlässt nichts, was ein Launcher für ein vollständiges Spiel hält, und läuft dort weiter, wo er stand.
- Eine FAT32-Karte fasst keine Datei ab 4 GiB. **Große NUP-Pakete in Teile aufteilen** steht standardmäßig auf **Automatisch**: Pulka fragt die Karte einmal ab (es setzt kurz eine temporäre Datei auf 4 GiB und löscht sie wieder) und schreibt ein größeres Paket auf einer FAT32-Karte in Teilen `….nup.001`, `….nup.002`…, auf einer exFAT-Karte als eine Datei. Lässt sich die Karte nicht bestimmen (weniger als etwa 4 GiB frei), werden Teile verwendet. Mit **Immer in Teilen** oder **Nie (eine Datei)** erzwingen Sie die Wahl.
- **Öffnen in …** (auf der Seite eines abgelegten Spiels, wenn Pulka aus dem Homebrew-Menü gestartet wurde) listet die auf der Karte gefundenen Launcher auf (`/switch/seedswap.nro`, `/switch/kgi/kgi.nro`, `/switch/nx2-flow/nx2-flow.nro`, `/switch/n-launcher/n-launcher.nro`, `/switch/nx2-brerun/nx2-brerun.nro`), schließt Pulka und startet den, den Sie wählen. Es werden nur die Launcher aufgelistet, die die Dateien des Spiels lesen. NX2 BreRun durchsucht `/Games/` und `/nx2-flow/games/` und hat keine Einstellung für einen anderen Ordner. nx2-flow und N Launcher lesen jeweils einen Ordner: Ist das nicht der Ablageordner, bietet Pulka an, ihn einzustellen (die Zeile `games=` in `/nx2-flow/menu.cfg` oder `/switch/n-launcher/menu.cfg`). Der Launcher listet dann die Spiele seines bisherigen Ordners nicht mehr. Pulka verschiebt und löscht keine Datei, und ein von nx2-flow vorbereitetes Spiel startet nicht mehr, wenn Sie seine Datei verschieben. Die anderen Zeilen bleiben, eine Kopie wird einmal als `menu.cfg.pulka.bak` aufbewahrt (zum Zurücksetzen über `menu.cfg` kopieren), und eine Datei, die Pulka nicht vollständig versteht, bleibt unverändert: Pulka nennt dann den Ordner, den Sie im Launcher wählen müssen. Bei SeedSwap bietet Pulka an, den Ablageordner zu `dump_dirs` in `config/seedswap/config.ini` hinzuzufügen, wenn SeedSwap ihn nicht liest: Die anderen Zeilen bleiben, wie sie sind, eine Kopie wird als `config.ini.pulka.bak` aufbewahrt, und nichts wird geschrieben, wenn die Datei größer ist als die 4.096 Bytes, die SeedSwap liest. SeedSwap liest `.nup`-Dateien direkt in einem Ordner, keine Teile (`.nup.001`) oder Unterordner. Der Eintrag erscheint nur, wenn einer dieser Launcher auf der Karte ist. Ein anderer Ordner für die Pakete lässt sich unter *Optionen › Downloads › Ordner für NUP-Pakete › Anderer Ordner…* eingeben. **KaiHEN Game Installer** (`/switch/kgi/kgi.nro`), ein Fork von SeedSwap, liest dieselben Formate; dafür trägt Pulka den Ablageordner auf dieselbe Weise in `dump_dirs` in `config/kgi/config.ini` ein.
- Eine neuere Version desselben Spiels ersetzt die älteren Dateien erst, wenn sie vollständig und geprüft ist. **Aus Games entfernen** (auf der Seite des Spiels) löscht die Dateien, nie die Spielstände des Launchers.
- Die Liste des Abgelegten ist `sd:/config/boreale/pulka/placed.json`. Nichts wird installiert: das Spiel steht nicht in der Liste der Konsole.

## Speicherkopien

*Einstellungen › Downloads › Speicherkopien* bewahrt die Spielstände deiner Spiele auf der SD-Karte auf, in `sd:/config/boreale/pulka/saves/<title id>/`. **Alle Spielstände jetzt kopieren** kopiert den Spielstand jedes Spiels für jeden Benutzer der Konsole; mit **Spielstände beim Start von Pulka kopieren** (anfangs aus) geschieht das bei jedem Start, und das Kopieren vor einem Update (an) deckt das Spiel ab, das gerade aktualisiert wird. Ein unveränderter Spielstand wird nicht erneut kopiert, die letzten 10 Kopien jedes Benutzers bleiben, und `history.json` daneben nennt Zeitpunkt, Benutzer, Spielversion und einen Fingerabdruck des Inhalts. **Kopien auf der SD-Karte** listet sie nach Spiel mit ihrem Platzbedarf; von dort oder aus dem Menü des Spiels lässt sich eine Kopie zurückspielen. Beim Kopieren werden die Spielstände nur gelesen; vom Spiel selbst heruntergeladene Daten (BCAT) bleiben bei der Gesamtkopie außen vor.

**Eine Kopie zurückspielen.** Der vorhandene Spielstand wird zuerst auf die Karte kopiert und diese Kopie zurückgelesen; erst dann wird er ersetzt, und auch das Geschriebene wird zurückgelesen. Braucht die Kopie mehr Platz, wird der Spielstand vorher vergrößert. Fällt der Strom aus oder bricht Pulka mittendrin ab, sagt Pulka es beim nächsten Öffnen und bietet an, den Spielstand von vorher zurückzuspielen oder alles so zu lassen. Ohne deine Wahl wird nichts geschrieben.

### Von JKSV oder Checkpoint kommen

**Kopien von JKSV und Checkpoint übernehmen** fügt die Kopien, die diese Apps auf der SD-Karte hinterlassen haben, zu den Kopien jedes Spiels hinzu, wo **Gesicherte Kopie wiederherstellen** sie mit dem Namen der App findet. Ihre Dateien werden nur gelesen: nichts davon wird geändert oder gelöscht, und kein Spielstand wird geschrieben. Spiel und Profil stammen aus dem, was die App geschrieben hat: die Notiz von JKSV in der Kopie, sonst der Ordnername und eine Kopie, die wie bei JKSV benannt ist; bei Checkpoint die Titel-ID des Ordners und der Spitzname nach dem Datum. Eine Kopie, deren Spiel oder Profil nicht feststeht, die unlesbar ist oder keine Datei enthält, wird ausgelassen und genannt. Ein zweiter Lauf fügt nichts hinzu, was schon da ist, und diese Kopien zählen nicht zu den 10 und werden nicht gelöscht.

### An einen Server senden

**An einen Server senden** (anfangs aus) schickt die Kopien an einen deiner Server, damit sie nicht nur auf der SD-Karte liegen. Pulka fragt vorher und nennt den Server. Sie werden auf der Konsole mit einem Schlüssel aus deiner **Wiederherstellungsphrase** verschlüsselt, derselben wie für die [verschlüsselten Sicherungen von Pulka](servers.md): Der Server kann sie nicht lesen, sieht aber Spiel, Datum, Größe und den Namen der Konsole. Danach geht nach jedem Kopieren die neueste Kopie jedes Spiels und Benutzers hinaus, die der Server noch nicht hat, und die Spielstände werden bei jedem Öffnen von Pulka kopiert. Ein unterbrochenes Senden macht dort weiter, wo es war. **Jetzt synchronisieren** kopiert und sendet sofort; **Wiederherstellungsphrase** zeigt die Wörter erneut. Nötig sind ein Server, der verschlüsselte Spielstände annimmt, und das Recht auf Spielstände für dein Konto. Ein volles Konto löscht nichts: Pulka sagt es, und du löschst alte Spielstände auf der Webseite des Servers. In einen Spielstand der Konsole wird nie geschrieben. Unter den Spielständen eines Spiels auf dem Server sind so gesendete als **Verschlüsselt** markiert und lassen sich dort nur löschen.

## Einstellungen

Unter der Warteschlange und in [`config.json`](../config.md):

- Die Konsole geht während Downloads nie von selbst in den Ruhemodus (nichts einzustellen). *Optionen › Controller und Standby › Konsole wach halten* hält sie wach, solange Pulka läuft. Mit *Controller-Licht* pulsiert die HOME-Leuchte eines rechten Joy-Con oder Pro Controllers während eines Downloads und blinkt bei einem Fehler, bis Sie diesen Bildschirm öffnen; mit *Haptisches Feedback* vibriert der Controller, wenn ein Download fertig ist oder scheitert.
- **Homebrews im Netzwerk teilen** (standardmäßig aus): siehe [Server › Homebrew](servers.md#homebrew).
- **Verbindungen pro Download**, 1 bis 8 (standardmäßig 4): wie viele Stücke eines Pakets (je 2 bis 8 MB, je nach tatsächlicher Geschwindigkeit und freiem Speicher Ihrer Konsole) gleichzeitig vom Bibliotheksserver geholt werden. Sie werden der Reihe nach installiert, sobald sie ankommen, und ein abgebrochenes Stück geht dort weiter, wo es stehen blieb. Kommt das Netzwerk oder der Server nicht mit, öffnet Pulka weniger Verbindungen und kehrt danach zu Ihrer Einstellung zurück. Aus dem Album gestartet, öffnet es höchstens zwei. Eine Installation über eine URL und der Download eines NUP-Pakets öffnen ebenso viele und laufen über eine einzige weiter, wenn eine Anfrage fehlschlägt.
- **Im Voraus laden**: Während ein Paket installiert wird, werden das nächste oder die nächsten zwei auf die SD-Karte geholt, wenn sie Platz für sie und ihre Installation hat; ihre Installation startet dann aus der Datei. Jedes braucht bis zu seiner Installation seine Größe doppelt auf der SD-Karte (standardmäßig aus).
- **Ich habe einen Launcher für NUP-Pakete** (standardmäßig aus) und **Große NUP-Pakete in Teile aufteilen** (standardmäßig Automatisch): siehe *NUP-Pakete* oben.

## Vor der ersten Installation

So installierte Spiele brauchen sys-patch oder Sigpatches, um zu starten. Findet Pulka auf der Konsole keines von beiden, sagt es das vor der Installation und fragt, ob es weitermachen soll.

Zurück zum [README](../../README.md).
