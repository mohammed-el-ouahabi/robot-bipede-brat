# Robot bipède inspiré du BRAT

Projet de L3 SPI parcours Mécatronique (Université de Strasbourg, 2025/2026), réalisé en équipe de trois : **James Wijaya**, **Mohamed Borhan** et **Mohammed El Ouahabi**.

Le robot s'inspire du BRAT de Lynxmotion : un bipède à six servomoteurs, avec trois degrés de liberté par jambe (hanche, genou, cheville). On l'a conçu entièrement, de la mécanique imprimée en 3D jusqu'au PCB, au code embarqué et à l'interface de pilotage.

**Résultat :** le robot marche seul, sans aucun câble, piloté en Wi-Fi depuis un téléphone ou un ordinateur, avec une avance d'environ **6 cm par cycle de marche**.

<p align="center"><img src="images/robot.jpg" width="480"><br><em>Le robot final avec sa tête (à gauche), à côté du premier prototype</em></p>

## Sommaire

1. [Conception mécanique](#1-conception-mécanique)
2. [Servomoteurs et analyse des couples](#2-servomoteurs-et-analyse-des-couples)
3. [Analyse par éléments finis](#3-analyse-par-éléments-finis)
4. [Électronique et PCB](#4-électronique-et-pcb)
5. [Code embarqué sur l'Arduino Mega](#5-code-embarqué-sur-larduino-mega)
6. [Interface de pilotage Wi-Fi (ESP32)](#6-interface-de-pilotage-wi-fi-esp32)
7. [Tête et modules d'interaction](#7-tête-et-modules-dinteraction)
8. [Vers une commande en boucle fermée](#8-vers-une-commande-en-boucle-fermée)
9. [Limites et perspectives](#9-limites-et-perspectives)

## Répartition dans l'équipe

- **James Wijaya** : analyse des servomoteurs, conception structurelle et analyse mécanique.
- **Mohamed Borhan** : électronique de contrôle et de puissance, contrôle du mouvement des articulations.
- **Mohammed El Ouahabi** : modules d'interaction (capteur ultrason, audio, écran OLED), conception de la tête et organisation de l'intégration électronique.

---

## 1. Conception mécanique

<p align="center"><img src="images/evolution_conception.jpg" width="600"></p>

**Prototype 1**
- Six servomoteurs Hitec HS-422, structure entièrement imprimée en PLA.
- Inspiré du BRAT mais adapté à l'impression 3D : certaines pièces fusionnées pour limiter les fixations, zones épaissies là où le PLA est sollicité, tolérances plus larges aux articulations.
- Les articulations reposaient sur des liaisons plastique, vis et écrou, ce qui donnait du jeu et des oscillations.

**Prototype 2 : architecture hybride PLA + roulements**
- 8 roulements métalliques placés aux articulations où l'alignement est critique (hanches, genoux, chevilles), montés en press-fit dans les pièces imprimées.
- Le but n'était pas de tout renforcer, mais de maîtriser le chemin des efforts et de bien guider les axes.
- Résultat : beaucoup moins de jeu, moins d'oscillations aux genoux, positions plus répétables et moins de contraintes sur les vis.
- Sens d'impression choisi pièce par pièce, 50 vis au lieu de 56, et une semelle accessoire avec patins en caoutchouc pour amortir et stabiliser.

| Prototype 1 | Prototype 2 |
|---|---|
| <img src="images/cao_prototype1.jpg" width="300"> | <img src="images/cao_prototype2.jpg" width="300"> |

## 2. Servomoteurs et analyse des couples

- Caractérisation sur banc d'essai du Hitec HS-422 et du Fitec FS-5106B (courant, couple, comportement sous charge).
- Le Hitec a un comportement stable et prévisible, le Fitec est beaucoup plus sensible au type de sollicitation. Pour comparer les deux, on a introduit un facteur α qui indique la part de la charge réellement reprise par le moteur.
- Calcul des couples maximum à chaque articulation dans les phases critiques de la marche :
  - hanche (Fitec FS-5106B, 0,59 N·m max) : marge confortable
  - genou (Hitec HS-422, 0,37 N·m max) : proche de la limite, c'est le point à améliorer en allégeant le bassin
- Autonomie estimée avec la batterie NiMH 6 V 2 Ah : environ 2 h en marche normale.

## 3. Analyse par éléments finis

- Analyse statique sous Autodesk Inventor sur la hanche, la cuisse et le tibia, avec plusieurs cas de charge (charge uniforme, appui sur une seule jambe).
- Sur le prototype 2, la contrainte max à la hanche est de 11,15 MPa, sous la limite élastique du PLA (facteur de sécurité de 1,8 à 2,2).
- Sur le prototype 1, le point faible était l'arbre et le palonnier du servo (23 MPa en flexion). Avec les roulements, la flexion sur l'arbre disparaît et l'effort est repris par une pièce en PLA, imprimée donc facile à remplacer.

| Prototype 1 | Prototype 2 |
|---|---|
| <img src="images/fea_prototype1.jpg" width="320"> | <img src="images/fea_prototype2.jpg" width="320"> |

## 4. Électronique et PCB

**Alimentation**
- Batterie NiMH 6 V 2 Ah (5 cellules) qui alimente directement les servomoteurs.
- Régulateur LM2596 pour le 5 V (Arduino Mega et ESP32), puis AMS1117 pour le 3,3 V (écran OLED et capteur ultrason).

**Deux microcontrôleurs**
- **Arduino Mega 2560** : commande en temps réel des servos, du capteur et du module audio.
- **ESP32** : Wi-Fi, interface web et écran OLED.
- Ils communiquent en UART à 115 200 bauds, avec une adaptation de niveau par résistances.
- Ce découpage évite que la gestion du Wi-Fi perturbe les signaux PWM des servos.

**PCB**
- Tout a d'abord été validé sur breadboard, jusqu'à la marche complète. Mais avec plus de vingt fils, le câblage devenait lui-même une source de pannes.
- PCB dédié conçu sous **Altium Designer**, fraisé sur la CNC du FabLab, vias réalisés avec des rivets, composants CMS soudés à la main.
- Problèmes rencontrés et corrigés : brochage d'un régulateur, courts-circuits, connexion de la batterie sans connecteur dédié.

| Schéma | Routage | Carte assemblée |
|---|---|---|
| <img src="images/pcb_schematique.jpg" width="260"> | <img src="images/pcb_layout.jpg" width="260"> | <img src="images/pcb_assemble.jpg" width="200"> |

## 5. Code embarqué sur l'Arduino Mega

Code en C++ Arduino ([`code/brat_mega/brat_mega.ino`](code/brat_mega/brat_mega.ino)), écrit sans bibliothèque de robotique (seulement `Servo.h`), organisé en couches :

- **Calibration** : chaque servo a ses propres paramètres pour convertir un angle logique en commande réelle, avec des limites de sécurité.
- **Interpolation** : transitions fluides entre les positions (courbe en S, mise à jour toutes les 20 ms), à vitesse contrôlée en degrés par seconde. Les chevilles, qui font basculer le poids, sont limitées à 80°/s pour garder la marche stable.
- **Machine d'états** : `IDLE`, `WALKING`, `STOPPING`, `ESTOP`, avec des conditions de garde (`armed`, `atNeutral`, `isDuck`, `eStop`). Par exemple, la marche n'est acceptée que si le robot est armé et en position neutre.
- **Poses** : neutre, canard, attaque, canard + attaque.
- **Démarche** : générée par interpolation entre des positions clés (frames).
- **Communication** : un même parseur traite les commandes venant du port USB (pour les tests) ou de l'ESP32 (`Serial1`, 115 200 bauds). Après chaque changement d'état, la Mega renvoie son état réel à l'ESP32.
- **Éditeur de frames** : depuis le moniteur série, on peut modifier une frame de la marche articulation par articulation et voir le résultat en direct sur le robot (`FEDIT`, `FJ`, `FVAL`).

Principales commandes : `START`, `END`, `NEUTRAL`, `WALK` / `WALK=N`, `STOP`, `ESTOP`, `RESET`, `DUCK`, `ATTACK`, `DUCKATTACK`, `SPEED=xx`, `GAIT=yy`, `STATUS`, `HELP`.

<p align="center"><img src="images/machine_etats.jpg" width="500"></p>

**Évolution de la marche**

| Version | Frames | Avance par cycle |
|---|---|---|
| 1 : inspirée du code Lynxmotion | 4 | environ 1 cm |
| 2 : nouveau prototype, transfert de poids | 4 | environ 2,5 cm |
| 3 : robot final avec la tête | 6 | environ 6 cm |

<p align="center"><img src="images/demarche_frames.jpg" width="650"><br><em>Les trois frames de base de la démarche finale (les frames 4 à 6 sont leur miroir pour l'autre jambe)</em></p>

## 6. Interface de pilotage Wi-Fi (ESP32)

Code : [`code/brat_esp32/brat_esp32.ino`](code/brat_esp32/brat_esp32.ino)

- L'ESP32 crée son propre réseau Wi-Fi (`BRAT_ROBOT`). On s'y connecte avec n'importe quel téléphone et on ouvre `192.168.4.1` dans le navigateur, sans application à installer.
- Le serveur web a 4 routes : la page (`/`), l'état du robot en JSON (`/status`, lu toutes les 700 ms), les commandes (`/cmd?c=...`) et les réglages (`/set?param=...`).
- Quatre modes : Test (démarrage, marche, arrêt, pose neutre, arrêt d'urgence), Attaque, Canard et Capteur.
- Les boutons se bloquent selon l'état du robot, et l'arrêt d'urgence est disponible partout.
- Mode clair et sombre, français et anglais, réglage du volume, barre d'état (état du robot et connexion).
- Chaque commande est envoyée à la Mega par la liaison UART (`Serial2` de l'ESP32, GPIO 16 et 17).

| Accueil | Modes |
|---|---|
| <img src="images/interface_accueil.jpg" width="200"> | <img src="images/interface_modes.jpg" width="420"> |

## 7. Tête et modules d'interaction

### Boîtier de la tête

La tête regroupe toute l'électronique embarquée : Arduino Mega, ESP32, DFPlayer Mini, carte d'alimentation et batterie. En façade, on trouve l'écran OLED (le visage) et le capteur ultrason (les yeux).

- Deux pièces en PLA : le corps (110 x 95 x 67 mm, parois de 2 mm) et un couvercle qui porte l'ESP32.
- Première version abandonnée : chaque carte avait son support au fond, mais une fois les câbles branchés tout ne rentrait pas. Plutôt que d'agrandir la tête, l'ESP32 a été déplacé sur le couvercle et la Mega fixée verticalement contre la paroi du fond.
- La batterie, l'élément le plus lourd, est au centre pour limiter les oscillations latérales pendant la marche, dans un compartiment séparé de l'électronique.
- Fixation par vis et écrous (M3 et M2,5) pour pouvoir démonter souvent pendant la mise au point.
- Une grille sur le couvercle sert à la ventilation et laisse passer le son du haut-parleur.

| Première version | Version finale | Couvercle | Tête assemblée |
|---|---|---|---|
| <img src="images/cao_boitier_v1.jpg" width="190"> | <img src="images/cao_boitier.jpg" width="190"> | <img src="images/cao_couvercle.jpg" width="190"> | <img src="images/cao_tete_assemblee.jpg" width="190"> |

### Détection d'obstacles (HC-SR04 v2.0)

- Version à une seule broche de signal, alimentée en 3,3 V, branchée sur la broche 50 de la Mega.
- Quand un obstacle entre dans la zone critique, le robot s'arrête et joue un message d'avertissement.
- Le seuil se règle en temps réel depuis l'interface, et la détection peut être coupée (pratique pour les modes canard et attaque).

### Module audio (DFPlayer Mini)

- Relié au port série **Serial3** de la Mega (broches 14 et 15) à 9600 bauds, avec une résistance de 1 kΩ sur l'entrée RX du module (la Mega sort du 5 V, le module travaille en 3,3 V).
- Sept sons sur la carte microSD : démarrage, extinction, retour au neutre, transition, canard, attaque et avertissement d'obstacle.
- Haut-parleur branché directement sur le DFPlayer, sans amplificateur.

### Écran OLED et expressions

- Afficheur Newhaven NHD-3.12-25664UCW2 (SSD1322, 256 x 64 pixels), piloté par l'ESP32 en SPI 4 fils avec la bibliothèque U8g2 (SCLK 12, MOSI 13, CS 14, DC 27, RES 26).
- Les yeux sont dessinés par le code, ce qui permet de les animer : yeux carrés qui regardent autour et clignent en mode normal (et rebondissent pendant la marche), yeux ovales en mode canard, yeux mi-clos avec « Z Z Z » quand le robot est désarmé, yeux en X pendant l'attaque et l'arrêt d'urgence.
- L'affichage est rafraîchi environ 25 fois par seconde sans bloquer le serveur web.
- L'expression change avec les commandes reçues, en même temps que les sons.

| Visage | Capteur en façade | Pose canard |
|---|---|---|
| <img src="images/visage_oled.jpg" width="220"> | <img src="images/tete_capteur.jpg" width="220"> | <img src="images/pose_canard.jpg" width="260"> |

## 8. Vers une commande en boucle fermée

Le robot marche aujourd'hui en boucle ouverte. Le dernier chapitre du rapport prépare la suite : modèle global du robot en pendule inversé, modèle des servomoteurs à partir des mesures du banc d'essai, et premières bases de la cinématique.

## 9. Limites et perspectives

- Passer à des servomoteurs avec retour de position (type Dynamixel) pour fermer la boucle.
- Ajouter une centrale inertielle (IMU) pour une vraie stabilisation active.
- Plusieurs vitesses de marche stables, nouveaux mouvements (coup de pied, enchaînements).
- PCB version 2 : connecteur batterie, meilleur placement des condensateurs, régulateur à découpage pour le 3,3 V.

---

## Contenu du dépôt

```
docs/     rapport complet du projet (156 pages)
cao/      fichiers Autodesk Inventor du boîtier de la tête et du couvercle
images/   photos, vues CAO, résultats FEA, PCB, interface
code/     code embarqué : brat_mega (Arduino Mega) et brat_esp32 (ESP32 + webpage.h)
```

**Note sur le code :** la version finale du code des modules capteur et audio, ainsi que la page de l'interface (`webpage.h`), n'ont pas été conservées. Ces parties ont été réécrites à partir du rapport (mêmes broches, même protocole `M:` / `D:` entre les deux cartes, mêmes sons) et ajoutées au code d'origine. Elles compilent, mais n'ont pas été retestées sur le robot.

Pour compiler : Arduino IDE avec les bibliothèques **Servo** et **DFRobotDFPlayerMini** (Mega), **U8g2** et le support des cartes **ESP32** (ESP32).

## Ressources externes (non incluses ici)

- Robot de référence : [BRAT de Lynxmotion](https://wiki.lynxmotion.com/info/wiki/lynxmotion/view/ses-v1/ses-v1-robots/ses-v1-bipeds/brat-biped/)
- Bibliothèque DFPlayer : [DFRobot/DFRobotDFPlayerMini](https://github.com/DFRobot/DFRobotDFPlayerMini)
- Bibliothèque écran : [olikraus/u8g2](https://github.com/olikraus/u8g2)
- Datasheets : DFPlayer Mini (DFR0299), HC-SR04 v2.0, Newhaven NHD-3.12-25664UCW2, disponibles sur les sites des fabricants.
- Les fichiers audio ne sont pas mis en ligne à cause de leur licence.

---
Mohammed EL OUAHABI · [LinkedIn](https://www.linkedin.com/in/mohammed-el-ouahabi)
