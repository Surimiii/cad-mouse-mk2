# Guide : flasher et utiliser la CAD Mouse MK2 (Windows)

> Conseil : **flashe et teste l'électronique avant de fermer le boîtier.** Les boutons
> BOOT et RESET du XIAO RP2040 ne sont plus accessibles une fois la base montée, et un
> problème de soudure ou de capteur est bien plus simple à corriger à ce stade.

---

## 1. Ce qu'il faut installer

| Logiciel | Pourquoi | Où |
| --- | --- | --- |
| **VS Code** | Éditeur (déjà installé) | — |
| **Extension PlatformIO IDE** | Compiler et flasher le firmware | VS Code → Extensions → chercher « PlatformIO IDE » |
| **Git** | PlatformIO télécharge la plateforme Seeed avec Git | déjà installé |
| **3DxWare 10** (3Dconnexion) | Pilote qui transforme les mouvements en navigation 3D dans les logiciels de CAO | https://3dconnexion.com/drivers/ → Windows → 3DxWare 10 |

**Aucun autre pilote Windows n'est nécessaire.** Windows 10/11 gère nativement le
mode bootloader du RP2040 (clé USB), le port série et le périphérique HID. Zadig ou
un pilote USB spécifique sont inutiles.

### Réglage Git obligatoire sous Windows (une seule fois)

La plateforme Seeed contient des chemins de fichiers très longs. Sans ce réglage, le
premier build échoue avec `Filename too long` ou `'$GIT_DIR' too big`. Dans un terminal :

```powershell
git config --global core.longpaths true
```

> Les paquets PlatformIO (toolchain, framework, bibliothèques) ont déjà été téléchargés
> dans `C:\Users\jerem\.platformio`. L'extension les réutilisera, le premier build
> sera donc rapide.

---

## 2. Vérifier la configuration avant de compiler

Tout se règle dans [firmware/include/Config.h](firmware/include/Config.h) :

- `POWER_SWITCH_ACTIVE_HIGH = true` : correct pour une carte OCR Lab avec des
  AP22816**A**. À passer à `false` seulement si la carte utilise des AP22816**B** (voir §6).
- `ENABLE_TELEMETRY = false` : à mettre à `true` uniquement pour le réglage (§5).

Et dans [platformio.ini](platformio.ini) : les lignes `usb_vid = 0x256F` et
`usb_pid = 0xC635` font reconnaître la souris par 3DxWare comme une **SpaceMouse
Compact**. Garde-les telles quelles pour utiliser 3DxWare.

---

## 3. Compiler et flasher

### 3.1 Ouvrir le projet

