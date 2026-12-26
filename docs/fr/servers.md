<!-- translated from docs/servers.md, sha256 cc72de22d04c -->
# Serveurs de bibliothèque

Pulka installe depuis un serveur de bibliothèque que vous faites tourner vous-même, sur un ordinateur ou un NAS, et qui parle [Lantern](https://lantern.boreale.dev) : il lit le catalogue du serveur, puis télécharge les paquets, chacun vérifié d'après la taille et le SHA-256 annoncés par le serveur. Jusqu'à 16 serveurs peuvent être gardés, chacun avec ses adresses.

Lantern est le seul protocole que parle Pulka. Un serveur qui en parle un autre (AeroFoil, Ownfoil, un index JSON, celui de Tinfoil) a besoin d'un pont qui le sert en Lantern : [lantern-bridge](https://github.com/boreale-labs/lantern-bridge).

Pulka n'envoie jamais le numéro de série de la console à un serveur, et ne dit rien de ce qu'il y a sur la console sans votre accord (*Partage avec le serveur*, plus bas).

## Ajouter un serveur

**Ajouter un serveur**, sur *Accueil* et dans le *Catalogue* tant qu'il n'y a pas de serveur, puis depuis la pastille **Serveur** du *Catalogue* :

- **Nom** : tel que le Catalogue l'affiche.
- **Sur ce réseau** et **Par Internet** : les adresses `https://` du serveur, une au moins. Seulement `https://` : le catalogue et les paquets doivent arriver par une connexion vérifiée.
- **Adresse utilisée** : **Automatique** prend l'adresse du réseau quand le serveur y répond, sinon celle d'Internet ; ou toujours l'une des deux.
- **Connexion** : si cette console est connectée au serveur. **Enregistrer** lance tout de suite la connexion à un nouveau serveur.

**Chercher sur ce réseau** envoie une demande de découverte sur le réseau de la console (port UDP 47115) et liste les serveurs Lantern qui répondent, pour en ajouter un avec son adresse remplie.

## Plusieurs serveurs

À partir de deux serveurs, la pastille **Serveur** du *Catalogue* dit aussi ce qui est affiché, et Pulka garde ce choix d'un lancement à l'autre :

- **Tous les serveurs** : un seul catalogue pour tous. Un jeu que plusieurs serveurs ont s'affiche une fois, avec les mises à jour et les DLC de chacun, et chaque paquet vient d'un serveur qui l'a. Le volet à côté des jaquettes nomme les serveurs qui ont le jeu et ce que chacun en a, et dit quand c'est exactement le même fichier.
- **Par serveur** : une rangée de jaquettes par serveur, avec son nombre de jeux et s'il a été joint sur ce réseau ou par Internet. **Tout voir**, au bout d'une rangée, affiche ce serveur seul.
- **Un seul serveur**, par son nom : ses jeux seulement, avec ses sections, ses messages et ses services.

Le nom, l'image, la description et la note d'un jeu viennent du premier serveur qui les a, et les suivants complètent ce qui manque. **Ordre des serveurs**, dans *Connexions*, change cet ordre ; il ne choisit pas d'où un jeu se télécharge. Un serveur qui ne répond pas ne bloque rien : les jeux des autres sont là, et la pastille, ou sa rangée, dit pourquoi les siens manquent et permet de réessayer. **Demandes** s'adresse au serveur que vous choisissez, et Pulka vous dit d'abord si un autre de vos serveurs a déjà le jeu. Aucun serveur n'apprend que vous en avez un autre, et chacun ne reçoit que son propre accès.

**Quand un serveur lâche pendant un téléchargement**, Pulka continue depuis un autre qui a exactement le même fichier, à l'octet où il s'est arrêté : rien n'est téléchargé deux fois. Ce que chacun donne est vérifié avec les empreintes du jeu lui-même, et une partie qui ne correspond pas est reprise auprès d'un seul serveur. Si aucun autre serveur n'a ce fichier, un autre paquet de la même version prend le relais, et ce qui est déjà installé reste. Le téléchargement en cours, puis son menu, disent qui est parti et ce que chacun a donné. *Télécharger aussi ailleurs*, dans **Ordre des serveurs**, désactivé pour un serveur, le tient à l'écart.

**Quand deux de vos serveurs ont le même gros fichier** (100 Mo ou plus) et en listent les morceaux, les deux peuvent l'envoyer à la fois. Pulka commence avec l'un, le mesure, puis essaie l'autre à côté : chaque connexion prend le morceau suivant auprès du serveur qui le donnerait le premier, et le nombre de connexions reste celui que vous avez choisi. Le second n'est gardé que si le téléchargement va au moins un cinquième plus vite ; sinon il est laissé tranquille, et deux serveurs ne sont donc jamais plus lents qu'un seul. S'il se tait, demande de revenir plus tard ou envoie un morceau faux, le premier continue seul. Chaque serveur ne voit que son propre accès. Le téléchargement en cours dit qui l'envoie. Il n'y a rien à régler : *Télécharger aussi ailleurs*, désactivé pour un serveur, le tient aussi à l'écart de ce partage.

**Quand un serveur en indique un autre à vous**, un second qui a les mêmes comptes (SPEC § 26), Pulka demande une seule fois s'il faut l'ajouter aussi, avec son nom, son adresse et le serveur qui l'indique : juste après l'appairage du premier, ou depuis la cloche. Il n'y a rien à saisir de nouveau : le premier serveur se porte garant de cette console, et Pulka ne donne rien à l'autre avant d'avoir vérifié que c'est bien celui qui est indiqué. Une fois ajouté, c'est un serveur comme les autres : vos jeux continuent de là-bas quand le premier est en panne. Si vous refusez, la question ne revient pas : **Serveurs non ajoutés**, dans les *Connexions*, le garde et l'ajoute si vous changez d'avis. S'il change d'adresse, Pulka prend la nouvelle de lui-même quand il prouve que c'est le même serveur, et vous demande sinon.

**Quand un serveur a des miroirs**, des copies de ses fichiers sur d'autres machines qu'il indique avec chaque fichier (SPEC § 19.7), Pulka lit d'abord chez eux, celui que le serveur conseille avant les autres, passe à un autre quand l'un ralentit, et revient au serveur pour ce qu'aucun ne donne. Un miroir ne voit jamais votre accès au serveur. Quand le serveur donne l'empreinte de chaque morceau d'un fichier (SPEC § 22.1), Pulka vérifie chaque morceau avant de l'installer ou de l'écrire, quel que soit celui qui l'a envoyé : un morceau qui ne correspond pas est redemandé ailleurs, lui seul. Le menu du paquet, dans les *Téléchargements*, dit combien est venu par les miroirs.

**Quand le serveur ne répond pas** (éteint, ou connexion coupée), Pulka peut continuer avec ses miroirs si le serveur le permet (SPEC § 27). Tant qu'il répond, il donne à cette console un laissez-passer, valable jusqu'à une date qu'il choisit et renouvelé au fil du temps, qui ouvre les fichiers auxquels votre compte a droit. Pulka le garde avec le catalogue. Quand le serveur se tait, un téléchargement en cours continue chez ses miroirs là où il en était, le *Catalogue* montre les jeux du serveur tels qu'ils étaient et le dit, et Pulka revient au serveur dès qu'il répond. Votre accès n'est jamais envoyé à un miroir, et tout ce qui arrive est vérifié. Un serveur en maintenance, ou qui refuse cette console, n'est pas contourné. *Connexions › Quand un serveur ne répond pas* désactive cela, et dit pour chaque serveur jusqu'à quand c'est possible. Un fichier de plus de 16 Mo dont le serveur ne donne pas l'empreinte des morceaux attend le serveur.

**Depuis une console proche.** Un serveur peut aussi laisser ses consoles se donner entre elles les jeux qu'elles ont installés (SPEC § 27.4). *Connexions › Quand un serveur ne répond pas › Donner mes jeux installés* fait de cette console une console qui donne : aux consoles de votre compte, ou à toutes celles du serveur. Pulka relit le jeu installé et le redonne tel que le serveur l'avait, chaque morceau vérifié avant de partir : seulement sur votre réseau local, seulement tant que Pulka est ouvert, seulement à une console qui montre le laissez-passer du serveur, et pas sous 20 % de batterie sauf en charge. *Prendre chez les consoles proches* fait que cette console leur demande ce que le serveur ne donne plus ; seule une console qui porte une carte signée par le serveur est sollicitée, et tout ce qui arrive est vérifié. Les deux sont désactivés tant que vous ne les activez pas. Les jeux installés avant cette version, et ceux que la console ne peut pas reconstituer à l'identique (paquets compressés, la plupart des images de cartouche), ne sont pas donnés.

**Sans aucune box.** *Liaison directe, sans box* (désactivée tant que vous ne l’activez pas) ajoute *Relier deux consoles* au même écran. Appuyez sur *Donner des jeux* sur une console et sur *Recevoir des jeux* sur l’autre, côte à côte : elles se relient par radio, affichent le même code, et celle qui reçoit prend chez l’autre ce qui attend dans ses téléchargements. Mettez d’abord les jeux dans les téléchargements : le catalogue reste affiché sans le serveur. Les mêmes droits s’appliquent qu’avec une console proche, et chaque morceau est vérifié. Les deux quittent leur Wi-Fi pendant la liaison puis y reviennent. Elle ne s’ouvre jamais quand le contrôle parental restreint la communication. Pas encore essayée sur console.

| Deux serveurs à la fois | Serveur éteint, par ses miroirs |
|---|---|
| ![Deux serveurs à la fois](../../images/screenshots/together.png) | ![Serveur éteint, par ses miroirs](../../images/screenshots/away.png) |

| Quand un serveur ne répond pas | Relier deux consoles |
|---|---|
| ![Quand un serveur ne répond pas](../../images/screenshots/nearby.png) | ![Relier deux consoles](../../images/screenshots/link.png) |

## L'appairage

Un serveur laisse entrer une console quand une personne a donné son accord côté serveur :

1. Pulka affiche un QR code, l'adresse du serveur et un code, avec l'empreinte de la clé du serveur quand son certificat est à lui.
2. Scannez le QR code avec un téléphone, ou ouvrez l'adresse et saisissez-y le code. Connectez-vous, vérifiez que le code (et la clé) est le même sur les deux écrans, puis laissez entrer cette console.
3. Pulka en est informé et garde ce que le serveur lui a donné : un jeton, lié à une clé que cette console a faite pour ce serveur seul. Chaque requête est signée avec cette clé : une copie du jeton seul n'ouvre rien.

**Nom de cette console**, sur le même écran, est le nom sous lequel le serveur la liste : changez-le là avant de donner votre accord. Aucun mot de passe n'est jamais saisi sur la console.

**J'ai un code d'invitation** se passe du téléphone : saisissez le code donné par la personne qui gère le serveur. Quand le serveur a un certificat à lui, comparez d'abord la clé affichée avec la sienne : l'invitation n'est envoyée qu'au serveur qui a cette clé.

Le jeton et la clé sont gardés dans `sd:/config/pulka/lantern.json`, scellés pour cette console (chiffrés et authentifiés avec des clés dérivées de celle de la console) : une copie de la carte SD n'ouvre rien ailleurs. *Se déconnecter*, dans *Mon compte*, demande au serveur de retirer l'accès de cette console, puis les efface quelle que soit sa réponse ; supprimer le serveur ou changer son adresse fait de même. Quand le serveur est injoignable, Pulka le dit : cette console reste dans sa liste d'appareils jusqu'à ce que vous l'en retiriez.

**Session fermée.** Quand le serveur n'accepte plus cette console (elle a été retirée de sa liste d'appareils, par exemple), Pulka dit que votre session a été fermée et propose de vous reconnecter. Le nom, les adresses et les réglages du serveur restent.

