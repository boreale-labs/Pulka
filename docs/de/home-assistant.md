<!-- translated from docs/home-assistant.md, sha256 c6782d365af5 -->
# Home Assistant und der Boréale-Agent

Pulka kann [Home Assistant](https://www.home-assistant.io/) sagen, was es gerade tut: die verbleibenden Downloads, den laufenden, den freien Platz der SD-Karte. Es tut das über den **Boréale-Agent**, ein kleines Programm, das im Hintergrund der Konsole läuft und für alle Boréale-Homebrews eine Verbindung zu Ihrem MQTT-Broker hält (heute PlayGuard und Pulka). Jedes Homebrew steuert seine eigenen Informationen und Befehle bei; der Agent veröffentlicht die der Konsole selbst von allein.

Sie brauchen einen MQTT-Broker (die Mosquitto-App von Home Assistant genügt), die [Boréale-Integration](https://github.com/boreale-labs/boreale-ha) in Home Assistant und Atmosphère auf der Konsole (der Agent ist ein Sysmodul).

## Was in Home Assistant erscheint

- **Vom Agenten allein**, ohne ein geöffnetes Homebrew: die Hardware, der Strom, das Netzwerk und der Speicher der Konsole, ob sie online ist und wann sie zuletzt gesehen wurde, und die Benachrichtigungen der Boréale-Homebrews.
- **Mit Pulka**: *Pulka downloads left*, *Pulka download progress*, *Pulka last installed*, *Pulka SD card free space*, *Pulka downloading* und *Pulka download problem* sowie die Schaltflächen *Pause Pulka downloads* und *Resume Pulka downloads*. Sie erscheinen, solange Pulka geöffnet ist, und werden nicht verfügbar, wenn es sich schließt. Die Schaltflächen pausieren die Warteschlange und setzen sie fort. Das Spiel, das gerade heruntergeladen wird, und der Grund des letzten Fehlschlags werden mitgeschickt, damit die Integration sie anzeigen kann. Ein abgebrochener Download, den Pulka von selbst erneut versucht, zählt als ausstehend und nicht als fehlgeschlagen, bis Pulka aufgibt.
- **Mit PlayGuard**: der Jugendschutz, die Spielzeit, die Spiele und die Befehle von Home Assistant, wie seine eigene Dokumentation es sagt.

## Von Pulka aus einrichten

1. **Verbindungen › Home Assistant › Verbindung zum Broker**: Schalten Sie *Mit dem Broker verbinden* ein und geben Sie die Adresse und den Port des Brokers an, *Sichere Verbindung (TLS)*, wenn er eine nutzt, und den Benutzer und das Passwort, die er erwartet. Diese Einstellungen sind geteilt: PlayGuard und der Agent lesen dieselbe Datei (`sd:/config/boreale/link.conf`), sodass Sie sie nur einmal festlegen.
2. **Verbindungen › Komponenten**, dann noch einmal **Boréale-Agent**: Wählen Sie **Installieren**. Pulka bringt eine Kopie des Agenten mit, legt sie auf die SD-Karte, startet sie und prüft, dass sie antwortet; antwortet der neue nicht, wird der vorherige wieder eingesetzt. **Mit der Konsole starten** hält ihn nach einem Neustart am Laufen.
3. Fügen Sie in Home Assistant die Boréale-Integration hinzu: Sie findet die Konsole von allein auf dem Broker.

Dieselbe Seite bietet später **Aktualisieren** an, wenn ein neuerer Agent erschienen ist, **Jetzt anhalten** oder **Jetzt starten**, **Zurück zur vorherigen Version** und **Entfernen**. Beim Stoppen oder Aktualisieren verlässt der Agent den Broker sauber, sodass Home Assistant die Konsole offline gehen sieht, statt auf ein Timeout zu warten.

## Welche Version des Agenten

Der Agent hat eigene Versionsnummern, unabhängig von denen von Pulka. **Jetzt prüfen** und **Jeden Tag prüfen** auf dem Bildschirm davor fragen GitHub nach seinen Releases; ohne Sie wird nichts installiert. Pulka bietet nur einen Agenten an, mit dem es sprechen kann. **Versionen und Kompatibilität** zeigt die letzten und sagt, wann zuerst Pulka aktualisiert werden muss.

Der Agent, der mit einem Entwicklungs-Build von Pulka kommt, kann aus einem Commit statt aus einem Release stammen: Er wird dann als `main` mit diesem Commit angezeigt. Er wird nicht von selbst aktualisiert; sobald ein neueres Release erschienen ist, installiert **Zurück zu den Releases** es.

## Den Status von Pulka veröffentlichen

*Verbindungen › Home Assistant › Status von Pulka veröffentlichen (Boréale-Agent)* entscheidet, ob Pulka überhaupt mit dem Agenten spricht. Aus, bleibt es stumm: keine Downloads, kein freier Platz, keine Schaltfläche, und seine Entitäten werden nicht verfügbar. Der Agent und die anderen Homebrews sind nicht betroffen.

## Gut zu wissen

- Was der Agent und Pulka veröffentlichen, geht nur an *Ihren* Broker.
- Das Passwort des Brokers liegt in `link.conf` auf der SD-Karte. Pulka versiegelt es für diese Konsole, sobald jedes auf der Karte eingetragene Homebrew und der Agent es öffnen können (auf der Switch 2 vorerst nie); bis dahin bleibt es im Klartext. Ein Homebrew anderer Autoren, das die Datei selbst liest, erhält ein versiegeltes Passwort nicht mehr. Nehmen Sie einen Benutzer, der nur die Topics dieser Konsole erreicht, und TLS, wenn der Broker es erlaubt.
- Ein MQTT-Broker ohne TLS braucht ebenfalls Ihre Zustimmung: Sein Passwort wird unverschlüsselt gesendet, und wer es liest, kann Befehle senden. Liegt der Broker im Internet, wird jeder Befehl auf der Konsole bestätigt. Dafür muss der Agent aktuell sein; Pulka meldet, wenn er zu alt ist.
- Der Agent wird von Pulka oder von PlayGuard installiert, je nachdem, was Sie zuerst nutzen; beide verwalten denselben.
