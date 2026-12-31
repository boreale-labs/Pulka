<!-- translated from docs/home-assistant.md, sha256 c6782d365af5 -->
# Home Assistant et l'agent Boréale

Pulka peut dire à [Home Assistant](https://www.home-assistant.io/) ce qu'il fait : les téléchargements restants, celui en cours, l'espace libre de la carte SD. Il le fait par l'**agent Boréale**, un petit programme qui tourne en arrière-plan sur la console et garde une seule connexion à votre broker MQTT pour tous les homebrews Boréale (PlayGuard et Pulka aujourd'hui). Chaque homebrew y ajoute ses propres informations et ses propres ordres ; l'agent publie seul ceux de la console.

Il vous faut un broker MQTT (le module Mosquitto de Home Assistant convient), l'[intégration Boréale](https://github.com/boreale-labs/boreale-ha) dans Home Assistant, et Atmosphère sur la console (l'agent est un sysmodule).

## Ce qui apparaît dans Home Assistant

- **Par l'agent seul**, sans aucun homebrew ouvert : le matériel, l'alimentation, le réseau et le stockage de la console, si elle est en ligne et quand elle a été vue pour la dernière fois, et les notifications des homebrews Boréale.
- **Avec Pulka** : *Téléchargements Pulka restants*, *Progression du téléchargement Pulka*, *Dernière installation Pulka*, *Espace libre de la carte SD (Pulka)*, *Pulka télécharge* et *Problème de téléchargement Pulka*, et les boutons *Mettre en pause les téléchargements Pulka* et *Reprendre les téléchargements Pulka*. Ils apparaissent quand Pulka est ouvert et deviennent indisponibles quand il se ferme. Les boutons mettent la file en pause et la font reprendre. Le jeu en cours de téléchargement, et la raison du dernier échec, sont transmis avec eux pour que l'intégration les montre. Un téléchargement interrompu que Pulka reprend de lui-même compte comme restant, pas comme un échec, tant qu'il n'a pas renoncé.
- **Avec PlayGuard** : le contrôle parental, le temps de jeu, les jeux et les ordres de Home Assistant, comme le dit sa propre documentation.

## Le mettre en place depuis Pulka

1. **Connexions › Home Assistant › Connexion au broker** : activez *Se connecter au broker* et indiquez l'adresse et le port du broker, *Connexion sécurisée (TLS)* s'il en utilise une, et l'utilisateur et le mot de passe qu'il attend. Ces réglages sont partagés : PlayGuard et l'agent lisent le même fichier (`sd:/config/boreale/link.conf`), vous les réglez donc une seule fois.
2. **Connexions › Composants**, puis de nouveau **Agent Boréale** : choisissez **Installer**. Pulka porte une copie de l'agent, la met sur la carte SD, la démarre et vérifie qu'elle répond ; si la nouvelle ne répond pas, la précédente est remise. **Démarrer avec la console** le garde en marche après un redémarrage.
3. Dans Home Assistant, ajoutez l'intégration Boréale : elle trouve seule la console sur le broker.

La même page propose ensuite **Mettre à jour** quand un agent plus récent est sorti, **Arrêter maintenant** ou **Démarrer maintenant**, **Revenir à la version précédente** et **Retirer**. Arrêter ou mettre à jour fait quitter proprement le broker à l'agent : Home Assistant voit la console passer hors ligne au lieu d'attendre un délai.

## Sur une Switch 2

La version Switch 2 de Pulka est un build de développement (`make switch2`, voir [compiler](../contributing/build.md)), et ce chemin n'a **jamais été essayé sur console**. Il n'y a pas de sysmodule : l'agent est un plugin kaiHEN, porté par Pulka comme par PlayGuard. *Connexions › Home Assistant › Agent Boréale* l'installe, le démarre, l'arrête, le met à jour et le retire ; kaiHEN **le démarre à son lancement**, ce que *Démarrer avec kaiHEN*, sur cet écran, désactive (un agent installé auparavant continue de ne pas démarrer seul tant qu'on ne l'active pas). Si la console se fige au lancement de kaiHEN, supprimez le dossier `kaihen/plugins/boreale-link/` de la carte SD, ou remettez-y un fichier vide `flags/manual.flag`. PlayGuard n'est pas nécessaire. Les deux applications utilisent le même plugin, et une copie plus récente n'est jamais remplacée par une plus ancienne (PlayGuard ne respecte pas encore cette règle quand il met le plugin à jour). Le même écran dit quel kaiHEN (fork et version) a la console (le rapport de diagnostic le dit aussi). Il faut **kaiHEN 1.0.0 ou plus récent** : sous une version plus ancienne, l'écran le dit, ou demande un redémarrage quand la carte SD est déjà à jour. Pulka fonctionne quand même. La connexion au broker et *Publier l'état de Pulka* marchent comme ci-dessus.

## Quelle version de l'agent

L'agent a ses propres numéros de version, distincts de ceux de Pulka. **Vérifier maintenant** et **Vérifier chaque jour**, sur l'écran précédent, demandent ses releases à GitHub ; rien n'est installé sans vous. Pulka ne propose qu'un agent avec lequel il peut parler. **Versions et compatibilité** donne les dernières et dit quand il faut d'abord mettre Pulka à jour.

L'agent livré avec un build de développement de Pulka peut venir d'un commit et non d'une release : il s'affiche alors `main` suivi de ce commit. Il ne se met pas à jour de lui-même ; quand une release plus récente est sortie, **Revenir aux releases** l'installe.

## Publier l'état de Pulka

*Connexions › Home Assistant › Publier l'état de Pulka (agent Boréale)* décide si Pulka parle à l'agent. Désactivé, il se tait : ni téléchargements, ni espace libre, ni bouton, et ses entités deviennent indisponibles. L'agent et les autres homebrews ne sont pas touchés.

## Bon à savoir

- Ce que l'agent et Pulka publient va uniquement vers *votre* broker.
- Le mot de passe du broker est gardé dans `link.conf` sur la carte SD. Pulka le chiffre pour cette console dès que tous les homebrews inscrits sur la carte et l'agent savent l'ouvrir (jamais sur Switch 2 pour l'instant) ; en attendant, il reste en clair. Un homebrew d'un autre auteur qui lit lui-même ce fichier n'obtient plus un mot de passe chiffré. Utilisez un utilisateur qui n'accède qu'aux topics de cette console, et TLS quand le broker le permet.
- Un broker MQTT sans TLS demande aussi votre accord : son mot de passe passe en clair, et qui le lit peut envoyer des ordres. Quand le broker est sur Internet, chaque ordre est confirmé sur la console. L'agent doit être à jour pour cela ; Pulka le dit quand il est trop ancien.
- L'agent est installé par Pulka ou par PlayGuard, celui que vous utilisez en premier ; les deux gèrent le même.
