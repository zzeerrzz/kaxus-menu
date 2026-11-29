#pragma once

// ImGuiItem surfaces still without full Nexus native coverage (no side-panel / RB+X).
//
// === CONVERTED (native Nexus) ===
// World/HUD — WorldNative (info window, modifiers, hotkeys)
// World/Teleport — Preset + Saved (Nexus.cpp), General (CommandItems)
// Self/Weapons — SelfNative Ammu-Nation (Self submenu)
// Self/Cosmetic — SelfNative Player Model
// Network/SavedPlayers.cpp — NativeSavedPlayers + Network category
// Network/RandomEvents.cpp — RenderNativeRandomEventsCategory
// Network.cpp — Session Wanted Level, Join (username/RID) groups
// Vehicle/SpawnVehicle.cpp, Vehicle/SavedVehicles.cpp — spawner + saved list (Nexus.cpp)
// Settings/LuaScripts.cpp — script manager (Nexus.cpp)
//
// === REMAINING ===
// Network.cpp — Troll SMS/bodyguard combos, Spoofing multiplex region mask
// Settings/GUISettings.cpp — theme / color tabs
// Settings.cpp — Hotkeys card
// Recovery/Heist/*.cpp — all heist prep/preset/launch/cuts editors
// Recovery/Transactions.cpp — transaction editor
// Recovery/StatEditor.cpp — stat editors
// Vehicle/VehicleEditor.cpp — vehicle mod editor
// Vehicle/SpawnVehicle.cpp, Vehicle/SavedVehicles.cpp — legacy ImGui shells (native path preferred)
// World.cpp ESP — MakeESPCombo/Color/ColorEffects per tab (8 types)
// World/SpawnPed.cpp — full spawn ped browser
// Self/OutfitEditor.cpp — all cosmetic editor groups (10)
// Self/TattooEditor.cpp — tattoo browser