VS Code → *File → Open Folder* → choisir le dossier **racine** `cad-mouse-mk2`
(celui qui contient `platformio.ini`). PlatformIO détecte le projet automatiquement
(icône de fourmi dans la barre latérale, barre d'outils bleue en bas).

### 3.2 Compiler

Barre du bas → **✓ (Build)**, ou dans le terminal :

```powershell
pio run
```

Le résultat doit se terminer par `[SUCCESS]`.

### 3.3 Premier flash : mode bootloader

Un XIAO RP2040 neuf doit être mis en mode bootloader la première fois :

1. Débranche le câble USB.
2. **Maintiens le bouton `B` (BOOT)** du XIAO enfoncé.
3. Branche le câble USB, puis relâche `B`.
4. Un lecteur nommé **`RPI-RP2`** apparaît dans l'explorateur Windows.

Variante si le XIAO est déjà branché : maintiens `B`, appuie brièvement sur `R`
(RESET), relâche `B`.

Puis dans VS Code : barre du bas → **→ (Upload)**, ou :

```powershell
pio run -t upload
```

**Alternative manuelle (glisser-déposer)** : copie le fichier
`.pio\build\seeed_xiao_rp2040\firmware.uf2` sur le lecteur `RPI-RP2`. Le XIAO
redémarre tout seul à la fin de la copie.

### 3.4 Flashs suivants

Une fois notre firmware installé, il suffit de cliquer sur **Upload** : PlatformIO
redémarre le XIAO en bootloader automatiquement via le port série. Si ça échoue
(port introuvable, souris bloquée), refais la manip du §3.3.

---

## 4. Premier démarrage

Juste après le flash ou en branchant la souris, **ne touche pas le bouton** pendant
environ 2 secondes.

| Anneau LED | Signification |
| --- | --- |
| 🔵 Bleu qui tourne | Calibration du point zéro. Ne pas toucher (elle recommence si le bouton bouge) |
| 🟢 Vert fixe | Prête |
| ⚫ Éteint | Veille après 2 min sans usage. Se réveille en bougeant le bouton ou en appuyant sur une touche |
| 🔴 Rouge clignotant | Un capteur ne répond pas (voir §6) |

**Recalibrer à tout moment** : maintiens les **deux boutons latéraux 3 secondes**, sans
toucher au bouton central.

### Lire les messages de diagnostic

VS Code → barre du bas → **🔌 (Serial Monitor)**, ou :

```powershell
pio device monitor -b 115200
```

Au démarrage, la souris affiche `sensors OK, calibrating…` ou un message `ERROR`
indiquant quel capteur est en défaut.

---

## 5. Installer et configurer 3DxWare

1. Installe **3DxWare 10** et accepte l'installation des plugins pour tes logiciels
   (Fusion 360, SolidWorks, FreeCAD, Blender…).
2. Branche la souris. Elle doit apparaître comme **SpaceMouse Compact** dans
   *3Dconnexion Settings* (icône dans la zone de notification).
3. Ouvre un logiciel de CAO et vérifie les 6 axes : avancer/reculer, gauche/droite,
   haut/bas, inclinaisons et rotation.
4. Les 2 boutons latéraux se configurent dans *3Dconnexion Settings → Buttons*
   (par défaut : menu radial et « fit »).

Si un axe part dans le mauvais sens, tu peux soit l'inverser dans 3DxWare
(*Advanced Settings*), soit corriger le signe dans le firmware (`SIGN_AXIS`, §7).

---

## 6. Dépannage

| Symptôme | Cause probable | Solution |
| --- | --- | --- |
| Pas de lecteur `RPI-RP2` | Câble USB « charge seule » ou bouton B relâché trop tôt | Essaie un autre câble (avec données) et refais §3.3 |
| `Filename too long` / `$GIT_DIR too big` au build | Chemins longs Windows | `git config --global core.longpaths true` (§1) |
| Upload : `Please specify upload_port` | XIAO en mode bootloader : PlatformIO ne trouve pas le lecteur `RPI-RP2` tout seul | Copier `.pio\build\seeed_xiao_rp2040\firmware.uf2` sur le lecteur `RPI-RP2`, ou `pio run -t upload --upload-port D:` (lettre du lecteur) |
| Upload : `No such port` / timeout | Firmware planté ou port série absent | Mode bootloader manuel (§3.3) |
| `ERROR … mask=0x7` alors que le XIAO est seul | Normal : aucune carte capteurs branchée | Rien à faire, le test du XIAO est réussi |
| 🔴 Rouge clignotant, LEDs OK | Capteur mal soudé ou connecteur 2×6 mal enfoncé | Lis le moniteur série : `MAG1` = bas, `MAG2` = haut gauche, `MAG3` = haut droite |
| Aucune LED et aucune donnée capteur | Interrupteurs AP22816**B** (commande inversée) | `POWER_SWITCH_ACTIVE_HIGH = false` dans `Config.h`, puis reflasher |
| Souris absente de 3DxWare | Lignes VID/PID absentes, ou Windows a mémorisé l'ancienne identité | Vérifie `platformio.ini`, reflashe. Gestionnaire de périphériques → désinstaller l'appareil → rebrancher |
| La vue dérive lentement | Calibration faite en touchant le bouton | Recalibrer (2 boutons, 3 s) |
| Mouvement saccadé / qui tremble au repos | Zones mortes trop faibles pour ton exemplaire | Voir §7 |

---

## 7. Réglages fins (après montage)

1. Dans `Config.h`, mets `ENABLE_TELEMETRY = true`, puis reflashe.
2. Installe l'extension VS Code **Teleplot** et connecte-la au port COM de la souris à
   115200 bauds. Tu vois les courbes X, Y, Z, Rx, Ry, Rz en direct.
3. **Au repos**, tout doit rester à 0. Si un axe scintille, augmente `DEAD_T` / `DEAD_R`
   ou baisse `ONEEURO_MINCUTOFF_T/R`.
4. **Bouge un seul axe à la fois** :
   - mauvais sens → change le signe dans `SIGN_AXIS` ;
   - trop ou pas assez sensible → ajuste `GAIN_T` / `GAIN_R`.
5. **Diaphonie** (un mouvement en fait bouger un autre, par ex. incliner fait aussi
   translater) : compense avec la matrice `DECOUPLE`, en partant de petites valeurs
   (±0,1 à 0,3). `DECOUPLE[i][j]` ajoute une fraction de l'axe `j` à l'axe `i`
   (ordre : Tx, Ty, Tz, Rx, Ry, Rz).
6. Remets `ENABLE_TELEMETRY = false` et reflashe.

Pour comparer avec le comportement d'origine : `MOTION_LEGACY_FILTER = true`.

Le détail de chaque réglage est aussi dans [firmware/README.md](firmware/README.md).
