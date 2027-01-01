<!-- translated from docs/homebrew-sources.md, sha256 4d01820edb50 -->
# Sources de homebrews

Une source est une liste de homebrews que quelqu'un publie sur un site. Pulka lit [Bivouac](https://bivouac.boreale.dev/) dès le premier démarrage : l'index du projet Boréale, qui ouvre chaque fichier listé et dit ce qu'il y a trouvé. Vous pouvez ajouter d'autres sources au même format. Elles n'ont besoin d'aucun serveur de bibliothèque.

## Où ils se trouvent

Dans le **Catalogue** et la **Bibliothèque**, choisissez **Homebrews**. Ceux de vos serveurs et de vos sources sont côte à côte ; la première pastille n'en garde qu'un, la suivante une catégorie. Le nom de la source est écrit sur chaque homebrew qui ne vient pas de Bivouac. Le même homebrew dans deux sources a deux lignes : ce sont deux fichiers.

L'ordre est la note, la meilleure d'abord. **Trier et filtrer** a les autres.

## Avant d'installer

Un homebrew peut tout faire sur la console. Sa fiche lui donne une **note sur cinq**, d'après des faits vérifiés par sa source, et dit en une ligne ce qu'il faut savoir avant de l'installer : ouvrez la ligne pour le reste.

| Ce qui est dit | Ce que cela veut dire |
|---|---|
| Agit sur le système | Il agit sur le démarrage de la console, son logiciel système, son matériel ou ses fichiers système. Le signe est le même pour tous : il vient de ce que fait le homebrew, jamais de ce que son auteur avoue. |
| Ce que son auteur documente | Une information, avec la façon de se protéger. Elle n'enlève rien au homebrew : ni sa note, ni sa place. |
| Pas encore noté | Il manque une réponse pour donner une note. Ce n'est rien contre ce homebrew. |
| Risques pas regardés | Personne n'a regardé. Ce n'est ni mauvais signe, ni une promesse. |
| Aucun risque connu | Quelqu'un a cherché et n'en a pas trouvé. Ce n'est pas une promesse. |

Quand une erreur peut bloquer la console ou l'abîmer, Pulka demande une seule fois, en maintenant le bouton.

## Installer et mettre à jour

Le fichier vient de la page de son auteur. Pulka compare sa taille et son SHA-256 à ce que donne la source avant d'écrire quoi que ce soit, et n'installe rien s'ils diffèrent. Ce dont un homebrew a besoin est proposé avec lui. Un fichier de réglages déjà présent dans `sd:/config/` n'est jamais écrasé. Un chemin hors de `sd:/switch/` et `sd:/config/` est montré d'abord. Un fichier que Pulka ne sait pas ouvrir (un `.7z`) vous est laissé : sa page s'ouvre en QR code.

- **Les mises à jour** viennent de la source d'où le homebrew a été installé, jamais d'une autre. **Tout mettre à jour** prend celles des serveurs et des sources.
- **Redémarrage** : un homebrew qui démarre avec la console marche après un redémarrage. Pulka le dit.
- **N'est plus dans sa source** : il reste sur la carte SD et marche toujours, sans mises à jour.
- **Installé à la main** : Pulka reconnaît le fichier exact d'une source et peut **suivre ses mises à jour**. Quand seul le nom correspond, il demande avant de remplacer quoi que ce soit.
- **Plus maintenu** : la fiche met les remplaçants en haut, le mieux noté d'abord.

## Votre camp, entre le téléphone et la console

« Mon camp » est la liste des homebrews que vous gardez sur le site de Bivouac. Dans le menu des homebrews, **Mon camp Bivouac** le fait passer dans les deux sens par QR code.

- **Envoyer vers le téléphone** : le code contient les homebrews installés ici que Bivouac connaît. Scannez-le, et Bivouac les ouvre sur le téléphone. Au-delà d'environ quatre-vingt-dix homebrews, le code contient les premiers et l'écran le dit.
- **Recevoir du téléphone** : scannez le code, puis confirmez sur le téléphone. Il doit être sur le même réseau local. La console montre alors ce qui est arrivé, avec la note de chacun. Rien n'est coché : vous choisissez, puis viennent les mêmes questions que pour toute installation.

Pour recevoir, Pulka n'écoute sur le réseau local que tant que cet écran est ouvert, cinq minutes au plus, pour un seul camp, avec un code tiré au hasard à chaque fois. Il n'en prend qu'une liste de noms. Cette connexion n'est pas chiffrée : quelqu'un du même réseau pourrait lire ces noms.

## Ajouter une source

*Connexions › Sources de homebrews › Ajouter une source* prend une adresse `https://`. Pulka la lit, puis montre son nom et son site avant que vous n'acceptiez. Bivouac ne vérifie rien des autres sources : n'ajoutez que celles de personnes de confiance.

Chaque source peut être désactivée, relue ou supprimée ; Bivouac peut seulement être désactivé. Pulka lit une source une fois par jour au plus, et garde la dernière copie pour quand elle ne répond pas. Quand une source dit avoir déménagé, Pulka demande avant de la suivre. La liste est dans `sd:/config/boreale/pulka/sources.json`.

## Publier une source

Une source, ce sont quelques fichiers JSON sur n'importe quel site : [le format](https://github.com/boreale-labs/Bivouac/blob/main/docs/source.md) est ouvert. Pulka ne liste rien qui serve le piratage, et ne s'installe jamais lui-même depuis une source.