## Votre compte sur le serveur

**Mon compte**, dans la pastille **Serveur** du *Catalogue* quand le serveur a des comptes, ou **Cette console** dans le profil du serveur, montre ce que le serveur dit de vous : votre nom là-bas et ce que vous pouvez y faire, vos appareils et votre activité récente, que vous pouvez effacer. La page de compte du serveur s'ouvre sur votre téléphone avec un QR code, et **Se déconnecter** s'y trouve aussi. **À propos de ce serveur**, dans la même pastille, montre l'adresse du serveur, son logiciel, sa clé et ce qu'il dit de lui-même.

**Messages**, dans la même pastille quand le serveur en accepte, sert à écrire à ceux qui le gèrent et à lire leurs réponses et leurs annonces. La cloche dit quand il y en a à lire. Un message peut porter une image et jusqu'à trois boutons : un jeu ou un homebrew du serveur, un écran de Pulka, une réponse à envoyer, un lien montré en QR code. Rien ne s'ouvre tant que vous n'appuyez pas, aucun bouton n'installe quoi que ce soit de lui-même, et celui pour lequel Pulka n'a rien n'est pas affiché. Pulka cherche de nouveaux messages au démarrage, puis toutes les cinq minutes, et toutes les 45 secondes tant que leur écran est ouvert. Un message peut aussi s'afficher en notification brève ou en bannière en haut de l'*Accueil*, ou en plein écran au démarrage de Pulka une fois que vous l'avez permis pour ce serveur ; jamais par-dessus un autre écran ou un jeu, ni pendant une installation. *Réglages des messages*, dans leur écran, décide de tout cela serveur par serveur, pour toutes les apps Boréale, et le serveur n'apprend lesquels vous avez vus que si vous l'acceptez. Un message qui n'a pas pu partir reste à l'écran avec la raison, à renvoyer ou à modifier ; en retirer un ne l'enlève que de votre vue. Quand cette console n'a pas encore le droit de les lire, la cloche et l'écran proposent **Se reconnecter**. *Mon compte* est aussi dans *Connexions*, une fois connecté.

