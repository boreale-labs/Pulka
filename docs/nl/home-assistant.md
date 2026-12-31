<!-- translated from docs/home-assistant.md, sha256 c6782d365af5 -->
# Home Assistant en de Boréale-agent

Pulka kan [Home Assistant](https://www.home-assistant.io/) laten weten wat het doet: de resterende downloads, de lopende download, de vrije ruimte op de SD-kaart. Het doet dat via de **Boréale-agent**, een klein programma dat op de achtergrond op de console draait en één verbinding met je MQTT-broker onderhoudt voor elke Boréale-homebrew (vandaag PlayGuard en Pulka). Elke homebrew voegt er zijn eigen informatie en opdrachten aan toe; de agent publiceert zelf die van de console.

Je hebt een MQTT-broker nodig (de Mosquitto-app van Home Assistant volstaat), de [Boréale-integratie](https://github.com/boreale-labs/boreale-ha) in Home Assistant, en Atmosphère op de console (de agent is een sysmodule).

## Wat er in Home Assistant verschijnt

- **Alleen van de agent**, zonder dat er een homebrew open is: de hardware, de voeding, het netwerk en de opslag van de console, of hij online is en wanneer hij voor het laatst is gezien, en de meldingen van de Boréale-homebrews.
- **Met Pulka**: *Pulka downloads left*, *Pulka download progress*, *Pulka last installed*, *Pulka SD card free space*, *Pulka downloading* en *Pulka download problem*, en de knoppen *Pause Pulka downloads* en *Resume Pulka downloads*. Ze verschijnen terwijl Pulka open is en worden niet beschikbaar als het sluit. De knoppen pauzeren de wachtrij en hervatten haar. Het spel dat wordt gedownload en de reden van de laatste mislukking gaan mee, zodat de integratie ze kan tonen. Een afgebroken download die Pulka zelf opnieuw probeert, telt als resterend en niet als mislukt, tot Pulka het opgeeft.
- **Met PlayGuard**: het ouderlijk toezicht, de speeltijd, de games en de opdrachten vanuit Home Assistant, zoals zijn eigen documentatie zegt.

## Instellen vanuit Pulka

1. **Verbindingen › Home Assistant › Verbinding met de broker**: zet *Verbinden met de broker* aan en geef het adres en de poort van de broker op, *Beveiligde verbinding (TLS)* als hij die gebruikt, en de gebruiker en het wachtwoord die hij verwacht. Deze instellingen worden gedeeld: PlayGuard en de agent lezen hetzelfde bestand (`sd:/config/boreale/link.conf`), dus je stelt ze één keer in.
2. **Verbindingen › Onderdelen**, dan nogmaals **Boréale-agent**: kies **Installeren**. Pulka draagt een kopie van de agent mee, zet hem op de SD-kaart, start hem en controleert of hij antwoordt; als de nieuwe niet antwoordt, wordt de vorige teruggezet. **Starten met de console** houdt hem draaiend na een herstart.
3. Voeg in Home Assistant de Boréale-integratie toe: die vindt de console zelf op de broker.

Dezelfde pagina biedt later **Bijwerken** aan als er een nieuwere agent uit is, **Nu stoppen** of **Nu starten**, **Terug naar de vorige versie** en **Verwijderen**. Stoppen of bijwerken laat de agent de broker netjes verlaten, zodat Home Assistant de console offline ziet gaan in plaats van op een time-out te wachten.

## Welke versie van de agent

De agent heeft eigen versienummers, los van die van Pulka. **Nu controleren** en **Elke dag controleren**, op het scherm ervoor, vragen GitHub naar zijn releases; er wordt niets zonder jou geïnstalleerd. Pulka biedt alleen een agent aan waarmee het kan praten. **Versies en compatibiliteit** toont de laatste en zegt wanneer Pulka eerst moet worden bijgewerkt.

De agent die bij een ontwikkelbuild van Pulka hoort, kan van een commit komen en niet van een release: hij wordt dan getoond als `main` met die commit. Hij wordt niet vanzelf bijgewerkt; als er een nieuwere release uit is, installeert **Terug naar de releases** die.

## De status van Pulka publiceren

*Verbindingen › Home Assistant › De status van Pulka publiceren (Boréale-agent)* bepaalt of Pulka helemaal met de agent praat. Uit blijft het stil: geen downloads, geen vrije ruimte, geen knop, en zijn entiteiten worden niet beschikbaar. De agent en de andere homebrews blijven ongemoeid.

## Goed om te weten

- Wat de agent en Pulka publiceren, gaat alleen naar *jouw* broker.
- Het wachtwoord van de broker staat in `link.conf` op de SD-kaart. Pulka verzegelt het voor deze console zodra elke homebrew die op de kaart staat ingeschreven en de agent het kunnen openen (voorlopig nooit op een Switch 2); tot dan blijft het leesbare tekst. Een homebrew van een andere maker die het bestand zelf leest, krijgt een verzegeld wachtwoord niet meer. Gebruik een gebruiker die alleen de topics van deze console bereikt, en TLS als de broker dat toestaat.
- Ook een MQTT-broker zonder TLS vraagt je toestemming: het wachtwoord gaat onversleuteld over de lijn en wie het leest, kan opdrachten sturen. Staat de broker op internet, dan bevestig je elke opdracht op de console. Daarvoor moet de agent bijgewerkt zijn; Pulka meldt het als hij te oud is.
- De agent wordt geïnstalleerd door Pulka of door PlayGuard, wie je het eerst gebruikt; beide beheren dezelfde.
