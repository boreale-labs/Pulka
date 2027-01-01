<!-- translated from docs/downloads.md, sha256 e237f62e0449 -->
# Downloads

De pagina van een game in de *Catalogus* voegt zijn pakketten toe aan de **Downloads**: zijn basisgame, zijn updates en zijn extra content, elk een pakket. Ze worden na elkaar geïnstalleerd. Elk pakket wordt geïnstalleerd terwijl het binnenkomt, van de server gelezen via ondertekende bereiken (de `Range`-verzoeken van de Lantern-client): er wordt niets eerst naar de SD-kaart geschreven, dus het kost geen ruimte buiten zijn installatie. Een vooraf opgehaald pakket (zie hieronder) wordt gelezen uit zijn bestand op de SD-kaart, dat de client tijdens het schrijven aan de grootte en de SHA-256 van de server heeft getoetst, en dat wordt verwijderd zodra het pakket is geïnstalleerd.

## De wachtrij

Elke game toont zijn pakketten, met hun voortgang, hun snelheid en de resterende tijd; de **Downloads** in de zijbalk tonen hoeveel er nog zijn en waar ze staan, vanuit elk tabblad.

- Ⓐ op een game of een pakket: **Pauzeren** of **Hervatten**, **Opnieuw proberen**, of **Verwijderen** (wat er tot dan toe is geïnstalleerd, wordt gewist).
- De eigen acties van de wachtrij: **Alles pauzeren**, **Alles hervatten**, **Geïnstalleerde wissen**.
- Een pakket dat al op de console staat, wordt niet opnieuw geïnstalleerd.

De wachtrij wordt op de SD-kaart bewaard (`sd:/config/boreale/pulka/queue.json`). Een afgebroken download (Pulka gesloten, de console uitgezet) wordt bij de volgende start gepauzeerd, en zijn installatie gaat door vanaf waar hij stopte zodra hij wordt hervat.

## Wanneer een download stopt

Een verloren verbinding of een server die even niet kan antwoorden: Pulka probeert het zelf drie keer opnieuw, vanaf waar het stopte, en dan zegt het pakket waarom het is mislukt en wat je kunt doen:

| Zegt | Wat te doen |
|---|---|
| verbinding verbroken, server niet beschikbaar | **Opnieuw proberen** zodra de server terug is. Een server met twee adressen: **Het andere adres van de server gebruiken**. |
| toegang geweigerd | De gebruikersnaam of het wachtwoord: **Server bewerken**. |
| niet meer op de server | Het pakket is hernoemd of verplaatst: **Zoeken in de catalogus** vindt het weer. |
| sleutel van de server niet vertrouwd | De server toont een andere sleutel: vergeet de oude in zijn profiel en vertrouw hem dan opnieuw. Zie [Certificaten](servers.md#certificaten). |
| niet genoeg vrije ruimte | Maak ruimte vrij op de SD-kaart en kies dan **Opnieuw proberen**. |
| beschadigd pakket | Een inhoud van het pakket is niet wat hij zou moeten zijn: het bestand op de server kan beschadigd zijn. |

Een inhoud die niet door Nintendo is ondertekend, stopt zijn pakket: hij kan zijn veranderd of beschadigd. **Toch installeren** gaat door, op eigen risico.

## Installeren vanaf een URL

*Hulp en info › Ontwikkelaar › Installeren vanaf een URL* installeert een pakket vanaf een HTTPS-adres op de achtergrond: geen dialoogvenster blokkeert het scherm, de pil in de kop toont *naam installeren · 34 %* bij de samenvatting van de downloads, en een melding zegt wanneer het klaar is of mislukt. Kies hetzelfde item opnieuw om het te annuleren (er blijft niets van over op de console). Eén installatie tegelijk: de wachtrij van de downloads wacht erop, en het wordt geweigerd terwijl een download wordt geïnstalleerd.

## Switch 2 Editions

Een **Switch 2 Edition** is de Switch 2-versie van een spel voor de eerste Switch. Een server zet die onder dat spel, niet als een ander spel: de Catalogus toont één hoes, en de pagina van het spel heeft een regel voor het **Basisgame** en een voor de **Switch 2 Edition**.

- **Op een Switch 2** kies je op de pagina van het spel welke je installeert. *Alles installeren* neemt de Switch 2 Edition als de server die heeft; de regel *Basisgame* installeert in plaats daarvan het spel voor de eerste Switch.
- **Op een eerste Switch** wordt de editie nooit aangeboden: de console kan die niet starten. Een eerste Switch toont niet wat alleen voor de Switch 2 is gemaakt: Switch 2 Editions en Switch 2-spellen, hun updates en extra content, NUP-pakketten en homebrew die alleen voor de Switch 2 wordt aangeboden. Wat niet te herkennen is, blijft zichtbaar.
- Na de installatie toont de Bibliotheek *Switch 2 Edition* naast de versie van het spel. De updates en extra inhoud van het spel staan er zoals voorheen.

## NUP-pakketten

Een server kan een spel aanbieden als **NUP**-pakket, het formaat dat de launchers van de Switch 2 lezen. Pulka installeert er nooit een: het **downloadt het naar de map `/Games/` van de SD-kaart**, en de launcher die je hebt geïnstalleerd (N Launcher, NX2 BreRun…) start het.

- NUP-pakketten zijn alleen voor de Switch 2: een eerste Switch toont ze niet, en hun instellingen ook niet. Een spel dat de server zowel als NUP als als installeerbaar pakket aanbiedt, staat er één keer, als installeerbaar.
- **Switch-games op een Switch 2**: de console kan ze niet installeren, dus Pulka plaatst een NSP, NSZ, XCI of XCZ zonder extra vereisten in dezelfde map. Leest geen launcher op de kaart een **NSZ of XCZ**, dan biedt Pulka vóór het downloaden aan om het naar NSP of XCI **om te zetten** of ongewijzigd te downloaden. Bij het omzetten wordt elke inhoud met zijn SHA-256 gecontroleerd, er wordt geen sleutel gevraagd en geen handtekening gewijzigd; daarna wordt het gedownloade bestand gewist. De kaart heeft ruimte voor beide tegelijk nodig.
- Het bestand wordt geschreven als `/Games/<spel> [<id>][v<versie>].nup.part` en pas hernoemd als de SHA-256 overeenkomt met die van de server: een onderbroken download laat niets achter wat een launcher voor een compleet spel aanziet en gaat verder waar hij bleef.
- Een FAT32-kaart bevat geen bestanden van 4 GiB of meer. **Grote NUP-pakketten in delen splitsen** staat standaard op **Automatisch**: Pulka vraagt de kaart één keer (het zet kort een tijdelijk bestand op 4 GiB en verwijdert het weer) en schrijft een groter pakket op een FAT32-kaart in delen `….nup.001`, `….nup.002`…, op een exFAT-kaart als één bestand. Kan de kaart niet worden bepaald (minder dan ongeveer 4 GiB vrij), dan worden delen gebruikt. Kies **Altijd in delen** of **Nooit (één bestand)** om het af te dwingen.
- **Openen in…** (op de pagina van een geplaatst spel, als Pulka vanuit het homebrewmenu is gestart) toont de launchers die op de kaart zijn gevonden (`/switch/seedswap.nro`, `/switch/kgi/kgi.nro`, `/switch/nx2-flow/nx2-flow.nro`, `/switch/n-launcher/n-launcher.nro`, `/switch/nx2-brerun/nx2-brerun.nro`), sluit Pulka en start de launcher die je kiest. Alleen de launchers die de bestanden van het spel lezen worden getoond. NX2 BreRun doorzoekt `/Games/` en `/nx2-flow/games/` en heeft geen instelling voor een andere map. nx2-flow en N Launcher lezen elk één map: als dat niet de map met de bestanden is, biedt Pulka aan die in te stellen (de regel `games=` in `/nx2-flow/menu.cfg` of `/switch/n-launcher/menu.cfg`). De launcher toont de spellen van zijn vorige map dan niet meer. Pulka verplaatst en wist geen bestanden, en een door nx2-flow voorbereid spel start niet meer als je het bestand verplaatst. De andere regels blijven, een kopie wordt eenmalig bewaard als `menu.cfg.pulka.bak` (zet die terug over `menu.cfg` om het ongedaan te maken), en een bestand dat Pulka niet volledig begrijpt blijft zoals het is: Pulka zegt dan welke map je in de launcher moet kiezen. Voor SeedSwap biedt Pulka aan de map met de bestanden toe te voegen aan `dump_dirs` in `config/seedswap/config.ini` als SeedSwap die niet leest: de andere regels blijven zoals ze zijn, een kopie wordt bewaard als `config.ini.pulka.bak`, en er wordt niets geschreven als het bestand groter is dan de 4.096 bytes die SeedSwap leest. SeedSwap leest `.nup`-bestanden direct in een map, geen delen (`.nup.001`) of submappen. Het item verschijnt alleen als een van deze launchers op de kaart staat. Een andere map voor de pakketten kun je typen bij *Voorkeuren › Downloads › Map voor NUP-pakketten › Andere map…*. **KaiHEN Game Installer** (`/switch/kgi/kgi.nro`), een fork van SeedSwap, leest dezelfde formaten; daarvoor voegt Pulka de doelmap op dezelfde manier toe aan `dump_dirs` in `config/kgi/config.ini`.
- Een nieuwere versie van hetzelfde spel vervangt de oudere bestanden pas als ze compleet en gecontroleerd is. **Uit Games verwijderen** (op de pagina van het spel) verwijdert de bestanden, nooit de saves van de launcher.
- De lijst van wat is geplaatst is `sd:/config/boreale/pulka/placed.json`. Er wordt niets geïnstalleerd: het spel staat niet in de lijst van de console.

## Kopieën van opslaggegevens

*Voorkeuren › Downloads › Kopieën van opslaggegevens* bewaart de opslaggegevens van je games op de SD-kaart, in `sd:/config/boreale/pulka/saves/<title id>/`. **Alle opslaggegevens nu kopiëren** kopieert die van elke game, voor elke gebruiker van de console; met **Opslaggegevens kopiëren bij het openen van Pulka** (standaard uit) gebeurt dat bij elke start, en kopiëren vóór een update (aan) dekt de game die bijgewerkt gaat worden. Onveranderde opslaggegevens worden niet opnieuw gekopieerd, de laatste 10 kopieën van elke gebruiker blijven bewaard, en `history.json` ernaast zegt wanneer elke kopie is gemaakt, van wie ze is, de gameversie en een vingerafdruk van de inhoud. **Kopieën op de SD-kaart** toont ze per game met de ruimte die ze innemen; van daaruit of uit het menu van de game zet je een kopie terug. Kopiëren leest de opslaggegevens alleen; wat een game zelf downloadt (BCAT) blijft buiten de kopie van alles.

**Een kopie terugzetten.** De huidige save wordt eerst naar de kaart gekopieerd en die kopie teruggelezen; pas dan wordt hij vervangen, en ook het geschrevene wordt teruggelezen. Heeft de kopie meer ruimte nodig, dan wordt de save eerst vergroot. Valt de stroom uit of stopt Pulka halverwege, dan zegt Pulka dat bij de volgende start en biedt het aan de save van daarvoor terug te zetten of alles zo te laten. Er wordt niets geschreven voordat je kiest.

### Van JKSV of Checkpoint komen

**Kopieën van JKSV en Checkpoint overnemen** voegt de kopieën die deze apps op de SD-kaart achterlieten toe aan de kopieën van elk spel, waar **Een bewaarde kopie terugzetten** ze vindt, met de naam van de app. Hun bestanden worden alleen gelezen: er wordt niets aan veranderd of verwijderd, en er wordt geen opslag geschreven. Spel en profiel komen uit wat de app schreef: de notitie van JKSV in de kopie, anders de mapnaam en een kopie die heet zoals JKSV haar noemt; bij Checkpoint de titel-ID van de map en de bijnaam na de datum. Een kopie waarvan spel of profiel niet vaststaat, die onleesbaar is of geen bestand bevat, wordt overgeslagen en genoemd. Een tweede keer voegt niets toe wat er al is, en deze kopieën tellen niet mee bij de 10 en worden niet verwijderd.

### Naar een server sturen

**Naar een server sturen** (standaard uit) stuurt de kopieën naar een van je servers, zodat ze niet alleen op de SD-kaart staan. Pulka vraagt het eerst en noemt de server. Ze worden op de console versleuteld met een sleutel uit je **herstelzin**, dezelfde als voor de [versleutelde back-ups van Pulka](servers.md): de server kan ze niet lezen, maar ziet het spel, de datum, de grootte en de naam van de console. Daarna vertrekt na elke kopie de nieuwste kopie van elk spel en elke gebruiker die de server nog niet heeft, en worden de saves gekopieerd telkens als Pulka opent. Een onderbroken verzending gaat verder waar ze was. **Nu synchroniseren** kopieert en verstuurt meteen; **Herstelzin** toont de woorden opnieuw. Je hebt een server nodig die versleutelde saves aanneemt en het recht op saves voor je account. Een vol account wist niets: Pulka meldt het, en jij verwijdert oude saves op de webpagina van de server. In een save van de console wordt nooit geschreven. Bij de saves van een spel op de server zijn zo verstuurde saves als **Versleuteld** gemerkt en kun je ze daar alleen verwijderen.

## Instellingen

Onder de wachtrij, en in [`config.json`](../config.md):

- De console gaat tijdens downloads nooit uit zichzelf in de slaapstand (niets in te stellen). *Voorkeuren › Controllers en slaapstand › Console wakker houden* houdt hem wakker zolang Pulka draait. Met *Voorkeuren › Controllers en slaapstand › Controllerlampje* pulseert het HOME-lampje van een rechter Joy-Con of Pro Controller tijdens een download en knippert het bij een mislukte download, tot je dit scherm opent; met *Haptische feedback* trilt de controller als een download klaar is of mislukt.
- **Homebrews delen met het netwerk** (standaard uit): zie [Servers › Homebrew](servers.md#homebrew).
- **Verbindingen per download**, 1 tot 8 (standaard 4): hoeveel stukken van een pakket (van elk 2 tot 8 MB, naar de werkelijke snelheid en het vrije geheugen van de console) tegelijk bij een bibliotheekserver worden opgehaald. Ze worden op volgorde geïnstalleerd, zodra ze binnenkomen, en een afgebroken stuk gaat verder waar het stopte. Als het netwerk of de server het niet bijhoudt, opent Pulka minder verbindingen en keert daarna terug naar je instelling. Gestart vanuit het album opent het er hoogstens twee. Een installatie vanaf een URL en de download van een NUP-pakket openen er evenveel en gaan met één verder als een aanvraag mislukt.
- **Vooraf downloaden**: terwijl een pakket wordt geïnstalleerd, worden het volgende of de twee volgende naar de SD-kaart opgehaald, als er ruimte is voor ze en hun installatie; hun installatie start dan vanuit het bestand. Elk neemt zijn grootte tweemaal in op de SD-kaart tot het is geïnstalleerd (standaard uit).
- **Ik heb een launcher voor NUP-pakketten** (standaard uit) en **Grote NUP-pakketten in delen splitsen** (standaard Automatisch): zie *NUP-pakketten* hierboven.

## Vóór de eerste installatie

Games die zo worden geïnstalleerd, hebben sys-patch of sigpatches nodig om te starten. Als Pulka geen van beide op de console vindt, zegt het dat voordat het installeert en vraagt het of je door wilt gaan.

Terug naar de [README](../../README.md).