**Connectée avant.** À la connexion, Pulka demande au serveur le catalogue, les cheats, les sauvegardes, les demandes, le compte et les messages ; le serveur accorde ce qu'il a et ce que vous acceptez. Pulka demande aussi le droit d'y garder ses propres sauvegardes chiffrées (ci-dessous). Un accès ne gagne aucun droit par la suite. Une console connectée avant que Pulka demande le compte marche comme avant, et la cloche propose **Se reconnecter** pour voir le compte ; si vous n'y touchez pas, rien d'autre ne change. Une fois la console reconnectée, son ancien accès est retiré du serveur. Il en va de même pour les sauvegardes : une console connectée avant que Pulka les demande se reconnecte une seule fois.

## Sauvegardes chiffrées de Pulka

Quand le serveur le propose et que la personne qui le gère l'a activé, **Sauvegardes chiffrées** (*Connexions*, ou le bouton **Serveur** du *Catalogue*) y garde une copie de Pulka : ses réglages, votre liste de souhaits et les jeux que vous ne voulez plus voir suggérés. Elle est chiffrée sur la console avant de partir : le serveur ne peut pas la lire. Jamais dedans : vos serveurs et leurs accès, une clé, ni les adresses que vous avez tapées (bases de titres, serveurs de temps).

La première fois, Pulka demande votre accord et affiche une **phrase de récupération** à noter sur papier ; trois de ses groupes sont redemandés. Sans elle, et sans une console qui la garde encore, personne ne peut ouvrir ces sauvegardes. C'est la même pour tous les homebrews Boréale de la console : si PlayGuard en a déjà une, il n'y a rien de nouveau à noter. Ensuite, une sauvegarde part par jour au plus, au démarrage de Pulka quand quelque chose a changé, ou tout de suite avec *Sauvegarder maintenant*. La cloche signale celle que le serveur refuse.

