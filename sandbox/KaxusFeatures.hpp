#pragma once
// The menu's link to the game through Victory (KaxusMenu.dll):
// - commands the menu queues (preview, weapons, vehicle editor, outfit), taken by
//   Victory on a script thread (kaxus_menu_take_command);
// - lists Victory sends (weapons, the vehicle's custom items, the outfit worn)
//   (kaxus_menu_set_list);
// - what both UIs show of them: the Click UI's groups (ImGui, laid out as YimMenuV2's
//   pages) and the Nexus UI's native options (Nexus.cpp reads the same lists).
// Numbers match victory-gpu/src/kaxus.rs (`command`, `list`).
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace Kaxus
{
	struct Command
	{
		std::uint32_t kind;
		std::uint32_t a;
		std::uint64_t b;
		std::uint64_t c;
	};
	static_assert(sizeof(Command) == 24);

	struct ListEntryWire
	{
		std::uint64_t id;
		std::uint32_t a;
		std::uint32_t b;
		const char* name;
		const char* group;
	};
	static_assert(sizeof(ListEntryWire) == 32);

	struct ListItem
	{
		std::uint64_t id;
		std::uint32_t a;
		std::uint32_t b;
		std::string name;
		std::string group;
	};

	namespace CommandKind
	{
		constexpr std::uint32_t PreviewSet = 1;
		constexpr std::uint32_t PreviewClear = 2;
		constexpr std::uint32_t GiveWeapon = 10;
		constexpr std::uint32_t GiveAllWeapons = 11;
		constexpr std::uint32_t VehicleRefresh = 20;
		constexpr std::uint32_t VehicleItemAdd = 21;
		constexpr std::uint32_t VehicleItemRemove = 22;
		constexpr std::uint32_t VehicleTint = 23;
		constexpr std::uint32_t OutfitRefresh = 30;
		constexpr std::uint32_t OutfitStrip = 31;
		constexpr std::uint32_t OutfitVariant = 32;
		constexpr std::uint32_t OutfitAdd = 33; // a = item hash, b = variant (hash)
		constexpr std::uint32_t MoneyRefresh = 40;
		constexpr std::uint32_t GiveMoney = 41; // b = amount (dollars)
		constexpr std::uint32_t VehicleFlip = 24;  // the current vehicle back on its wheels
		constexpr std::uint32_t PlayerClean = 50;  // blood, dirt and wetness off, once
	}

	// Values Victory reads by index (kaxus_menu_gameplay_value), as victory-gpu/src/kaxus.rs `value`.
	namespace ValueIndex
	{
		constexpr int EngineMultiplier = 0;
	}

	namespace ListKind
	{
		constexpr int Weapons = 1;      // id = hash, a = group order, group
		constexpr int VehicleItems = 2; // id = hash, a = slot, b = installed (0/1, 2 unknown), group
		constexpr int OutfitItems = 3;  // id = hash, a = variant (a hash)
		constexpr int Money = 4;        // one entry: id = cash held, name = "Cash: $N"
	}

	// Recovery > Money: the amounts the menu offers, and the cash line both UIs show.
	inline constexpr std::uint64_t MoneyAmounts[] = {1'000, 10'000, 100'000, 1'000'000};
	std::string MoneyLabel(std::uint64_t amount); // "Add $10,000"
	std::string CashLine();

	void Push(std::uint32_t kind, std::uint32_t a = 0, std::uint64_t b = 0, std::uint64_t c = 0);
	bool Take(Command& out);
	void SetList(int kind, const ListEntryWire* entries, std::size_t count);
	std::vector<ListItem> GetList(int kind);
	// The group names of a list, in the list's order.
	std::vector<std::string> Groups(const std::vector<ListItem>& items);

	// Actions shared by both UIs.
	void TakeOff(const ListItem& item);         // remembered, to put it back on
	std::vector<ListItem> TakenOff();
	void PutBackOn(std::uint64_t hash);
	// The vehicle editor's view of a part: installed as read, or as toggled since.
	bool IsPartInstalled(const ListItem& part);
	void SetPartInstalled(const ListItem& part, bool installed);
	extern int g_Tint[3];
	void ApplyTint();

	// Click UI group bodies (ImGuiItem), as YimMenuV2's Ammu-Nation / Clothing groups.
	void DrawWeaponPicker();
	void DrawClothingPicker();
	void DrawTintPicker();
	void DrawPartPicker();
}
