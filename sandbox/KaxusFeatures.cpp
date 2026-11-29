#include "KaxusFeatures.hpp"
#include <imgui.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace Kaxus
{
	namespace
	{
		std::mutex g_QueueLock;
		std::deque<Command> g_Queue;

		std::mutex g_ListLock;
		// One per ListKind (1 to LastList); index 0 unused.
		constexpr int LastList = ListKind::Money;
		std::vector<ListItem> g_Lists[LastList + 1];

		std::mutex g_StateLock;
		std::vector<ListItem> g_TakenOff;
		std::unordered_map<std::uint64_t, bool> g_PartToggled;

		std::string Lower(std::string text)
		{
			std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return text;
		}

		bool Matches(const ListItem& item, const std::string& query)
		{
			return query.empty() || Lower(item.name).find(query) != std::string::npos
				|| Lower(item.group).find(query) != std::string::npos;
		}

		// YimMenuV2's searchable combo (Ammu-Nation): the combo opens a popup with a
		// search field and the matching entries. Returns the index picked, or -1.
		int SearchCombo(const char* id, const char* preview, const std::vector<ListItem>& items, char* search,
			std::size_t searchSize, bool groups)
		{
			int picked = -1;
			const std::string popup = std::string(id) + "popup";
			ImGui::SetNextItemWidth(-1);
			if (ImGui::BeginCombo(id, preview, ImGuiComboFlags_HeightLarge))
				ImGui::EndCombo();
			if (ImGui::IsItemActive() && !ImGui::IsPopupOpen(popup.c_str()))
			{
				ImGui::OpenPopup(popup.c_str());
				std::memset(search, 0, searchSize);
			}
			if (ImGui::BeginPopup(popup.c_str(), ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove))
			{
				ImGui::TextUnformatted("Search:");
				ImGui::SameLine();
				ImGui::SetNextItemWidth(250.f);
				if (ImGui::IsWindowAppearing())
					ImGui::SetKeyboardFocusHere();
				ImGui::InputText("##search", search, searchSize);
				const std::string query = Lower(search);
				ImGui::BeginChild("##entries", {300.f, 320.f});
				std::string group;
				for (int i = 0; i < static_cast<int>(items.size()); ++i)
				{
					const auto& item = items[i];
					if (!Matches(item, query))
						continue;
					if (groups && item.group != group)
					{
						group = item.group;
						ImGui::SeparatorText(group.c_str());
					}
					ImGui::PushID(i);
					if (ImGui::Selectable(item.name.c_str()))
					{
						picked = i;
						ImGui::CloseCurrentPopup();
					}
					ImGui::PopID();
				}
				ImGui::EndChild();
				ImGui::EndPopup();
			}
			return picked;
		}

		int IndexOf(const std::vector<ListItem>& items, std::uint64_t id)
		{
			for (int i = 0; i < static_cast<int>(items.size()); ++i)
				if (items[i].id == id)
					return i;
			return -1;
		}
	}

	int g_Tint[3]{255, 255, 255};

	void Push(std::uint32_t kind, std::uint32_t a, std::uint64_t b, std::uint64_t c)
	{
		std::lock_guard lock(g_QueueLock);
		// Previews replace each other: only the last one matters.
		if (kind == CommandKind::PreviewSet || kind == CommandKind::PreviewClear)
			std::erase_if(g_Queue, [](const Command& q) { return q.kind == CommandKind::PreviewSet || q.kind == CommandKind::PreviewClear; });
		if (g_Queue.size() < 256)
			g_Queue.push_back(Command{kind, a, b, c});
	}

	bool Take(Command& out)
	{
		std::lock_guard lock(g_QueueLock);
		if (g_Queue.empty())
			return false;
		out = g_Queue.front();
		g_Queue.pop_front();
		return true;
	}

	void SetList(int kind, const ListEntryWire* entries, std::size_t count)
	{
		if (kind < 1 || kind > LastList)
			return;
		std::vector<ListItem> list;
		list.reserve(count);
		for (std::size_t i = 0; entries && i < count; ++i)
			list.push_back(ListItem{entries[i].id, entries[i].a, entries[i].b,
				entries[i].name ? entries[i].name : "", entries[i].group ? entries[i].group : ""});
		if (kind == ListKind::VehicleItems)
		{
			// A fresh read of the vehicle replaces what was toggled.
			std::lock_guard state(g_StateLock);
			g_PartToggled.clear();
		}
		std::lock_guard lock(g_ListLock);
		g_Lists[kind] = std::move(list);
	}

	std::vector<ListItem> GetList(int kind)
	{
		if (kind < 1 || kind > LastList)
			return {};
		std::lock_guard lock(g_ListLock);
		return g_Lists[kind];
	}

	std::vector<std::string> Groups(const std::vector<ListItem>& items)
	{
		std::vector<std::string> out;
		for (const auto& item : items)
			if (std::find(out.begin(), out.end(), item.group) == out.end())
				out.push_back(item.group);
		return out;
	}

	void TakeOff(const ListItem& item)
	{
		Push(CommandKind::OutfitStrip, static_cast<std::uint32_t>(item.id));
		std::lock_guard lock(g_StateLock);
		if (std::none_of(g_TakenOff.begin(), g_TakenOff.end(), [&](const ListItem& t) { return t.id == item.id; }))
			g_TakenOff.push_back(item);
	}

	std::vector<ListItem> TakenOff()
	{
		std::lock_guard lock(g_StateLock);
		return g_TakenOff;
	}

	void PutBackOn(std::uint64_t hash)
	{
		std::lock_guard lock(g_StateLock);
		const auto found = std::find_if(g_TakenOff.begin(), g_TakenOff.end(), [&](const ListItem& t) { return t.id == hash; });
		if (found == g_TakenOff.end())
			return;
		Push(CommandKind::OutfitAdd, static_cast<std::uint32_t>(found->id), found->a);
		g_TakenOff.erase(found);
	}

	bool IsPartInstalled(const ListItem& part)
	{
		std::lock_guard lock(g_StateLock);
		if (const auto found = g_PartToggled.find(part.id); found != g_PartToggled.end())
			return found->second;
		return part.b == 1;
	}

	void SetPartInstalled(const ListItem& part, bool installed)
	{
		Push(installed ? CommandKind::VehicleItemAdd : CommandKind::VehicleItemRemove, static_cast<std::uint32_t>(part.id));
		std::lock_guard lock(g_StateLock);
		g_PartToggled[part.id] = installed;
	}

	void ApplyTint()
	{
		const auto c = [](int v) { return static_cast<std::uint32_t>(std::clamp(v, 0, 255)); };
		Push(CommandKind::VehicleTint, c(g_Tint[0]) << 16 | c(g_Tint[1]) << 8 | c(g_Tint[2]));
	}

	void DrawWeaponPicker()
	{
		const auto weapons = GetList(ListKind::Weapons);
		if (weapons.empty())
		{
			ImGui::TextDisabled("Loading the weapon list from the game...");
			return;
		}
		static std::uint64_t selected = 0;
		static char search[64]{};
		const int index = IndexOf(weapons, selected);
		const int picked = SearchCombo("##Weapons", index >= 0 ? weapons[index].name.c_str() : "Select", weapons, search, sizeof(search), true);
		if (picked >= 0)
			selected = weapons[picked].id;
		ImGui::BeginDisabled(index < 0);
		if (ImGui::Button("Give Weapon"))
			Push(CommandKind::GiveWeapon, static_cast<std::uint32_t>(selected));
		ImGui::EndDisabled();
		ImGui::TextDisabled("250 rounds; draw it from the weapon wheel.");
	}

	void DrawClothingPicker()
	{
		const auto items = GetList(ListKind::OutfitItems);
		if (items.empty())
			ImGui::TextDisabled("Read what you wear first.");
		else
		{
			static std::uint64_t selected = 0;
			static char search[64]{};
			const int index = IndexOf(items, selected);
			const int picked = SearchCombo("##Worn", index >= 0 ? items[index].name.c_str() : "Select a piece", items, search, sizeof(search), false);
			if (picked >= 0)
				selected = items[picked].id;
			ImGui::BeginDisabled(index < 0);
			if (ImGui::Button("Take Off", {-1, 30}))
				TakeOff(items[index]);
			ImGui::EndDisabled();
		}
		const auto removed = TakenOff();
		if (removed.empty())
			return;
		ImGui::Spacing();
		ImGui::TextUnformatted("Taken off");
		static std::uint64_t back = 0;
		static char backSearch[64]{};
		const int backIndex = IndexOf(removed, back);
		const int backPicked = SearchCombo("##Removed", backIndex >= 0 ? removed[backIndex].name.c_str() : "Select a piece", removed, backSearch, sizeof(backSearch), false);
		if (backPicked >= 0)
			back = removed[backPicked].id;
		ImGui::BeginDisabled(backIndex < 0);
		if (ImGui::Button("Put Back On", {-1, 30}))
			PutBackOn(back);
		ImGui::EndDisabled();
	}

	void DrawTintPicker()
	{
		float colour[3]{g_Tint[0] / 255.f, g_Tint[1] / 255.f, g_Tint[2] / 255.f};
		ImGui::SetNextItemWidth(-1);
		if (ImGui::ColorEdit3("##Tint", colour))
			for (int i = 0; i < 3; ++i)
				g_Tint[i] = static_cast<int>(colour[i] * 255.f + 0.5f);
		if (ImGui::Button("Apply Tint", {-1, 30}))
			ApplyTint();
	}

	void DrawPartPicker()
	{
		const auto parts = GetList(ListKind::VehicleItems);
		if (parts.empty())
		{
			ImGui::TextDisabled("Get in a vehicle: its parts are read by themselves.");
			return;
		}
		static std::uint64_t selected = 0;
		static char search[64]{};
		const int index = IndexOf(parts, selected);
		std::string preview = "Select a part";
		if (index >= 0)
			preview = parts[index].name + (IsPartInstalled(parts[index]) ? "  (installed)" : "");
		const int picked = SearchCombo("##Parts", preview.c_str(), parts, search, sizeof(search), true);
		if (picked >= 0)
			selected = parts[picked].id;
		ImGui::BeginDisabled(index < 0);
		if (ImGui::Button("Install", {120, 30}))
			SetPartInstalled(parts[index], true);
		ImGui::SameLine();
		if (ImGui::Button("Remove", {120, 30}))
			SetPartInstalled(parts[index], false);
		ImGui::EndDisabled();
	}

	std::string MoneyLabel(std::uint64_t amount)
	{
		std::string digits = std::to_string(amount);
		for (int at = static_cast<int>(digits.size()) - 3; at > 0; at -= 3)
			digits.insert(static_cast<size_t>(at), ",");
		return "Add $" + digits;
	}

	std::string CashLine()
	{
		const auto money = GetList(ListKind::Money);
		return money.empty() ? std::string("Cash: not read yet") : money.front().name;
	}
}
