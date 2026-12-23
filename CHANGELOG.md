# Changelog Glued

## 1.2.6 (23 déc. 2026)
- Attack recalé sur The Glue (mesure Klone) : sur un son tenu, Glued compressait trop quand l'attaque est lente (30 ms : 7,0 dB de réduction au lieu de 6,2 ; 10 ms : 7,8 au lieu de 7,3). La charge du compresseur va maintenant plus vite quand le signal dépasse beaucoup, comme sur The Glue, et chaque cran d'Attack a été recalé : niveau à 0,1 dB près et temps d'attaque identiques sur tous les crans.
- Pente et Range réajustés en conséquence : Threshold à 0,15 dB près sur toute la course, Release inchangé.

## 1.2.5 (23 déc. 2026)
- Coude du compresseur recalé sur The Glue (mesure Klone) : Glued commençait à compresser un peu avant le seuil. Le coude est maintenant net en bas, comme sur The Glue : rien sous le début du coude, puis une entrée progressive. Écart de 0,1 dB au plus sur toute la course du Threshold.
- Relâchement aux petites valeurs de Range recalé du même coup : à Range 5 à 16 dB, il est à 1 ms près celui de The Glue (jusqu'à 10 ms d'écart en 1.2.4).
- Ratios 2:1 et 10:1, Attack et Release inchangés à l'écoute (même niveau, mêmes temps).

## 1.2.4 (23 déc. 2026)
- Range recalé sur The Glue (mesure Klone) : aux petites valeurs, Glued limitait la réduction trop tôt (Range 2 dB : 1,9 dB au lieu de 1,1). Le plafond réel suit maintenant celui de The Glue (valeur affichée - 0,8 dB, plafond plus franc) : écart de 0,1 dB au plus de 2 à 82 dB, attaque et relâchement inchangés aux grandes valeurs.

## 1.2.3 (22 déc. 2026)
- Distorsion sous compression recalée sur The Glue (mesure Klone) : avec les temps d'attaque et de relâchement justes, la distorsion de The Glue vient toute de l'ondulation du gain. L'harmonique 2 ajoutée en 1.1.0 la rendait 2 à 5 dB trop forte : elle est retirée. Écart avec The Glue maintenant de 0,3 dB au plus, sur toute la course du Threshold et tous les crans de Release.

## 1.2.2 (22 déc. 2026)
- Vu-mètre de compression dans le sens de The Glue : 0 dB à gauche (aiguille au repos à gauche), 20 dB à droite, échelle linéaire graduée 0 / 4 / 8 / 12 / 16 / 20, zone rouge de 16 à 20 dB.

## 1.2.1 (22 déc. 2026)
- Ratio recalé sur The Glue (mesure Klone) : sur The Glue, le seuil réel dépend du ratio. À réglages égaux, 2:1 compresse plus que 4:1 et 10:1 un peu moins (-10,1 / -8,2 / -7,3 dB au lieu de -5,4 / -8,3 / -10,0). Les presets en 2:1 compressent donc nettement plus qu'avant.

## 1.2.0 (22 déc. 2026)
- Attack et Release recalés cran par cran sur The Glue, mesurés avec Klone. Le relâchement était 2 à 2,5 fois trop lent (Release 0,6 s : retour en 220 ms au lieu de 513 ms) et les attaques longues 2 fois trop lentes. Les 7 crans d'Attack, les 6 crans de Release et le mode Auto tombent maintenant à la milliseconde près.
- Courbe de compression réajustée avec ces nouveaux temps : moins de 0,11 dB d'écart avec The Glue sur toute la course du Threshold.
- Nouveau réglage DC Block (menu Settings), coupé par défaut comme sur The Glue. Le filtre anti-continu de 2 Hz, toujours actif avant, retirait l'infra-grave : sur une DI de guitare, l'écart avec The Glue passe de -18,8 à -46,5 dB au repos, et de -12,3 à -33,4 dB en compression.
- Release par défaut sur 0,6 s, comme The Glue.

## 1.1.0 (22 déc. 2026)
- Courbe de compression recalée sur The Glue d'après la comparaison Klone : coude plus net (2:1, 4:1 et 10:1), seuil effectif relevé de 0,75 dB. Glued ne compresse plus trop tôt ni trop fort : moins de 0,1 dB d'écart sur toute la course du Threshold.
- Couleur de VCA : une harmonique 2 apparaît avec la réduction de gain et grandit avec elle, comme sur The Glue (rien sans compression).
- Réglages de départ alignés sur The Glue : Threshold 0 dB, Attack 1 ms, Release 0,4 s. Un nouveau Glued ne touche plus le son tant qu'on ne baisse pas le Threshold. Les projets existants gardent leurs réglages.
- Threshold et Makeup glissent plus doucement quand on les tourne vite (environ 80 et 65 ms, comme The Glue).
- Suréchantillonnage 4X : latence de 58 échantillons comme The Glue (71 avant), aigus toujours plats jusqu'à 20 kHz.

## 1.0.1 (20 déc. 2026)
- Nom de fabricant « Nine Hands DSP » au lieu de « NINE HANDS | DSP » : REAPER range désormais le plugin dans le dossier « Nine Hands DSP » (il coupait l'ancien nom au « | » et affichait « NINE HANDS »). Les projets existants retrouvent le plugin normalement.

## 1.0.0 (20 déc. 2026)
- Premier compresseur de bus NINE HANDS | DSP à rétroaction : Threshold, Makeup, Ratio 2:1 / 4:1 / 10:1, Attack 0,01 à 30 ms, Release 0,1 à 1,2 s et Auto, Range, Mix, Low Cut du détecteur, Stereo Link.
- Range agit dans la boucle de commande : il plafonne la réduction et adoucit l'attaque.
- Peak Clip (plafond -0,5 dBFS), entrée sidechain externe (entrées 3/4), comparaison A / B.
- Suréchantillonnage OFF / 2X / 4X / 8X / 16X, bascule sans clic, latence annoncée au DAW.
- Façade verticale graphite, accent menthe, vu-mètre à aiguille de réduction de gain, touches à biseau doux.
- 13 presets, MIDI Learn sur tous les réglages (aucun CC par défaut), tailles 60 / 75 / 100 %, Glow 25 à 100 %.