En restaurer une remplace les réglages de Pulka, la liste de souhaits et les jeux à ne plus suggérer ; les serveurs restent tels quels. Une sauvegarde qui ne s'ouvre pas en entier, ou faite par un Pulka plus récent, ne change rien. Sur une autre console, la phrase de récupération les ouvre. *Arrêter les sauvegardes* demande s'il faut garder ou effacer celles du serveur.

## Partage avec le serveur

Quand les personnes qui gèrent le serveur demandent ce qu'il y a sur votre console, un seul écran le dit une fois connecté, ou au démarrage de Pulka : ce que la console enverrait, ce que le serveur en fait et pour combien de temps, puis **Tout activer**, **Choisir** ou **Non merci**. Rien ne part avant votre accord, et un serveur qui ne demande rien ne fait rien proposer. Pulka peut dire le système (sa version, le modèle de la console, Atmosphère et l'agent Boréale), les jeux, mises à jour et contenus additionnels installés avec leurs versions, les homebrews de la carte SD par le nom et la version qu'ils se donnent, et quels messages vous avez vus. Quand le serveur le demande, Pulka peut aussi dire à quelle vitesse vos téléchargements depuis ce serveur sont allés sur 4 semaines : combien, leur vitesse habituelle, ce qui les a ralentis, Wi-Fi et son signal ou câble, mémoire de la console ou carte SD. Jamais le jeu ni le jour, et aucun serveur ne reçoit les chiffres d'un autre. Ils ne sont gardés sur la carte SD qu'une fois votre accord donné, et effacés si vous changez d'avis ; **Voir les vitesses envoyées**, sur le même écran, montre exactement ce qui part. Jamais le numéro de série, qui joue, quand ni combien de temps, le nom d'un fichier, ni la place qui reste. Le serveur connaît la console par le nom que vous lui avez donné à la connexion et par un identifiant tiré au hasard pour ce serveur seul. Garder un historique de la console et compter vos jeux dans les classements ont chacun leur ligne : *Choisir* laisse de côté ce que vous ne voulez pas.

