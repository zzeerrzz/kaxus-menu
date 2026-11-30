# Intégrer Kaxus Menu dans Victory

Ce dépôt ne contient que l'**interface** du menu (`KaxusMenu.dll`). Ce que le menu fait dans le jeu (god mode, véhicules, armes, argent…) est codé **dans le runtime**, c'est-à-dire dans le module `mods` de [vice-runtime](https://github.com/zzeerrzz/vice-runtime). Les offsets se trouvent là-bas.

Charger la DLL dans un autre Victory (VIctory-NVIDIA, VIctory-MA, foxhound…) affiche le menu, mais aucune option ne fait rien. C'est presque toujours la raison quand « le menu s'ouvre mais rien ne marche ».

## 1. Le bon jeu

Tous les offsets sont des **RVA de `game_scarlett_master.exe` v1.0.2.1** (base préférée `0x140000000` ; on ajoute `0x140000000` pour retrouver l'adresse dans Ghidra). Avec un autre build, ils sont faux.

- SHA-256 de l'exe testé : `e95020b2fa4a721db3df59fdecf75621730ac559d8835252f6c3b658d5a08993`
- Le hook vérifie les octets à l'adresse où il s'installe. Avec un autre exe, le journal dit `mods: not the build the hook was made for, left off`, et rien ne s'active.

Aucun fichier du jeu n'est fourni ici : chacun utilise son propre dump.

## 2. Le plus simple : vice-runtime tel quel

1. Compiler vice-runtime : `cargo build --release --locked -p victory`.
2. Compiler la DLL :
   ```
   cmake -S . -B build -G "Visual Studio 18 2026" -A x64
   cmake --build build --config Release --parallel
   ```
3. Lancer avec ces variables (`launchers\vice-play.ps1 -Game <exe> -Plus '...'`) :
   ```
   VICTORY_KAXUS_MENU=<chemin>\KaxusMenu.dll
   VICTORY_MODS=1
   VICTORY_MODS_NATIVES=<vice-runtime>\victory-natives.txt
   VICTORY_MODS_MODELS=90
   VICTORY_MODS_MODELS_FILE=<dossier>\victory-vehicle-models.txt
   ```
   `VICTORY_MODS_MODELS=90` lit le registre des modèles 90 s après le lancement, une fois le monde chargé. **Sans cette variable, Vehicle > Spawner reste sur « Loading vehicles… ».** La lecture écrit `victory-vehicle-models.txt`. Aux lancements suivants, ce fichier sert de catalogue dès le départ. Autre solution : appuyer une fois sur F7 en jeu, menu fermé.
4. Vérifier dans le journal (`%LOCALAPPDATA%\victory\logs\`) que ces trois lignes y sont :
   - `kaxus menu: DLL loaded (Insert opens it)`
   - `mods: hooked CTheScripts update`
   - `mods: script commands read … commands=74` (ou plus)
   - au bout de 90 s : `mods: models written … vehicles=123`

**La DLL et vice-runtime doivent venir de la même époque** : les numéros de commande ci-dessous doivent concorder des deux côtés. Prenez le `main` des deux dépôts ensemble.

## 3. Porter le menu dans un autre fork de Victory

Il faut copier le code de vice-runtime et brancher trois points.

**Fichiers à copier** (depuis `crates/victory-gpu/src/` de vice-runtime) :
- `kaxus.rs` : chargement de la DLL, dessin, entrées, API C ;
- `mods.rs` et le dossier `mods/` (`actions.rs`, `spawn.rs`, `noclip.rs`, `models.rs`, `trace.rs`, `sampler.rs`) : ce que font les options ;
- `victory-natives.txt` à la racine : les natives par nom, sous la forme `NOM=0xRVA`.

Déclarez ensuite `pub mod kaxus; pub mod mods;` dans `lib.rs`.

**Les trois branchements :**

| Où (dans vice-runtime) | Quoi | Pourquoi |
|---|---|---|
| `victory-hle/src/runtime.rs`, `set_main_image(base)` | `victory_gpu::mods::attach(base);` | Pose le hook de `CTheScripts::Update` (RVA `0xb1ae00`) avant que le jeu ne tourne. Les actions s'exécutent sur le thread des scripts. |
| `victory-gpu/src/host.rs`, juste avant la présentation | `crate::kaxus::draw(&device, queue, &list, &back, (w, h), format, hwnd);` | Dessine le menu sur le back buffer, reçu et rendu en `COPY_DEST`. |
| `victory-hle/src/modules/lifecycle.rs`, procédure de fenêtre | `if victory_gpu::kaxus::window_message(hwnd, msg, wparam, lparam) { return 0; }` | Clavier, souris et manette vont au menu quand il est ouvert. |

**Le hook :** les 16 octets à `base + 0xb1ae00` doivent être `e9 0b 00 00 00` suivis de 11 × `cc` (un `jmp` vers le corps à `0xb1ae10`). `mods::attach` les remplace par `jmp [rip]` vers `mods::update`, qui appelle le corps d'origine puis `pump()`. C'est `pump()` qui lit les commandes de la DLL et appelle les natives.

## 4. L'API de la DLL

Victory résout ces exports par `GetProcAddress`. Ils sont tous `extern "C"` :

| Export | Signature | Rôle |
|---|---|---|
| `kaxus_menu_init` | `int (ID3D12Device*, ID3D12CommandQueue*, HWND, DXGI_FORMAT)` | Une fois, au premier dessin ; 0 = échec. |
| `kaxus_menu_render` | `void (ID3D12GraphicsCommandList*, ID3D12Resource* back, u32 w, u32 h)` | Chaque image. |
| `kaxus_menu_wndproc` | `int (HWND, u32 msg, usize wparam, isize lparam)` | Renvoie 1 si le message est consommé. |
| `kaxus_menu_is_open` | `int ()` | Menu ouvert ou fermé. |
| `kaxus_menu_take_command` | `int (MenuCommand*)` | Une commande en attente ; renvoie 0 quand il n'y en a plus. |
| `kaxus_menu_gameplay_options` | `u32 ()` | Les cases à cocher, en bits. |
| `kaxus_menu_gameplay_value` | `float (int index)` | Les curseurs (moteur, heure…). |
| `kaxus_menu_set_list` | `void (int kind, const ListEntryWire*, usize)` | Listes envoyées par le jeu : armes, pièces, tenue, argent. |
| `kaxus_menu_set_vehicle_catalog` | `void (const VehicleCatalogWire*, usize)` | Catalogue des véhicules. |
| `kaxus_menu_take_vehicle_spawn` | `int (u64* model)` | Véhicule à faire apparaître. |

`MenuCommand` vaut `{ u32 kind; u32 a; u64 b; u64 c; }`. Les numéros de `kind` sont dans `sandbox/KaxusFeatures.hpp` (`CommandKind`) et dans `kaxus.rs` (`command`). Ils doivent rester identiques des deux côtés.

## 5. Les offsets utilisés

Ce sont des RVA de la v1.0.2.1. La liste complète, avec la méthode et le niveau de certitude de chaque entrée, est dans les sources de vice-runtime : `victory-natives.txt` et les constantes en tête de `mods.rs` et de `mods/*.rs`. Une partie des adresses vient de [viper](https://github.com/viper-community/viper) (GPL-3.0), écrit pour le même exe.

| Usage | RVA |
|---|---|
| `CTheScripts::Update` (le hook) / son corps | `0xb1ae00` / `0xb1ae10` |
| Personnage du joueur local (pointeur) | `0xab5_6e38` |
| Handle → entité (peds, véhicules, objets) | `0x35_0170` |
| Entité → handle de script | `0x2a_6520` |
| Composant véhicule du ped (le `CVehicle*` est à +0x898) | `0x4dd_7540` |
| Réparation complète d'un véhicule | `0x1d1_b1c0` |
| Monde ECS / création du composant de santé | `0xab5_6e30` / `0x1a6_1c00` |
| Composant d'apparence du véhicule (éditeur) | `0x4e6_8150` |
| Remettre un véhicule sur ses roues | `0x1cc_8570` |
| Recherche (niveau de recherche) : composant / poser le niveau / maximum | `0xd0_1e10` / `0x236_7480` / `0x582_f080` |
| Registre des objets (armes, argent) | `0xabb_75a0` |
| Inventaire : obtenir / ajouter une arme / ajouter des objets / compter | `0x50a_b0d0` / `0x2ee_4c60` / `0x11f_c930` / `0xd1_5860` |
| Tenues : verrou / recherche / requête | `0x789_5ab8` / `0x277_2490` / `0x279_93d0` |
| Verrou : prendre / rendre | `0x4b40` / `0x4d9_dab0` |
| Création de véhicule : file, vérifications, création | `0x79_20b0`, `0x4ab_8720`, `0x4ab_8800`, `0x528_5ab0`, `0x4ab_8920` |
| Script courant / script par identifiant / adoption d'une entité | `0x4f6_1e80` / `0x4f6_1f30` / `0xcb_5900` |
| Modèles (table de hachage) | `0x76d_5c98` à `0x76d_5cd8` |
| Texte d'un label | `0x10f_bf80` |
| Physique : composant / vitesse | `0x50b_b780` / `0x1e_3b80` |

**Les natives :** les scripts de GTA VI les appellent par leur RVA, pas par un hash (gestionnaire 139 de l'interpréteur `0x143de2550`). `victory-natives.txt` leur donne des noms repris de GTA V et de RDR2, pour la lisibilité. `mods.rs` les appelle avec un contexte construit comme celui de `scrNativeCallContext` : retour à +0, nombre d'arguments à +8, arguments à +0x10. Les identifiants d'entité et les vecteurs occupent deux cases de 8 octets.

## 6. Dépannage

| Le journal dit | Cause |
|---|---|
| `kaxus menu: could not load the DLL` | Mauvais chemin dans `VICTORY_KAXUS_MENU`, ou DLL compilée en Debug. |
| `kaxus menu: export missing` | La DLL et le runtime ne viennent pas de la même version : recompilez les deux. |
| `kaxus menu: init failed` | Voir `Documents\Kaxus\kaxus_menu.log`. |
| `mods: not the build the hook was made for` | L'exe n'est pas la v1.0.2.1 (vérifiez le SHA-256). |
| aucune ligne `mods:` | `VICTORY_MODS=1` manque, ou ce runtime n'a pas le module `mods`. |
| `mods: script commands read commands=0` | `VICTORY_MODS_NATIVES` ne pointe pas vers `victory-natives.txt`. |
| le menu s'ouvre mais rien ne marche | Runtime sans `mods` (voir le point 3). |
| Spawner bloqué sur « Loading vehicles… » | `VICTORY_MODS_MODELS=90` manque : l'ajouter, ou appuyer sur F7 en jeu, menu fermé, puis attendre `mods: models written`. |
