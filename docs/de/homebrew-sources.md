<!-- translated from docs/homebrew-sources.md, sha256 4d01820edb50 -->
# Homebrew-Quellen

Eine Quelle ist eine Liste von Homebrew, die jemand auf einer Website veröffentlicht. Pulka liest [Bivouac](https://bivouac.boreale.dev/) vom ersten Start an: den Index des Boréale-Projekts, der jede gelistete Datei öffnet und sagt, was er darin gefunden hat. Sie können weitere Quellen im selben Format hinzufügen. Ein Bibliotheksserver ist dafür nicht nötig.

## Wo sie erscheinen

Wählen Sie im **Katalog** und in der **Bibliothek** **Homebrew**. Homebrew Ihrer Server und Ihrer Quellen steht nebeneinander; die erste Schaltfläche behält nur eine davon, die nächste eine Kategorie. Der Name der Quelle steht bei jedem Homebrew, das nicht von Bivouac kommt. Dasselbe Homebrew in zwei Quellen hat zwei Einträge: Es sind zwei Dateien.

Sortiert wird nach der Note, die beste zuerst. Die anderen Reihenfolgen stehen unter **Sortieren und filtern**.

## Vor dem Installieren

Ein Homebrew kann auf der Konsole alles tun. Seine Seite gibt ihm eine **Note von eins bis fünf**, nach Fakten, die seine Quelle geprüft hat, und sagt in einer Zeile, was man vor der Installation wissen sollte: Öffnen Sie die Zeile für den Rest.

| Was dort steht | Was es bedeutet |
|---|---|
| Greift ins System ein | Es wirkt auf den Start der Konsole, ihre Systemsoftware, ihre Hardware oder ihre Systemdateien. Das Zeichen ist für alle gleich: Es kommt von dem, was das Homebrew tut, nie von dem, was sein Autor zugibt. |
| Was sein Autor dokumentiert | Eine Information, mit dem Schutz davor. Sie nimmt dem Homebrew nichts: weder seine Note noch seinen Platz. |
| Noch nicht bewertet | Für eine Note fehlt eine Antwort. Das spricht nicht gegen das Homebrew. |
| Risiken nicht geprüft | Niemand hat nachgesehen. Das ist weder ein schlechtes Zeichen noch ein Versprechen. |
| Kein Risiko bekannt | Jemand hat gesucht und keines gefunden. Das ist kein Versprechen. |

Wenn ein Fehler die Konsole blockieren oder beschädigen kann, fragt Pulka einmal, durch Halten der Taste.

## Installieren und aktualisieren

Die Datei kommt von der Seite ihres Autors. Pulka vergleicht Größe und SHA-256 mit den Angaben der Quelle, bevor etwas geschrieben wird, und installiert nichts, wenn sie abweichen. Was ein Homebrew braucht, wird mit angeboten. Eine vorhandene Einstellungsdatei in `sd:/config/` wird nie überschrieben. Ein Pfad außerhalb von `sd:/switch/` und `sd:/config/` wird zuerst gezeigt. Eine Datei, die Pulka nicht öffnen kann (eine `.7z`), bleibt Ihnen überlassen: Ihre Seite öffnet sich als QR-Code.

- **Updates** kommen aus der Quelle, aus der das Homebrew installiert wurde, nie aus einer anderen. **Alle aktualisieren** nimmt die der Server und der Quellen.
- **Neustart**: Ein Homebrew, das mit der Konsole startet, läuft nach einem Neustart. Pulka sagt es.
- **Nicht mehr in seiner Quelle**: Es bleibt auf der SD-Karte und läuft weiter, ohne Updates.
- **Von Hand installiert**: Pulka erkennt genau die Datei einer Quelle und kann ihre **Updates verfolgen**. Stimmt nur der Name, fragt es, bevor es etwas ersetzt.
- **Nicht mehr gepflegt**: Die Seite zeigt oben den Ersatz, den bestbewerteten zuerst.

## Ihr Camp, zwischen Smartphone und Konsole

„Mein Camp“ ist die Liste der Homebrew, die Sie auf der Website von Bivouac behalten. Im Menü der Homebrew überträgt **Mein Bivouac-Camp** sie per QR-Code in beide Richtungen.

- **An das Smartphone senden**: Der Code enthält die hier installierte Homebrew, die Bivouac führt. Scannen Sie ihn, und Bivouac öffnet sie auf dem Smartphone. Ab etwa neunzig Homebrew enthält der Code nur die ersten, und der Bildschirm sagt es.
- **Vom Smartphone empfangen**: Scannen Sie den Code und bestätigen Sie auf dem Smartphone. Es muss im selben lokalen Netzwerk sein. Die Konsole zeigt dann, was angekommen ist, mit der Note jeder Homebrew. Nichts ist angehakt: Sie wählen, dann folgen dieselben Fragen wie bei jeder Installation.

Zum Empfangen lauscht Pulka im lokalen Netzwerk nur, solange dieser Bildschirm offen ist, höchstens fünf Minuten, für ein einziges Camp und mit einem jedes Mal zufälligen Code. Es übernimmt daraus nur eine Liste von Namen. Diese Verbindung ist nicht verschlüsselt: Jemand im selben Netzwerk könnte diese Namen lesen.

## Eine Quelle hinzufügen

*Verbindungen › Homebrew-Quellen › Quelle hinzufügen* nimmt eine `https://`-Adresse. Pulka liest sie und zeigt Namen und Website, bevor Sie zustimmen. Bivouac prüft nichts an anderen Quellen: Fügen Sie nur die von Menschen hinzu, denen Sie vertrauen.

Jede Quelle lässt sich ausschalten, neu lesen oder entfernen; Bivouac nur ausschalten. Pulka liest eine Quelle höchstens einmal am Tag und behält die letzte Kopie, falls sie nicht antwortet. Meldet eine Quelle, dass sie umgezogen ist, fragt Pulka, bevor es folgt. Die Liste steht in `sd:/config/boreale/pulka/sources.json`.

## Eine Quelle veröffentlichen

Eine Quelle besteht aus einigen JSON-Dateien auf einer beliebigen Website: [Das Format](https://github.com/boreale-labs/Bivouac/blob/main/docs/source.md) ist offen. Pulka listet nichts, was der Piraterie dient, und installiert sich nie selbst aus einer Quelle.
