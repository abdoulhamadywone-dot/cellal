# CELLAL — égaliseur intelligent

Made By **Diagnostic Music (Khus)** · version 1.0.1 · VST3 32 et 64 bits (Cubase 5 et plus récents)

*Cellal* veut dire « santé » en pulaar : CELLAL soigne le son. Il réunit dans un seul effet tout ce
qu'explique la vidéo « EQ : le guide ultime » : les trois missions de l'égaliseur (**hygiène**,
**hiérarchie**, **esthétique**), les grandes familles d'EQ, les EQ dynamiques et intelligents,
et un **effet magique** en plus.

## Dans Cubase 5
Insert de la piste > **EQ** > **CELLAL** (ou « Diagnostic Music »). S'il n'apparaît pas :
Périphériques > Informations sur les plug-ins > Mettre à jour.

## L'écran
- **Analyseur** : gris = le son avant CELLAL, ambre = après, turquoise = le side-chain.
- **Courbe** : un point coloré par bande. Glisser = fréquence et gain · molette = largeur (Q) ·
  double-clic sur un point = remettre à zéro · double-clic dans le vide = nouvelle bande ·
  clic droit = type, stéréo/Mid/Side, dynamique, écoute · Alt + clic = écouter la bande seule.
- **Zones** : CELLAL montre en direct les zones qui posent problème : Grondement, Proximité,
  Boue, Nasal/boîte, Dureté, Sifflantes, et ce qui manque (Présence ↓, Air ↓).
- **Barres qui descendent du haut** : les résonances que le Lissage est en train de couper.
- **Oreilles** : cache l'écran pour régler à l'oreille, pas avec les yeux (le conseil de la fin de la vidéo).

## Les 8 bandes
Chaque bande : allumer/éteindre, **type** (Cloche, Plateau grave, Plateau aigu, Coupe-bas,
Coupe-haut, Encoche, Passe-bande, Tilt, Tilt plat, Passe-tout), **pente** des coupe-bas/haut
(6 à 48 dB/octave), **Stéréo / Mid / Side**, **Fréquence**, **Gain**, **Q** (large = musical,
étroit = chirurgie) et **Dynamique** : la correction n'agit que lorsque la zone dépasse
(une sifflante, une résonance) — 0 % = EQ fixe, 100 % = entièrement dynamique.
**Écoute** : n'entendre que la zone de la bande, pour trouver la fréquence qui gêne.

## Caractère (les familles d'EQ)
- **Moderne** : courbes exactes, transparentes (EQ numérique propre).
- **Chaleur N** : boosts larges et généreux, couleur de transformateur (esprit Neve 1073).
- **Punch A** : Q proportionnel, plus on pousse, plus la bande se resserre (esprit API 550).
- **Précision E** : Q constant et exact (esprit SSL 4000 E).
- **Douceur P** : courbes passives très larges ; un plateau grave poussé creuse juste au-dessus,
  couleur de lampe (esprit Pultec).
Le bouton **Couleur** dose la signature harmonique du caractère (sans repliement).

## Assistant Perfect
Lancez la lecture, choisissez la **source** (voix chantée, rap, parlée, instrument, beat/mix),
cliquez **Analyser & corriger** : CELLAL écoute 8 secondes, écrit le **diagnostic** et règle
les bandes tout seul :
coupe-bas posé sous la note la plus grave, ronflette 50/60 Hz (encoches), effet de proximité,
boue, son nasal/boîte, résonances, dureté (dynamique), sifflantes (dé-esseur dynamique),
souffle (coupe-haut seulement s'il dépasse la voix), manque de présence ou d'air.
**Intensité** dose les corrections ; **Annuler** remet l'EQ comme avant.

## Magie & sortie
- **Magie** : l'effet magique, un seul bouton : graves ronds sans boum (astuce Pultec), moins de
  boue, présence douce, air soyeux fait de vraies harmoniques, lissage des résonances, un peu de couleur.
- **Lissage** : coupe automatiquement les résonances qui sonnent, seulement quand elles sonnent.
- **Démasquage** : mettez CELLAL sur le beat et envoyez la voix dans son side-chain
  (Cubase 5 : bouton side-chain de la fenêtre du plug-in, puis un envoi de la piste voix vers
  « CELLAL – Side-Chain »). Le beat recule seulement là où la voix chante, et seulement quand elle chante.
- **Couleur**, **Sortie**, **Gain auto** (même volume quoi que fasse l'EQ, pour juger le son et pas le niveau).

## Comparer, préréglages, taille, langue
A / B gardent deux réglages ; « A ⇄ B » copie vers l'autre. 13 préréglages (voix chantée,
rap, afro, parlée, chœurs, beat, kick, basse, caisse claire 476 Hz, guitare, master, magie).
**Taille** : 70 à 120 %. **Langue** : français, anglais, pulaar, arabe.
Corriger un mot en pulaar : menu Démarrer > CELLAL > « Textes de l'interface », ouvrir
`ff.json` avec le Bloc-notes, changer le texte de droite, enregistrer, rouvrir CELLAL.

## Hors ligne et mises à jour
CELLAL fonctionne entièrement sans Internet (l'Assistant Perfect calcule tout sur l'ordinateur).
Seule exception : quand l'ordinateur est connecté, il regarde sur GitHub
(github.com/abdoulhamadywone-dot/cellal) s'il existe une nouvelle version, au plus une fois par
heure. Le bouton en bas à gauche affiche « À jour », « hors ligne » ou « Nouvelle version » :
un clic télécharge l'installateur (vérifié par somme de contrôle SHA-256) et l'ouvre.
Fermez Cubase avant de cliquer sur Suivant. Clic sur le bouton : vérifier maintenant,
vérification automatique oui/non, page de la version.

## Technique
Latence 0. Filtres à variables d'état (stables même quand ils bougent : aucun clic), réponse
affichée = réponse exacte. Tout bouton qui bouge glisse en douceur.
