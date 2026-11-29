# Kaxus Menu

Menu de mod pour GTA VI (build Xbox Series), lancé sur PC par [vice-runtime](https://github.com/zzeerrzz/vice-runtime) (Victory). L'interface vient de NexusV2, base YimMenuV2 :

- le menu **Nexus**, en liste au style du jeu, à la manette ou au clavier ;
- le **Click UI**, avec une barre latérale et des fenêtres.

Tout ce qui servait à GTA V Online a été retiré : joueurs, réseau, SCAPI, protections, scripts Lua et Cherax.

Le menu est une DLL, `KaxusMenu.dll`. Victory la charge et la dessine par-dessus le jeu. Les actions dans le jeu sont faites côté Victory : c'est le code du menu dans vice-runtime (`crates/victory-gpu/src/mods.rs` et `mods/`), qui lit les options et les commandes de la DLL par son API C. Aucun fichier du jeu n'est inclus, et le menu fonctionne entièrement hors ligne.

## Fonctions

| Catégorie | Contenu |
|---|---|
| Self > General | God Mode ; Never Wanted ; Clean Player / Keep Player Clean ; No Clip comme celui de Yim, avec sa vitesse |
| Self > Weapons | toutes les armes, ou une par groupe |
| Self > Outfit | lire la tenue portée, enlever une pièce, la remettre |
| Vehicle > Spawner | catalogue des véhicules du jeu, avec un aperçu devant le joueur |
| Vehicle > Current | Vehicle God Mode ; Auto Repair ; Repair (pneus compris) ; Flip Upright ; Keep Vehicle Clean ; Bulletproof Tyres |
| Vehicle > Handling | Engine Boost, avec son multiplicateur (vitesse maximale et puissance, de ×1 à ×2) |
| Vehicle > Editor | pièces du véhicule lues en montant dedans, installer ou retirer, teinte |
| Recovery > Money | argent liquide lu dans le jeu ; ajouts de 1 000 à 1 000 000 (plafond de 20 000 relevé) |
| Settings | style d'interface (Nexus ou Click UI), personnalisation, langue |

Vérifié en jeu :
- God Mode ;
- No Clip ;
- argent et plafond relevé ;
- armes ;
- tenue ;
- apparition de véhicules.

Pas encore vérifié en jeu :
- éditeur de véhicule ;
- Repair, Auto Repair et Vehicle God Mode ;
- Clean Player ;
- Flip Upright ;
- pneus ;
- Engine Boost.

Présents dans le menu mais pas encore reliés au jeu (sans effet) :
- Heal ;
- Super Run ;
- World > Time & Weather.

Il reste aussi des pages héritées de NexusV2 (téléportations, véhicules sauvegardés…) qui ne font encore rien dans GTA VI.

## Compiler

Il faut Windows, CMake 3.20 ou plus récent et Visual Studio 18 2026 (C++23). CMake télécharge Dear ImGui et nlohmann/json.

```
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --parallel
```

Fichiers produits :

- `build\sandbox\Release\KaxusMenu.dll` : le menu, pour Victory ;
- `build\sandbox\Release\NexusV2_Sandbox.exe` : le menu seul dans une fenêtre, pour l'essayer hors du jeu ;
- `build\Release\KaxusDllTest.exe` : un hôte qui charge la DLL comme Victory, avec la couche de débogage D3D12.

## Utiliser avec Victory

Dans les variables de lancement de vice-runtime :

```
VICTORY_KAXUS_MENU=<chemin>\KaxusMenu.dll
VICTORY_MODS=1
VICTORY_MODS_NATIVES=<vice-runtime>\victory-natives.txt
```

Inser ouvre le menu ; à la manette, c'est RB + croix droite. Les réglages sont dans `Documents\Kaxus`.

## Bac à sable

`NexusV2_Sandbox.exe` affiche le menu sans le jeu : Inser l'ouvre, F12 enregistre une capture dans `Documents\Kaxus\Screenshots`.

`KAXUS_SANDBOX_SCRIPT` pilote la manette sans clavier ni focus. Exemple : `rb a shot quit`. Les mots sont `up`, `down`, `left`, `right`, `a`, `b`, `x`, `y`, `lb`, `rb`, `insert`, `shot` et `quit`.

## API de la DLL

| Export | Rôle |
|---|---|
| `kaxus_menu_init`, `kaxus_menu_render`, `kaxus_menu_wndproc`, `kaxus_menu_is_open` | démarrage (D3D12), dessin sur le back buffer, messages de la fenêtre, état ouvert |
| `kaxus_menu_gameplay_options` | les cases, en bits : 0 God Mode, 1 Never Wanted, 2 Vehicle God Mode, 3 Repair (une fois), 4 Auto Repair, 5 No Clip, 6 Keep Player Clean, 7 Keep Vehicle Clean, 8 Bulletproof Tyres, 9 Engine Boost ; bits 16-31 : vitesse du No Clip × 1000 |
| `kaxus_menu_gameplay_value` | valeurs par indice (0 : multiplicateur d'Engine Boost) |
| `kaxus_menu_take_command` | file des commandes du menu (24 octets chacune ; numéros dans `sandbox/KaxusFeatures.hpp`) |
| `kaxus_menu_set_list` | listes envoyées par le jeu (armes, pièces du véhicule, tenue, argent) |
| `kaxus_menu_set_vehicle_catalog`, `kaxus_menu_take_vehicle_spawn` | catalogue des véhicules et véhicule demandé |

## Licences

- Le menu : GPL-2.0 (`LICENSE`), comme YimMenuV2 et NexusV2 dont il dérive.
- `GTAVMenuBase/` : MPL-2.0 (`GTAVMenuBase/LICENSE`).
- `src/simpleini/` : SimpleIni, MIT.
- `inc/` : en-têtes du SDK ScriptHookV, utilisés par GTAVMenuBase.
- Dear ImGui et nlohmann/json : MIT, téléchargés à la compilation.
- Polices : celles de NexusV2 (icônes Font Awesome) et Ethnocentric (Typodermic).