Ensuite, Pulka l'envoie une fois par jour au plus, et après un changement ; jamais de lui-même pendant qu'un jeu est ouvert. **Partage avec le serveur** (*Connexions*, ou la pastille **Serveur** du *Catalogue*) montre ce qui est activé, et arrête une chose ou tout : ce que vous éteignez est effacé du serveur. Se déconnecter, supprimer le serveur ou changer son adresse y efface tout aussi, et garde vos sauvegardes chiffrées. Si le serveur est alors injoignable, Pulka le dit : retirez cette console de votre compte là-bas, et ce qu'elle partageait part avec elle.

## Jeux envoyés à cette console

Depuis votre compte sur le serveur, ou depuis une autre application qui en a le droit, vous pouvez envoyer un jeu à cette console au lieu de le chercher ici. **Jeux envoyés ici**, qui s'ouvre depuis la cloche, la première liste de l'*Accueil* ou *Connexions*, montre ce qui est arrivé : chaque jeu avec sa jaquette, qui l'a envoyé, sa taille avec ses mises à jour et ses contenus additionnels, et la place qui reste sur la carte SD. Cela peut aussi partir d'Atlas, depuis la page d'un jeu : [le guide du Bridge](https://bridge.lantern.boreale.dev/fr/send/?utm_source=github&utm_medium=docs) montre les étapes, d'Atlas à la console.

- **Télécharger** l'ajoute aux *Téléchargements*, comme n'importe quel jeu du *Catalogue*.
- **Non merci** le refuse : il quitte la liste.
- Quand la place manque, le jeu dit combien : libérez-en, ou refusez-le.

**Quand un jeu est envoyé ici** (sous les jeux, ou la pastille **Serveur** du *Catalogue*) se choisit serveur par serveur, pour cette console seule : **Me demander d'abord**, comme au départ ; **Le télécharger aussitôt**, sauf un jeu qui demande votre réponse, par exemple parce qu'il est fait pour un système plus récent ; ou **N'en prendre aucun**, qui refuse aussi ceux qui attendent. Avec une limite d'âge sur le compte, Pulka demande toujours d'abord.

Pulka regarde au démarrage, puis toutes les minutes tant qu'il est ouvert. Le serveur apprend ce que devient chaque jeu envoyé, et rien d'autre : vu, en téléchargement, installé, refusé, ou échoué et pourquoi. Une réponse donnée quand le serveur est injoignable est gardée sur la carte SD et dite plus tard ; un téléchargement interrompu reprend où il s'est arrêté. Une console connectée avant que Pulka sache recevoir des jeux se reconnecte une seule fois : la cloche le propose.

## Une seule liste de souhaits avec votre compte

Sur un serveur qui le permet, votre liste de souhaits de Pulka et celle de votre compte n'en font plus qu'une : un jeu souhaité sur la page du serveur, sur Atlas ou sur une autre console apparaît ici, et inversement. Pulka demande d'abord, pour chaque serveur, dans la cloche et dans *Connexions* :

- **N'avoir qu'une liste** : les deux listes sont réunies, puis un jeu ajouté ou retiré d'un côté l'est aussi de l'autre.
- **La garder sur cette console** : rien n'est envoyé, rien n'est lu.

**Liste de souhaits de votre compte**, qui s'ouvre depuis la dernière vignette de la liste de souhaits de l'*Accueil* ou depuis *Connexions*, la montre en entier, les jeux que vos serveurs ont en premier ; Ⓐ ouvre un jeu, Ⓧ le retire. Un jeu qu'aucun serveur n'a encore y reste, et la cloche le dit dès qu'un serveur l'a.

Seuls les jeux souhaités sont envoyés, jamais ce qui est installé. Ce que vous changez quand le serveur est injoignable est gardé sur la carte SD et dit plus tard. **Ne plus la partager** laisse à chaque côté ses jeux ; **Arrêter et l'effacer du serveur** y met fin aussi pour vos autres appareils. Quand la liste a été effacée sur le serveur, cette console garde la sienne et demande avant de la renvoyer. Une console connectée avant que Pulka sache le faire se reconnecte une seule fois : la cloche le propose.

