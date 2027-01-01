<!-- translated from docs/downloads.md, sha256 5efd62b29916 -->
# Téléchargements

La fiche d'un jeu dans le *Catalogue* ajoute ses paquets aux **Téléchargements** : son jeu de base, ses mises à jour et ses contenus additionnels, chacun étant un paquet. Ils sont installés l'un après l'autre. Chaque paquet est installé à mesure qu'il arrive, lu sur le serveur par plages signées (les requêtes `Range` du client Lantern) : rien n'est écrit d'abord sur la carte SD, il ne prend donc pas de place en plus de son installation. Un paquet récupéré à l'avance (voir plus bas) est lu depuis son fichier sur la carte SD, que le client a vérifié d'après la taille et le SHA-256 du serveur à mesure qu'il s'écrivait, et qui est supprimé une fois le paquet installé.

## La file

Chaque jeu montre ses paquets, avec leur progression, leur vitesse et le temps restant ; les **Téléchargements** de la barre latérale indiquent combien il en reste et où ils en sont, depuis n'importe quel onglet.

- Ⓐ sur un jeu ou un paquet : le **Mettre en pause** ou le **Reprendre**, **Réessayer**, ou le **Retirer** (ce qu'il a déjà installé est supprimé).
- Les actions de la file : **Tout mettre en pause**, **Tout reprendre**, **Retirer les installés**.
- Un paquet déjà sur la console n'est pas réinstallé.

## Où passe le temps

Ⓐ sur un paquet en cours de téléchargement, ou téléchargé depuis l'ouverture de Pulka : **Où passe le temps** montre comment il s'est réparti entre :

- **Réception** : Pulka attend des octets. Le réseau et le serveur sont derrière, et la console ne peut pas distinguer l'un de l'autre.
- **Traitement** : la console déchiffre, décompresse et vérifie.
- **Écriture** sur la carte SD, ou dans la mémoire interne.

S'y ajoutent la connexion de la console, en Wi-Fi (avec la force du signal) ou par câble, et la vitesse moyenne. Le temps en pause, ou entre deux essais, n'est pas compté.

Au bout d'une minute et de 200 Mo, Pulka nomme ce qui ralentit le téléchargement quand cela prend au moins 70 % du temps ; sinon, rien ne ressort. Ce qu'il déduit est dit avec *sans doute* : le Wi-Fi quand son signal est faible, le serveur quand l'attente est surtout celle de ses réponses. Quand le serveur dit lui-même pourquoi ses octets arrivent lentement (il limite le débit, il envoie aussi à d'autres, il va d'abord chercher le fichier à un endroit plus lent), Pulka le répète et ne déduit rien. Pulka ne voit ni la bande du Wi-Fi, ni ce dont un adaptateur réseau est capable, ni le type de carte SD : il n'en dit donc rien. Tout cela reste sur la console, sauf si vous acceptez de partager la vitesse de vos téléchargements avec le serveur dont ils viennent ([Partage avec le serveur](servers.md#partage-avec-le-serveur)) ; le [journal](troubleshooting.md) a le détail de chaque téléchargement.

## Aller plus vite

Quand on peut y faire quelque chose, ou quand cela vient du serveur, une ligne le dit à côté du téléchargement en cours : Ⓐ dessus (en Horizon), ou **Où passe le temps** dans le menu du paquet, en dit plus.

| Ce que Pulka constate | Ce qu'il propose |
| --- | --- |
| Le serveur dit qu'il limite le débit | Rien à faire sur la console ; la fin de la limite, si le serveur la donne |
| Le serveur dit que d'autres téléchargent aussi, ou qu'il va chercher le fichier à un endroit plus lent | Plus tard, ou au prochain téléchargement |
| Wi-Fi, une barre ou aucune | Rapprocher la console de la box |
| Wi-Fi, sous sa vitesse habituelle | Ouvrir Pulka par-dessus un jeu plutôt que depuis l'album (4 connexions et non 2) ; sinon essayer le réseau 5 GHz de la box |
| Wi-Fi, à sa vitesse habituelle sur une Switch 1 (6 Mo/s et plus) | Un câble réseau, si vous en avez un |
| Câble, vers 11 Mo/s | L'adaptateur, le câble ou la box semble limité à 100 Mb/s |
| La console décompresse, et *Accélérer le CPU pendant l'installation* est désactivé | L'activer |
| Écriture sur la carte SD, sur une Switch 1 | Une carte ancienne ou usée en est souvent la cause ; une carte microSD Express n'y est pas plus rapide |

Pour le reste, Pulka dit ce qui ralentit le téléchargement et ne propose rien. Aucun message ne s'affiche par-dessus l'écran. **Masquer ces conseils**, dans le détail, retire la ligne ; *Préférences › Téléchargements › Conseils pour aller plus vite* la remet.

Un serveur peut aussi demander de revenir plus tard : Pulka attend le temps demandé, dix minutes au plus, dit combien il en reste, et reprend tout seul.

La file est gardée sur la carte SD (`sd:/config/boreale/pulka/queue.json`). Un téléchargement interrompu (Pulka fermé, la console éteinte) est en pause au démarrage suivant, et son installation reprend là où elle s'était arrêtée une fois relancée.

## Quand un téléchargement s'arrête

Une connexion perdue ou un serveur qui ne peut pas répondre pour le moment : Pulka réessaie de lui-même trois fois, depuis là où il s'était arrêté, puis le paquet dit pourquoi il a échoué et quoi faire :

| Message | Que faire |
|---|---|
| connexion perdue, serveur indisponible | **Réessayer** une fois le serveur revenu. Un serveur à deux adresses : **Utiliser l'autre adresse du serveur**. |
| accès refusé | Le nom d'utilisateur ou le mot de passe : **Modifier le serveur**. |
| plus sur le serveur | Le paquet a été renommé ou déplacé : **Le chercher dans le catalogue** le retrouve. |
| clé du serveur non reconnue | Le serveur montre une autre clé : oubliez l'ancienne dans son profil, puis approuvez-le à nouveau. Voir [Certificats](servers.md#certificats). |
| espace libre insuffisant | Libérez de la place sur la carte SD, puis **Réessayer**. |
| paquet endommagé | Un contenu du paquet n'est pas ce qu'il devrait être : le fichier sur le serveur est peut-être endommagé. |

Avec plusieurs serveurs, un autre qui a le même fichier prend d'abord le relais, à l'octet où le téléchargement s'est arrêté. Voir [Plusieurs serveurs](servers.md#plusieurs-serveurs).

Un serveur en maintenance n'est pas un échec : ses téléchargements attendent, disent jusqu'à quand, et reprennent d'eux-mêmes. Voir [Un serveur en maintenance](servers.md#un-serveur-en-maintenance).

Un serveur où beaucoup téléchargent à la fois non plus : le paquet attend son tour, dit son rang et l'attente approximative, et démarre tout seul. Voir [Quand un serveur est complet](servers.md#quand-un-serveur-est-complet).

Un contenu qui n'est pas signé par Nintendo arrête son paquet : il a peut-être été modifié ou endommagé. **Installer quand même** continue, à vos risques.

## Installer depuis une URL

*Aide et à propos › Développeur › Installer depuis une URL* installe un paquet depuis une adresse HTTPS en arrière-plan : aucune fenêtre ne bloque l'écran, la pastille de l'en-tête affiche *Installation de nom · 34 %* avec le résumé des téléchargements, et une notification dit quand c'est fini ou en échec. Rouvrir la même entrée l'annule (rien n'en reste sur la console). Une seule installation à la fois : la file de téléchargements l'attend, et l'entrée est refusée tant qu'un téléchargement s'installe.

## Les Switch 2 Editions

Une **Switch 2 Edition** est la version Switch 2 d'un jeu de la première Switch. Un serveur la range sous ce jeu, pas comme un autre jeu : le Catalogue montre une seule jaquette, et la page du jeu a une ligne pour le **Jeu de base** et une pour la **Switch 2 Edition**.

- **Sur une Switch 2**, choisissez celle à installer sur la page du jeu. *Tout installer* prend la Switch 2 Edition quand le serveur l'a ; la ligne *Jeu de base* installe à la place le jeu de la première Switch.
- **Sur une première Switch**, l'édition n'est jamais proposée : la console ne peut pas la lancer. Une première Switch n'affiche pas ce qui est fait pour la seule Switch 2 : les Switch 2 Editions et les jeux Switch 2, leurs mises à jour et contenus additionnels, les paquets NUP et les homebrews proposés pour la Switch 2 uniquement. Ce qu'on ne peut pas reconnaître reste affiché.
- Une fois installée, la Bibliothèque indique *Switch 2 Edition* à côté de la version du jeu. Les mises à jour et les contenus additionnels du jeu sont listés comme avant.

## Les jeux pour un launcher (paquets NUP, et jeux Switch sur Switch 2)

Un serveur peut proposer un jeu en paquet **NUP**, le format que lisent les launchers de la Switch 2. Pulka n'en installe jamais : il le **télécharge dans le dossier `/Games/` de la carte SD**, et le launcher que vous avez installé (N Launcher, NX2 BreRun…) le lance.

- Les paquets NUP ne concernent que la Switch 2 : une première Switch n'affiche ni ces paquets ni leurs réglages. Un jeu que le serveur propose à la fois en NUP et en paquet installable n'apparaît qu'une fois, en paquet installable.
- **Les jeux Switch sur une Switch 2** : la console ne peut pas les installer, Pulka dépose donc dans le même dossier un NSP, NSZ, XCI ou XCZ qui ne demande rien d'autre, nommé `<jeu> [<id>][v<version>].<format>` ; une mise à jour ou un contenu additionnel prend le nom de son jeu, ce qui permet aux launchers de les réunir. Le fichier est gardé tel que reçu quand un launcher le lit. Pour un **NSZ ou un XCZ** qu'aucun launcher de la carte ne lit, Pulka propose avant de télécharger de le **convertir** en NSP ou XCI, ou de le télécharger tel quel. Un fichier à convertir est téléchargé et vérifié comme d'habitude, converti sur la carte (chaque contenu est vérifié par son SHA-256 ; aucune clé n'est demandée et aucune signature n'est modifiée), puis le fichier téléchargé est effacé. La carte doit avoir la place des deux à la fois, et la question le dit. Une conversion coupée repart du fichier téléchargé. Un paquet qui annonce une exigence reste indisponible. Ces launchers ont besoin des clés de votre console, et la plupart d'un jeu Switch installé à remplacer : c'est leur affaire, pas celle de Pulka.
- Ce que lit chaque launcher (d'après leur code, non essayé sur console) : nx2-flow lit NSP, XCI et NUP, et les gros fichiers en parties numérotées seulement ; N Launcher lit NSP, XCI, NSZ et NUP, et les gros fichiers en dossier de parties seulement ; NX2 BreRun lit NSP, XCI, NSZ et NUP, sous les deux formes ; SeedSwap lit ceux-là et XCZ, sous les deux formes. Quand aucun launcher de la carte ne lit un format, Pulka le dit avant de télécharger.
- Le fichier est écrit avec le suffixe `.part` (sur le dossier, pour un dossier de parties), comparé au SHA-256 du serveur à l'arrivée, relu depuis la carte et comparé de nouveau, puis renommé : un téléchargement interrompu ne laisse rien qu'un launcher prenne pour un jeu complet, et reprend là où il s'était arrêté. Un fichier du même nom que Pulka n'a pas posé n'est jamais écrasé.
- Un launcher peut demander autant de place libre en plus pour préparer un jeu. *Retirer de Games*, sur la page du jeu, supprime ce que Pulka a déposé pour ce jeu, mise à jour et contenus additionnels compris.
- Une carte FAT32 ne contient aucun fichier de 4 Gio ou plus. **Découper les gros fichiers des launchers** est sur **Automatique** par défaut : Pulka interroge la carte une fois (il fixe brièvement un fichier temporaire à 4 Gio, puis le supprime) et écrit un paquet plus gros en parties sur une carte FAT32 (`….001`, `….002`…, ou un dossier `<nom>.<format>` contenant `00`, `01`…), en un seul fichier sur une carte exFAT. Quand la carte ne peut pas être reconnue (moins d'environ 4 Gio libres), les parties sont utilisées. Choisissez **Toujours en parties** ou **Jamais (un seul fichier)** pour forcer le choix. **Parties des gros fichiers pour** choisit la forme : sur **Automatique**, Pulka suit les launchers de la carte et demande une fois quand nx2-flow et N Launcher y sont tous les deux.
- **Ouvrir dans…** (sur la page d'un jeu déposé, quand Pulka a été lancé depuis le menu des homebrews) liste les launchers trouvés sur la carte (`/switch/seedswap.nro`, `/switch/kgi/kgi.nro`, `/switch/nx2-flow/nx2-flow.nro`, `/switch/n-launcher/n-launcher.nro`, `/switch/nx2-brerun/nx2-brerun.nro`), ferme Pulka et lance celui que vous choisissez. Seuls les launchers qui lisent les fichiers du jeu sont proposés. NX2 BreRun parcourt `/Games/` et `/nx2-flow/games/` et n'a pas de réglage pour un autre dossier. nx2-flow et N Launcher lisent chacun un seul dossier : quand ce n'est pas le dossier de dépôt, Pulka propose de le régler (la ligne `games=` de `/nx2-flow/menu.cfg` ou de `/switch/n-launcher/menu.cfg`). Le launcher n'affiche alors plus les jeux de son ancien dossier. Pulka ne déplace et n'efface aucun fichier, et un jeu préparé par nx2-flow ne démarre plus si vous déplacez son fichier. Les autres lignes restent, une copie est gardée une seule fois sous `menu.cfg.pulka.bak` (remettez-la à la place de `menu.cfg` pour revenir en arrière), et un fichier que Pulka ne comprend pas entièrement reste tel quel : Pulka indique alors le dossier à choisir dans le launcher. Pour SeedSwap, Pulka propose d'ajouter le dossier de dépôt à `dump_dirs` dans `config/seedswap/config.ini` quand SeedSwap ne le lit pas : les autres lignes restent telles quelles, une copie est gardée sous `config.ini.pulka.bak`, et rien n'est écrit si le fichier dépasse les 4 096 octets que SeedSwap lit. SeedSwap lit les fichiers placés directement dans un dossier, pas dans les sous-dossiers. L’entrée n’apparaît que si l’un de ces launchers est sur la carte. Un autre dossier pour les paquets peut être saisi dans *Préférences › Téléchargements › Dossier des paquets NUP › Autre dossier…*. **KaiHEN Game Installer** (`/switch/kgi/kgi.nro`), dérivé de SeedSwap, lit les mêmes formats ; pour lui, Pulka ajoute de la même façon le dossier de dépôt à `dump_dirs` dans `config/kgi/config.ini`.
- Une version plus récente du même jeu ne remplace les anciens fichiers qu'une fois complète et vérifiée. **Retirer de Games** (sur la page du jeu) supprime les fichiers, jamais les sauvegardes du launcher.
- La liste de ce qui a été déposé est `sd:/config/boreale/pulka/placed.json`. Rien n'est installé : le jeu n'est pas dans la liste de la console.

## Copies des sauvegardes

*Préférences › Téléchargements › Copies des sauvegardes* garde les sauvegardes de vos jeux sur la carte SD, dans `sd:/config/boreale/pulka/saves/<title id>/`. **Copier toutes les sauvegardes** copie la sauvegarde de chaque jeu, pour chaque utilisateur de la console ; avec **Copier les sauvegardes à l’ouverture de Pulka** (désactivé au départ), cela se fait à chaque démarrage, et **Copier les sauvegardes avant une mise à jour** (activé) couvre le jeu sur le point d’être mis à jour. Une sauvegarde qui n’a pas changé n’est pas recopiée, les 10 dernières copies de chaque utilisateur sont gardées, et `history.json` à côté dit quand chacune a été faite, à qui elle est, la version du jeu et une empreinte de son contenu. **Copies sur la carte SD** les liste par jeu avec la place qu’elles prennent ; une copie se remet de là ou depuis le menu du jeu. Copier ne fait que lire les sauvegardes ; les données qu’un jeu télécharge lui-même (BCAT) ne font pas partie de la copie d’ensemble.

**Remettre une copie.** La sauvegarde en place est d’abord copiée sur la carte et cette copie relue ; elle n’est remplacée qu’ensuite, et ce qui a été écrit est relu aussi. Si la copie à remettre est plus grosse, la sauvegarde est agrandie avant. Si la console perd le courant ou que Pulka s’arrête en route, Pulka le dit à la prochaine ouverture et propose de remettre la sauvegarde d’avant, ou de laisser les choses telles quelles. Rien n’est écrit avant votre choix.

### Venir de JKSV ou de Checkpoint

**Reprendre les copies JKSV et Checkpoint** ajoute les copies que ces applications ont laissées sur la carte SD aux copies de chaque jeu, là où **Restaurer une copie** les trouve, avec le nom de l’application. Leurs fichiers sont seulement lus : rien n’y est modifié ni supprimé, et aucune sauvegarde n’est écrite. Le jeu et le profil viennent de ce que l’application a écrit : la note que JKSV met dans la copie, sinon le nom du dossier et une copie nommée comme JKSV la nomme ; pour Checkpoint, l’identifiant du jeu dans le dossier et le surnom après la date. Une copie dont le jeu ou le profil ne peut pas être établi, illisible ou sans aucun fichier est laissée de côté et nommée. Un second passage n’ajoute rien de ce qui est déjà là, et ces copies ne comptent pas parmi les 10 ni ne sont supprimées.

### Les envoyer à un serveur

**Envoyer à un serveur** (désactivé au départ) envoie les copies à l’un de vos serveurs, pour qu’elles ne soient pas seulement sur la carte SD. Pulka demande d’abord, en nommant le serveur. Elles sont chiffrées sur la console avec une clé tirée de votre **phrase de récupération**, la même que pour les [sauvegardes chiffrées de Pulka](servers.md) : le serveur ne peut pas les lire, mais il voit le jeu, la date, la taille et le nom de la console. Ensuite, la copie la plus récente de chaque jeu et de chaque utilisateur que le serveur n’a pas part après chaque copie, et les sauvegardes sont copiées à chaque ouverture de Pulka. Un envoi interrompu reprend où il en était. **Synchroniser maintenant** copie et envoie tout de suite ; **Phrase de récupération** remontre les mots. Il faut un serveur qui accepte les sauvegardes chiffrées et le droit aux sauvegardes sur votre compte. Un compte plein n’efface rien : Pulka le dit, et vous supprimez d’anciennes sauvegardes sur la page web du serveur. Rien n’est jamais écrit dans une sauvegarde de la console. Dans les sauvegardes d’un jeu sur le serveur, celles envoyées ainsi sont marquées **Chiffrée** et ne peuvent qu’y être supprimées.

## Réglages

Sous la file, et dans [`config.json`](../config.md) :

- La console ne se met jamais en veille d'elle-même pendant les téléchargements (rien à régler). *Préférences › Manettes et veille › Garder la console éveillée* la garde éveillée tant que Pulka tourne. Avec *Préférences › Manettes et veille › Lumière des manettes*, la lumière HOME d'un Joy-Con droit ou d'une manette Pro pulse pendant un téléchargement et clignote quand il a échoué, jusqu'à ce que vous ouvriez cet écran ; avec *Retour haptique*, la manette vibre quand un téléchargement se termine ou échoue.
- **Partager les homebrews avec le réseau** (désactivé par défaut) : voir [Serveurs › Homebrews](servers.md#homebrews).
- **Connexions par téléchargement**, de 1 à 8 (4 par défaut) : combien de morceaux d'un paquet (de 2 à 8 Mo chacun, selon la vitesse réelle et la mémoire libre de la console) sont récupérés à la fois sur un serveur de bibliothèque. Ils sont installés dans l'ordre, à mesure qu'ils arrivent, et un morceau coupé reprend là où il s'était arrêté. Quand le réseau ou le serveur ne suit pas, Pulka ouvre moins de connexions, puis revient à votre réglage. Lancé depuis l'album, il en ouvre deux au plus. Une installation depuis une URL et le téléchargement d'un paquet NUP en ouvrent autant, et continuent avec une seule quand une requête échoue.
- **Télécharger à l'avance** : pendant qu'un paquet s'installe, le suivant ou les deux suivants sont récupérés sur la carte SD, quand elle a la place pour eux et pour leur installation ; leur installation part alors du fichier. Chacun occupe deux fois sa taille sur la carte SD jusqu'à son installation (désactivé par défaut).
- **Découper les gros fichiers des launchers** (Automatique par défaut) et **Parties des gros fichiers pour** : voir *Les jeux pour un launcher* plus haut.

## Avant la première installation

Les jeux installés ainsi ont besoin de sys-patch ou de sigpatches pour démarrer. Quand Pulka ne trouve ni l'un ni les autres sur la console, il le dit avant d'installer et demande s'il faut continuer.

Retour au [README](../../README.md).
