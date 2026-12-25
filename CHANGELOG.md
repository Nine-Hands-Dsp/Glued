# Changelog Glued

## 1.3.1 (25 déc. 2026)
- Une taille de fenêtre changée à la main (menu Plugin Size ou coin tiré à la souris) vaut tant que la session est ouverte, même si la fenêtre est fermée puis rouverte. Elle n'est plus enregistrée : à la réouverture du projet, la fenêtre est à la taille par défaut.

## 1.3.0 (25 déc. 2026)
- La fenêtre s'ouvre tout de suite à la bonne taille : la taille par défaut choisie, jamais une autre avant.
- Une taille changée dans une fenêtre (menu Plugin Size ou coin tiré à la souris) est gardée, à la taille exacte, et enregistrée avec le projet.
- Default Size : une taille par défaut pour ce plugin (This Plugin) ou pour tous les plugins NINE HANDS | DSP (All My Plugins). Le dernier choix gagne : il s'applique à toutes les fenêtres, dans tous les projets.
- Un preset rappelé ou une annulation ne change jamais la taille d'une fenêtre.

## 1.2.7 (25 déc. 2026)
- Barre de presets : les flèches ◀ ▶ restent toujours affichées, même pendant un réglage, et un clic agit aussi à ce moment-là.
- Le menu des presets s'ouvre centré sur la barre.
- L'écran des presets n'est plus jamais vide.
- Taille par défaut de la fenêtre : elle est gardée dans tous les cas (projet rouvert, chaîne ou preset rappelé), et les fenêtres déjà ouvertes la suivent.
- Les presets enregistrés apparaissent maintenant dans la fenêtre de chargement, y compris ceux enregistrés avant.
- Menus communs avec une majuscule à chaque mot.

## 1.2.6 (23 déc. 2026)
- Attack : compression moins forte avec les attaques lentes sur un son tenu, et chaque cran d'Attack est plus juste.
- Pente et Range réajustés en conséquence : Threshold à 0,15 dB près sur toute la course, Release inchangé.

## 1.2.5 (23 déc. 2026)
- Coude du compresseur : la compression ne commence plus avant le seuil, puis entre progressivement.
- Relâchement plus juste aux petites valeurs de Range (5 à 16 dB).
- Ratios 2:1 et 10:1, Attack et Release inchangés à l'écoute (même niveau, mêmes temps).

## 1.2.4 (23 déc. 2026)
- Range : aux petites valeurs, la réduction n'est plus limitée trop tôt ; plafond plus franc.

## 1.2.3 (22 déc. 2026)
- Distorsion sous compression plus faible : l'harmonique 2 ajoutée en 1.1.0 est retirée.

## 1.2.2 (22 déc. 2026)
- Vu-mètre de compression : 0 dB à gauche (aiguille au repos à gauche), 20 dB à droite, échelle linéaire graduée 0 / 4 / 8 / 12 / 16 / 20, zone rouge de 16 à 20 dB.

## 1.2.1 (22 déc. 2026)
- Ratio : le seuil réel dépend maintenant du ratio ; les presets en 2:1 compressent nettement plus qu'avant.

## 1.2.0 (22 déc. 2026)
- Attack et Release : relâchement 2 à 2,5 fois plus rapide, attaques longues 2 fois plus rapides ; les 7 crans d'Attack, les 6 crans de Release et le mode Auto sont plus justes.
- Courbe de compression réajustée avec ces nouveaux temps.
- Nouveau réglage DC Block (menu Settings), coupé par défaut : l'infra-grave n'est plus retiré.
- Release par défaut sur 0,6 s.

## 1.1.0 (22 déc. 2026)
- Courbe de compression : coude plus net (2:1, 4:1 et 10:1), Glued ne compresse plus trop tôt ni trop fort.
- Couleur de VCA : une harmonique 2 apparaît avec la réduction de gain et grandit avec elle (rien sans compression).
- Réglages de départ : Threshold 0 dB, Attack 1 ms, Release 0,4 s. Un nouveau Glued ne touche plus le son tant qu'on ne baisse pas le Threshold. Les projets existants gardent leurs réglages.
- Threshold et Makeup glissent plus doucement quand on les tourne vite.
- Suréchantillonnage 4X : latence réduite (58 échantillons au lieu de 71), aigus toujours plats jusqu'à 20 kHz.

## 1.0.1 (20 déc. 2026)
- Nom de fabricant « Nine Hands DSP » au lieu de « NINE HANDS | DSP » : REAPER range désormais le plugin dans le dossier « Nine Hands DSP » (il coupait l'ancien nom au « | » et affichait « NINE HANDS »). Les projets existants retrouvent le plugin normalement.

## 1.0.0 (20 déc. 2026)
- Premier compresseur de bus NINE HANDS | DSP à rétroaction : Threshold, Makeup, Ratio 2:1 / 4:1 / 10:1, Attack 0,01 à 30 ms, Release 0,1 à 1,2 s et Auto, Range, Mix, Low Cut du détecteur, Stereo Link.
- Range agit dans la boucle de commande : il plafonne la réduction et adoucit l'attaque.
- Peak Clip (plafond -0,5 dBFS), entrée sidechain externe (entrées 3/4), comparaison A / B.
- Suréchantillonnage OFF / 2X / 4X / 8X / 16X, bascule sans clic, latence annoncée au DAW.
- Façade verticale graphite, accent menthe, vu-mètre à aiguille de réduction de gain, touches à biseau doux.
- 13 presets, MIDI Learn sur tous les réglages (aucun CC par défaut), tailles 60 / 75 / 100 %, Glow 25 à 100 %.
