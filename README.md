# KICK LAB

Synthé / processeur de kicks **VST3** (JUCE 8 + C++17 + CMake) pour FL Studio et Ableton Live (Windows).
808, techno, tekno/tribe/hardtek, hardcore/gabber — avec distorsion lourde, compression « intuitive »,
transient shaper, limiteur de sécurité **true-peak**, import de samples, et une mascotte animée.

## Compiler sans rien installer (GitHub Actions)

1. Crée un dépôt sur github.com, envoie **tout le contenu de ce dossier** (y compris `.github/`).
2. Onglet **Actions** → « KICK LAB - Build Windows VST3 » → **Run workflow**.
3. Quand c'est vert, télécharge l'artefact **KICK-LAB-Windows-VST3** (zip) et suis `INSTALL.txt`.
   Si c'est rouge : ouvre l'étape en échec et copie le message d'erreur.

Compiler en local : `cmake -S . -B build -G "Visual Studio 17 2022" -A x64` puis
`cmake --build build --config Release --target KickLab_VST3`.

## État réel de vérification

| Vérifié (Linux/GCC, hors DAW) | Non vérifié |
|---|---|
| Compilation VST3 + Standalone + test | Compilation MSVC / Windows |
| Rendu audio des 4 styles (chute de pitch, queues, DC, NaN) | Chargement dans FL Studio / Ableton |
| Plafond : vrai pic ≤ plafond sur tous les presets et en réglages extrêmes | Écoute / mixage réels |
| Tailles de buffer 64 / 512 / 1024 / 4096 | Interface à l'écran sur Windows (DPI) |
| Import de sample + sauvegarde/restauration de l'état | |
| Rendu de l'interface (captures) | |

Test headless : `cmake -S . -B build-test -DKICKLAB_BUILD_TESTS=ON` puis lancer `KickLabTest`.

## Utilisation

- **Presets 808 / TECHNO / TEKNO / HARD** : chargent un point de départ (tous les boutons bougent).
  Le menu *Style* ajoute un caractère harmonique au corps du kick (automatisable).
- **Generator** : pitch de départ/fin, vitesse de chute, decay (temps pour -60 dB), body, click, noise, sub,
  *Texture* = grain FM, *Synth > Sample* = fondu entre synthé et sample importé. *Key Track* : le kick suit la note MIDI (do = note 60).
- **Transient** : *Attack* / *Sustain* (négatif = adoucit, positif = accentue).
- **Compression simplifiée** : *Glue* (resserre), *Crush* (écrase fort), *Punch* (laisse passer l'attaque),
  *Recovery* (vitesse de retour du son). Le niveau est compensé automatiquement.
- **Destruction** : Soft / Hard / Wavefold / Digital + *Drive* jusqu'à +36 dB, *Bitcrush*.
- **Safe Ceiling** : limiteur true-peak (anticipation ~1,3 ms) réglable de -12 à 0 dB. Désactivé = aucune limite.
- **Import** : WAV / AIFF / FLAC / OGG (glisser-déposer possible). Le sample est mémorisé dans le projet du DAW (max 4 s, mono).
- Tous les paramètres sont automatisables.

## Limites connues

- Monophonique, déclenchement « one-shot » (la fin de note est ignorée) — c'est un kick.
- Le limiteur ajoute ~85 échantillons de latence (compensés par le DAW).
- Pas de gestionnaire de presets utilisateur (utilise celui du DAW), interface de taille fixe.
- JUCE est soumis à sa propre licence : vérifie-la avant toute distribution ou vente.