## Ce qu'un serveur offre

Le catalogue, ce sont les sections du serveur et ses jeux, avec leurs tailles et leurs versions, et son message du jour. Quand le serveur tient des fiches de titres, Pulka demande celles des 300 premiers jeux : leur éditeur, leur date, leurs genres et leur icône complètent ce que Nlib API ne connaît pas (un jeu sans page chez lui, ou pas de réseau), et l'icône s'affiche dans *Téléchargements*. La page du jeu reprend aussi l'image large de la fiche comme bannière, son texte court comme introduction (celui de Nlib API le remplace quand il en a un), ses classifications d'âge et, quand le serveur le dit, le nom de la version à côté de son numéro et la place que le jeu prend une fois installé. Un serveur offre plus ou moins, et Pulka montre ce qu'il offre. Une fois son catalogue lu, sa pastille **Serveur** dans le *Catalogue* a jusqu'à trois lignes de plus, et la fiche d'un jeu jusqu'à deux (dans le *Catalogue*, et dans la *Bibliothèque* pour un jeu de ce serveur) :

- **Cheats** : les cheats du serveur, par jeu et par build. **Installer** écrit le fichier d'une build là où Atmosphère le cherche, `sd:/atmosphere/contents/<title id>/cheats/<build id>.txt` ; **Installer toutes les builds** les écrit toutes, et Atmosphère charge celle qui correspond à la version du jeu. Les codes d'une build peuvent être affichés, et un fichier retiré.
- **Sauvegardes** : les sauvegardes d'un utilisateur (choisi d'abord quand la console en a plusieurs) et leurs copies sur le serveur. **Envoyer une copie de cette sauvegarde** envoie la sauvegarde du jeu, avec une note pour la reconnaître ; **Remettre sur cette console** remplace la sauvegarde par une copie. La sauvegarde remplacée est d'abord gardée sur la carte SD, dans `sd:/config/pulka/saves/<title id>/`, et remise si quoi que ce soit se passe mal. Un jeu doit avoir été lancé une fois sur la console pour avoir une sauvegarde à remplacer.
- **Demandes** : les jeux que vous avez demandés au serveur et où en est chacun : *En attente*, *Sur le serveur désormais* ou *Refusée*. Quand les personnes qui tiennent le serveur disent pourquoi elles en refusent une, leurs mots suivent ; appuyez sur la ligne pour les lire en entier. **Demander un jeu** en trouve un par son nom dans les bases de titres, ou par son title id.

Ce qu'une personne peut faire dépend des droits que le serveur a donnés à cette console à l'appairage.

## Homebrews

À côté de ceux des serveurs, le Catalogue liste les homebrews de Bivouac et des sources que vous ajoutez : voir [Sources de homebrews](homebrew-sources.md).

Le *Catalogue* liste les homebrews qu'un serveur offre pour la console (SPEC § 8) quand sa pastille *Afficher* dit *Homebrews* : nom, version et auteur, et si la console l'a déjà ou si une mise à jour existe. La *Bibliothèque* montre, avec la même pastille, ceux que la console a, et l'*Accueil* gagne une tuile avec le nombre de mises à jour (comptées aussi dans le badge de l'Accueil). **Installer** récupère le paquet en entier, vérifie sa taille et son SHA-256 d'après ce que le serveur annonce, puis l'écrit là où le profil Switch le dit : un seul `.nro` dans `sd:/switch/<id>/<id>.nro`, une surcouche dans `sd:/switch/.overlays/`, une archive décompressée dans son propre dossier. Chaque fichier d'une archive est vérifié d'après le manifeste du paquet avant qu'aucun ne soit mis en place. Un paquet qui écrit hors de ses dossiers (sous `sd:/atmosphere/`, par exemple) montre d'abord chaque chemin et ne s'installe que si vous êtes d'accord. Une **mise à jour** d'un fichier seul réutilise ce que la copie de la carte SD contient déjà : quand le paquet offre un index de morceaux (SPEC § 22), seuls les morceaux qui diffèrent sont téléchargés, chacun vérifié, puis le fichier entier à la fin (un serveur sans index, ou dont l'index ne correspond pas, donne le fichier entier comme avant). Quand le serveur offre des pairs (SPEC § 19), la console demande d'abord, une fois par minute au plus, aux autres consoles appairées du réseau si l'une a déjà le paquet : ce qu'un pair donne est vérifié morceau par morceau puis en entier comme tout téléchargement, avec une autorisation qui nomme ce seul fichier et rien des identifiants du serveur, et un pair qui ne l'a pas ou qui échoue est laissé de côté (voir plus bas pour l'autre sens). Une fois l'installation finie, le message dit d'où venait le paquet : le pair qui l'a donné, ou la part qu'une mise à jour a dû télécharger. Une **mise à jour** retire les fichiers que la nouvelle version ne livre plus ; **Supprimer** efface ce que le homebrew a écrit et les dossiers qu'il laisse vides. Un **port** (un moteur réécrit pour faire tourner un jeu, SPEC § 8.6) a besoin de fichiers de votre propre copie du jeu : le menu du port a **Vérifier les données du jeu**, qui cherche chaque fichier requis là où l'entrée le dit (sous `sd:/switch/<port>/`, par exemple), le lit, et dit lesquels manquent, chacun avec l'endroit où le trouver dans votre copie, ou si un fichier a seulement été trouvé sans être vérifié. Rien du jeu n'est jamais téléchargé. Une entrée dont le dossier de données est hors des endroits que le profil Switch permet aux ports n'est pas listée. Ce qui est installé est gardé dans `sd:/config/pulka/homebrew.json`. Avec *Téléchargements › Partager les homebrews avec le réseau* activé (c'est désactivé tant que vous ne l'activez pas), cette console donne aussi les homebrews qu'elle a installés en entier depuis un serveur aux autres consoles appairées du même réseau privé (SPEC § 19.4) : elle répond à leurs recherches de pairs, et ne sert un fichier qu'à une requête qui porte une autorisation de courte durée du serveur concerné, pour ce seul fichier, et seulement à des adresses de votre réseau, un téléchargement à la fois. Elle ne sert jamais une sauvegarde, une clé, un jeu ni un réglage. Ce qu'elle détient est listé dans `sd:/config/pulka/peers.json`.

**Faire confiance à une autre console.** Quand une autre console de votre réseau a le fichier que vous installez, Pulka demande avant d'y prendre quoi que ce soit (SPEC § 19.6) : **Refuser** (le choix par défaut, et ce que fait B : le fichier vient du serveur), **Faire confiance une fois** (cette installation seulement) ou **Toujours faire confiance (épingler)** (désormais, sans demander). L'empreinte du certificat que montre l'autre console s'affiche : comparez-la avec *Empreinte de cette console*, dans *Connexions › Échange avec d'autres consoles* de cette console-là. Une console épinglée qui montre un autre certificat, ou qui ne chiffre plus sa connexion, repose la question, avec la raison. Une console qui ne dit pas qui elle est peut servir une fois, jamais être épinglée. Les consoles épinglées sont dans *Connexions › Échange avec d'autres consoles › Consoles de confiance*, où vous pouvez en oublier une. Une console qui partage ses fichiers le fait en HTTPS, avec une clé créée sur cette console et gardée scellée sur sa carte SD : son empreinte reste donc la même.

**Contrôle parental.** Quand le contrôle parental de la console restreint la communication avec d'autres joueurs, Pulka refuse cet échange dans les deux sens : elle ne répond à aucune recherche d'une autre console, ne lui donne rien, n'en cherche aucune et n'y prend rien, même chez une console épinglée. *Connexions › Échange avec d'autres consoles* et la fin d'une installation le disent. L'échange reprend de lui-même tant que les restrictions sont levées avec le code PIN de la console, ou dès que celle-ci est désactivée. Si le contrôle parental ne peut pas être lu, l'échange est refusé aussi. Votre serveur de bibliothèque n'est pas une autre personne : les installations depuis ce serveur, ses sauvegardes et sa recherche sur le réseau ne changent pas. Pulka ne fait que lire ce réglage : elle ne le modifie jamais et ne demande jamais le code PIN.

**Fait pour la Switch 1 ou la Switch 2.** Les deux consoles prennent des fichiers `.nro`, et celui qui est fait pour l'autre console peut ne pas fonctionner. Avant de télécharger un homebrew, depuis le serveur ou depuis une autre console, Pulka lit le début de son programme : les outils de la Switch 2 y marquent ce qu'ils produisent. Sur une Switch 1, un homebrew marqué pour la Switch 2 est refusé. Sur une Switch 2, Pulka avertit quand il n'est pas marqué pour elle, et vous pouvez l'installer quand même. Quand le serveur liste le même homebrew (même nom, même auteur) pour votre console aussi, Pulka propose celui-là à la place. Les programmes d'une archive sont vérifiés une fois celle-ci téléchargée, avant qu'aucun fichier ne soit mis en place. Quand rien ne dit pour quelle console il est fait, Pulka le dit et ne devine pas.

**Un paquet pour un système plus récent.** Quand le serveur dit qu'un paquet demande un système plus récent que celui de la console, Pulka l'indique avant le téléchargement, avec les deux versions, et vous pouvez télécharger quand même. Il ne refuse que si le paquet lui-même déclare cette version. Une version illisible est ignorée.

## Téléchargements

Un paquet est installé à mesure qu'il arrive : l'installeur demande au serveur les plages dont il a besoin, chacune une requête signée du client du SDK, de sorte que l'installation avance pendant le téléchargement et ne prend pas de place en plus d'elle-même. L'installeur vérifie le contenu à mesure qu'il le lit, et chaque morceau du fichier l'est avant cela quand le serveur donne leurs empreintes ; le SHA-256 du fichier entier n'est vérifié que pour un paquet récupéré à l'avance, que le client écrit sur la carte SD (un téléchargement interrompu reprend où il s'était arrêté, le fichier d'abord haché de nouveau) et qu'on installe depuis ce fichier une fois entier.

## Quand un serveur est complet

Un serveur peut avoir tant de téléchargements à la fois que chacun se traînerait. Il peut alors faire attendre les consoles à leur tour (SPEC § 25), et la vôtre a une place dans la file. Les *Téléchargements* la montrent : le rang, l'attente approximative, et que cela démarre tout seul. Rien à surveiller : quand le tour vient, le téléchargement démarre, ou reprend là où il s'était arrêté, avant les autres.

- Ce qui vient d'un autre serveur n'attend pas, et quand un autre de vos serveurs a le même fichier et de la place, Pulka le prend chez lui aussitôt. Il regarde de nouveau toutes les deux minutes pendant l'attente.
- **Passer devant** utilise un *fast pass*, quand le serveur en donne : cette console passe devant les autres, une fois. Pulka demande avant, et dit combien il en reste cette semaine.
- La place est celle de la console, pour tout ce qu'elle attend de ce serveur. Elle est gardée un quart d'heure quand la console est en veille, que Pulka est fermé ou que le téléchargement est en pause. Quand le tour vient, le serveur le garde une minute.
- Un téléchargement retiré rend la place quand rien d'autre n'attend ce serveur.

## Un serveur en maintenance

La personne qui tient un serveur peut le mettre en maintenance pour un moment (SPEC § 4.4). Rien n'est alors en panne : Pulka dit *En maintenance*, jusqu'à quand si le serveur donne une heure, et le mot laissé par son opérateur. Le *Catalogue* reste tel qu'il a été lu la dernière fois. Ce que vous demandez entre-temps attend dans les *Téléchargements* avec ceux en cours, et tout reprend de lui-même, là où il s'était arrêté, au retour du serveur. Quand un autre de vos serveurs a le même fichier, Pulka le prend chez lui, et ce qui vient des autres serveurs n'attend pas. Une maintenance prévue est annoncée dans le menu du serveur et dans les notifications, avec un rappel un quart d'heure avant. **Réessayer** interroge le serveur tout de suite.

## Certificats

Toute connexion est en HTTPS avec son certificat vérifié ; aucun réglage ne désactive la vérification.

- Un serveur avec un certificat d'une autorité connue (Let's Encrypt, par exemple) est approuvé tel quel.
- Un serveur **sur votre réseau** avec un certificat à lui : l'appairage montre l'empreinte de sa clé, à côté du code. Comparez-la à celle que le serveur affiche ; une fois appairé, le serveur n'est approuvé qu'avec cette clé (épinglée).
- Réinstallé, ou doté d'un nouveau certificat, le serveur montre une autre clé : Pulka la refuse. Choisissez *Cette console › Se déconnecter* dans le profil du serveur, puis reconnectez-vous après avoir comparé la nouvelle clé.

## Où sont gardés les serveurs

`sd:/config/pulka/servers.json` : le nom, les adresses et l'`uid` de chaque serveur. Ses identifiants sont dans `lantern.json`, par cet `uid`.

Retour au [README](../../README.md).
