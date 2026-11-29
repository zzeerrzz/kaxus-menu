#include "Sandbox.hpp"
#include <algorithm>
#include <atomic>
#include "core/commands/BoolCommand.hpp"
#include "core/commands/FloatCommand.hpp"
#include "core/commands/IntCommand.hpp"
#include "core/commands/ListCommand.hpp"
#include "core/frontend/manager/UIManager.hpp"
#include "core/frontend/manager/styles/ThemeSettings.hpp"
#include "core/frontend/manager/styles/Themes.hpp"
#include "core/renderer/Renderer.hpp"
#include "core/renderer/TextureManager.hpp"
#include "game/frontend/GUI.hpp"
#include "game/frontend/Menu.hpp"
#include "game/frontend/items/Items.hpp"
#include "game/frontend/submenus/Settings/GUISettings.hpp"
#include "game/frontend/submenus/Vehicle/SpawnVehicle.hpp"
#include "kaxus/NativeShim.hpp"
#include "KaxusFeatures.hpp"
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <vector>

namespace Nexus::Features
{
    extern ListCommand _StyleSelector;
}

namespace
{
    using namespace Nexus;

    // The menu's options. Their effect in GTA VI comes with the Victory bridge;
    // here they only hold their state, as NexusV2's commands do.
    BoolCommand godMode("godmode", "God Mode", "Take no damage.", false);
    BoolCommand neverWanted("neverwanted", "Never Wanted", "Keep the wanted level at zero.", false);
    BoolCommand superRun("superrun", "Super Run", "Run much faster on foot.", false);
    FloatCommand runSpeed("runspeed", "Run Speed", "How much faster Super Run makes you.", 1.0f, 5.0f, 1.5f);
    BoolCommand spawnInside("spawninside", "Spawn Inside", "Put the player in the vehicle once it is made.", true);
    BoolCommand vehicleGodMode("vehiclegodmode", "Vehicle God Mode", "The current vehicle takes no damage.", false);
    BoolCommand autoRepair("autorepair", "Auto Repair", "Repair the current vehicle as soon as it is damaged.", false);
    // As YimMenuV2's Self > Movement > No Clip (its speed range and default).
    BoolCommand noclip("noclip", "No Clip", "Fly through the map where the camera looks: left stick or movement keys, Space / Shift or right trigger up, Ctrl or left trigger down.", false);
    FloatCommand noclipSpeed("noclipspeed", "Speed", "How fast the no clip flies.", 0.1f, 2.0f, 0.14f);
    // As YimMenuV2's Self > Clean Player / Keep Player Clean.
    BoolCommand keepClean("keepclean", "Keep Player Clean", "Blood, dirt and wetness kept off the character.", false);
    // Vehicle > Current.
    BoolCommand keepVehicleClean("keepvehicleclean", "Keep Vehicle Clean", "The current vehicle stays clean.", false);
    BoolCommand bulletproofTyres("bulletprooftyres", "Bulletproof Tyres", "The current vehicle's tyres cannot burst.", false);
    // As YimMenuV2's Vehicle > Handling > General (GTA VI: the game's top speed and pull modifier).
    BoolCommand engineBoost("engineboost", "Engine Boost", "More top speed and pull for the current vehicle.", false);
    FloatCommand engineMultiplier("enginemultiplier", "Engine Multiplier", "x1 = stock, x2 = twice the top speed and pull.", 1.0f, 2.0f, 1.5f);
    // Repair asked from the menu (render thread), taken once by Victory's script pump.
    std::atomic<bool> repairRequested{false};
    IntCommand clockHour("clockhour", "Hour", "Set the time of day.", 0, 23, 12);
    ListCommand weather("weather", "Weather", "Set the weather.",
        {{0, "Clear"}, {1, "Clouds"}, {2, "Rain"}, {3, "Thunder"}, {4, "Fog"}}, 0);

    bool reloadFonts = false;
    bool hosted = false;

    // KAXUS_SANDBOX_SCRIPT="rb down a shot b shot ...": a test run with no keyboard
    // focus needed. Each word presses a pad button (up down left right a b x y lb rb),
    // takes a screenshot (shot, the F12 path) or toggles the menu (insert), then
    // waits 0.3 s; "quit" closes the sandbox.
    void RunScript()
    {
        static std::vector<std::string> words = [] {
            std::vector<std::string> out;
            if (const char* text = std::getenv("KAXUS_SANDBOX_SCRIPT"))
            {
                std::string word;
                for (const char* c = text;; ++c)
                {
                    if (*c == ' ' || *c == 0)
                    {
                        if (!word.empty())
                            out.push_back(word);
                        word.clear();
                        if (*c == 0)
                            break;
                    }
                    else
                        word += *c;
                }
            }
            return out;
        }();
        static size_t next = 0;
        static double heldUntil = 0.0;
        static double nextAt = 2.0; // let the menu settle (GTAVMenuBase waits ~1 s before pad input)
        static ImGuiKey held = ImGuiKey_None;
        auto& io = ImGui::GetIO();
        const double now = ImGui::GetTime();
        if (held != ImGuiKey_None && now >= heldUntil)
        {
            io.AddKeyEvent(held, false);
            held = ImGuiKey_None;
        }
        if (next >= words.size() || held != ImGuiKey_None || now < nextAt)
            return;
        nextAt = now + 0.30;
        heldUntil = now + 0.08;
        const std::string& word = words[next++];
        static const std::unordered_map<std::string, ImGuiKey> keys{
            {"up", ImGuiKey_GamepadDpadUp}, {"down", ImGuiKey_GamepadDpadDown},
            {"left", ImGuiKey_GamepadDpadLeft}, {"right", ImGuiKey_GamepadDpadRight},
            {"a", ImGuiKey_GamepadFaceDown}, {"b", ImGuiKey_GamepadFaceRight},
            {"x", ImGuiKey_GamepadFaceLeft}, {"y", ImGuiKey_GamepadFaceUp},
            {"lb", ImGuiKey_GamepadL1}, {"rb", ImGuiKey_GamepadR1},
            {"shot", ImGuiKey_F12}, {"insert", ImGuiKey_Insert}};
        if (word == "quit")
            PostQuitMessage(0);
        else if (const auto found = keys.find(word); found != keys.end())
        {
            io.AddKeyEvent(found->second, true);
            held = found->second;
        }
    }

    std::shared_ptr<Submenu> BuildSelf()
    {
        auto self = std::make_shared<Submenu>("Self", "\xef\x80\x87");
        auto general = std::make_shared<Category>("General");
        auto player = std::make_shared<Group>("Player");
        player->AddItem(std::make_shared<BoolCommandItem>("godmode"_J));
        player->AddItem(std::make_shared<BoolCommandItem>("neverwanted"_J));
        player->AddItem(std::make_shared<Button>("Heal", [] {}, ImVec2{}, "Refill health and armour."));
        player->AddItem(std::make_shared<Button>("Clean Player", [] { Kaxus::Push(Kaxus::CommandKind::PlayerClean); }, ImVec2{},
            "Wash blood, dirt and wetness off the character."));
        player->AddItem(std::make_shared<BoolCommandItem>("keepclean"_J));
        auto movement = std::make_shared<Group>("Movement");
        movement->AddItem(std::make_shared<BoolCommandItem>("superrun"_J));
        movement->AddItem(std::make_shared<FloatCommandItem>("runspeed"_J));
        auto noclipGroup = std::make_shared<Group>("No Clip");
        noclipGroup->AddItem(std::make_shared<BoolCommandItem>("noclip"_J));
        noclipGroup->AddItem(std::make_shared<FloatCommandItem>("noclipspeed"_J));
        general->AddItem(std::move(player));
        general->AddItem(std::move(movement));
        general->AddItem(std::move(noclipGroup));
        self->AddCategory(std::move(general));
        // As YimMenuV2's Self > Weapons: Tools, then the Ammu-Nation picker.
        auto weapons = std::make_shared<Category>("Weapons");
        auto weaponTools = std::make_shared<Group>("Tools");
        weaponTools->AddItem(std::make_shared<Button>("Give All Weapons", [] { Kaxus::Push(Kaxus::CommandKind::GiveAllWeapons); }, ImVec2{},
            "Every weapon of the game, 250 rounds each."));
        auto ammuNation = std::make_shared<Group>("Ammu-Nation");
        ammuNation->AddItem(std::make_shared<ImGuiItem>([] { Kaxus::DrawWeaponPicker(); }, true));
        weapons->AddItem(std::move(weaponTools));
        weapons->AddItem(std::move(ammuNation));
        self->AddCategory(std::move(weapons));
        // As YimMenuV2's Cosmetic > Clothing.
        auto outfit = std::make_shared<Category>("Outfit");
        auto outfitTools = std::make_shared<Group>("Tools");
        outfitTools->AddItem(std::make_shared<Button>("Read What I'm Wearing", [] { Kaxus::Push(Kaxus::CommandKind::OutfitRefresh); }, ImVec2{},
            "List the pieces the character wears."));
        auto clothing = std::make_shared<Group>("Clothing");
        clothing->AddItem(std::make_shared<ImGuiItem>([] { Kaxus::DrawClothingPicker(); }, true));
        outfit->AddItem(std::move(outfitTools));
        outfit->AddItem(std::move(clothing));
        self->AddCategory(std::move(outfit));
        return self;
    }

    std::shared_ptr<Submenu> BuildVehicle()
    {
        auto vehicle = std::make_shared<Submenu>("Vehicle", "\xef\x86\xb9");
        auto spawn = std::make_shared<Category>("Spawner");
        auto spawnGroup = std::make_shared<Group>("All Vehicles");
        spawnGroup->SetFullWidth();
        spawnGroup->AddItem(std::make_shared<ImGuiItem>([] { Submenus::DrawVehicleCatalogBrowser(); }, true));
        spawn->AddItem(std::move(spawnGroup));
        auto current = std::make_shared<Category>("Current");
        auto currentGroup = std::make_shared<Group>("Current Vehicle");
        currentGroup->AddItem(std::make_shared<BoolCommandItem>("vehiclegodmode"_J));
        currentGroup->AddItem(std::make_shared<BoolCommandItem>("autorepair"_J));
        currentGroup->AddItem(std::make_shared<Button>("Repair", [] { repairRequested.store(true, std::memory_order_release); }, ImVec2{}, "Fix the current vehicle and its tyres."));
        currentGroup->AddItem(std::make_shared<Button>("Flip Upright", [] { Kaxus::Push(Kaxus::CommandKind::VehicleFlip); }, ImVec2{},
            "Put the current vehicle back on its wheels."));
        currentGroup->AddItem(std::make_shared<BoolCommandItem>("keepvehicleclean"_J));
        currentGroup->AddItem(std::make_shared<BoolCommandItem>("bulletprooftyres"_J));
        current->AddItem(std::move(currentGroup));
        // As YimMenuV2's Vehicle > Handling (only what GTA VI's commands give yet).
        auto handling = std::make_shared<Category>("Handling");
        auto handlingGeneral = std::make_shared<Group>("General");
        handlingGeneral->AddItem(std::make_shared<BoolCommandItem>("engineboost"_J));
        handlingGeneral->AddItem(std::make_shared<FloatCommandItem>("enginemultiplier"_J));
        handling->AddItem(std::move(handlingGeneral));
        auto editor = std::make_shared<Category>("Editor");
        auto editorTools = std::make_shared<Group>("Tools");
        editorTools->AddItem(std::make_shared<Button>("Read Again", [] { Kaxus::Push(Kaxus::CommandKind::VehicleRefresh); }, ImVec2{},
            "List the parts the current vehicle accepts."));
        auto tint = std::make_shared<Group>("Tint");
        tint->AddItem(std::make_shared<ImGuiItem>([] { Kaxus::DrawTintPicker(); }, true));
        auto parts = std::make_shared<Group>("Custom Parts");
        parts->AddItem(std::make_shared<ImGuiItem>([] { Kaxus::DrawPartPicker(); }, true));
        editor->AddItem(std::move(editorTools));
        editor->AddItem(std::move(tint));
        editor->AddItem(std::move(parts));
        vehicle->AddCategory(std::move(spawn));
        vehicle->AddCategory(std::move(current));
        vehicle->AddCategory(std::move(handling));
        vehicle->AddCategory(std::move(editor));
        return vehicle;
    }

    // Recovery > Money: the cash held, read from the game, and fixed amounts to add
    // (offline: the game's own inventory, nothing is sent anywhere).
    std::shared_ptr<Submenu> BuildRecovery()
    {
        auto recovery = std::make_shared<Submenu>("Recovery", "\xef\x83\x96");
        auto money = std::make_shared<Category>("Money");
        auto cash = std::make_shared<Group>("Cash");
        cash->AddItem(std::make_shared<ImGuiItem>([] { ImGui::TextUnformatted(Kaxus::CashLine().c_str()); }));
        cash->AddItem(std::make_shared<Button>("Read My Money", [] { Kaxus::Push(Kaxus::CommandKind::MoneyRefresh); }, ImVec2{},
            "Read the cash the character holds."));
        auto add = std::make_shared<Group>("Add Cash");
        for (const auto amount : Kaxus::MoneyAmounts)
            add->AddItem(std::make_shared<Button>(Kaxus::MoneyLabel(amount), [amount] { Kaxus::Push(Kaxus::CommandKind::GiveMoney, 0, amount); }, ImVec2{},
                "Added to the cash the character holds, as picked-up money is."));
        money->AddItem(std::move(cash));
        money->AddItem(std::move(add));
        recovery->AddCategory(std::move(money));
        return recovery;
    }

    std::shared_ptr<Submenu> BuildWorld()
    {
        auto world = std::make_shared<Submenu>("World", "\xef\x82\xac");
        auto time = std::make_shared<Category>("Time & Weather");
        auto group = std::make_shared<Group>("Time & Weather");
        group->AddItem(std::make_shared<IntCommandItem>("clockhour"_J));
        group->AddItem(std::make_shared<ListCommandItem>("weather"_J));
        time->AddItem(std::move(group));
        world->AddCategory(std::move(time));
        return world;
    }

    // As NexusV2's Settings submenu: GUI (UI style), Customize, Language.
    std::shared_ptr<Submenu> BuildSettings()
    {
        auto settings = std::make_shared<Submenu>("Settings", "\xef\x80\x93");
        auto gui = std::make_shared<Category>("GUI");
        auto uiStyle = std::make_shared<Group>("UI");
        uiStyle->AddItem(std::make_shared<ListCommandItem>("styleselector"_J));
        gui->AddItem(std::move(uiStyle));
        auto language = std::make_shared<Category>("Language");
        auto languageGroup = std::make_shared<Group>("Interface Language");
        languageGroup->AddItem(std::make_shared<ListCommandItem>("menulanguage"_J));
        languageGroup->AddItem(std::make_shared<Button>("Reload Language Files", [] { Localization::Reload(); }, ImVec2{},
            "Reloads the JSON translation files from the NexusV2 languages folder."));
        language->AddItem(std::move(languageGroup));
        settings->AddCategory(std::move(gui));
        settings->AddCategory(DrawGUISettingsMenu());
        settings->AddCategory(std::move(language));
        return settings;
    }
}

void Sandbox::Attach(ID3D12Device* device, ID3D12CommandQueue* queue, ID3D12DescriptorHeap* heap)
{
    auto& renderer = Nexus::Renderer::GetInstance();
    renderer.m_Device = device;
    renderer.m_CommandQueue = queue;
    renderer.m_HeapAllocator.Create(device, heap);
}

void Sandbox::Initialize(ID3D12Device* device, ID3D12CommandQueue* queue, ID3D12DescriptorHeap* heap)
{
    Attach(device, queue, heap);
    BuildMenu();
}

void Sandbox::BuildMenu()
{
    Nexus::Menu::SetupFonts();
    Nexus::UIManager::AddSubmenu(BuildSelf());
    Nexus::UIManager::AddSubmenu(BuildVehicle());
    Nexus::UIManager::AddSubmenu(BuildWorld());
    Nexus::UIManager::AddSubmenu(BuildRecovery());
    Nexus::UIManager::AddSubmenu(BuildSettings());
}

void Sandbox::Draw()
{
    using namespace Nexus;
    if (!hosted)
        RunScript();
    Kaxus::Shim::BeginFrame();
    const bool nexusUi = Features::_StyleSelector.GetState() == 5;
    if (ImGui::IsKeyPressed(ImGuiKey_Insert))
        GUI::Toggle();
    if (!nexusUi && GUI::IsOpen() && ImGui::IsKeyPressed(ImGuiKey_Escape) && !ImGui::GetIO().WantTextInput
        && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId))
        GUI::Toggle();
    if (ImGui::IsKeyPressed(ImGuiKey_F5))
        reloadFonts = true;

    ImGui::PushFont(Menu::Font::g_SelectedFontIndex > 0 ? Menu::Font::GetActiveFont() : Menu::Font::g_SidebarFont);
    if (nexusUi)
    {
        // In the game the menu logic runs on the script thread and the overlay on the
        // render thread; here both run in this frame, logic first.
        RenderNexusTheme();
        UIManager::Draw();
    }
    else if (GUI::IsOpen())
        UIManager::Draw();
    ImGui::PopFont();

    if (hosted)
        return;
    ImGui::SetNextWindowPos(ImVec2(12, ImGui::GetIO().DisplaySize.y - 8), ImGuiCond_Always, ImVec2(0.0f, 1.0f));
    ImGui::SetNextWindowBgAlpha(0.0f);
    if (ImGui::Begin("##SandboxShortcuts", nullptr, ImGuiWindowFlags_NoDecoration
        | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoInputs))
    {
        ImGui::TextDisabled("%s | Inser menu | F5 polices | F12 capture",
            nexusUi ? "Nexus UI" : "Click UI");
    }
    ImGui::End();
}

void Sandbox::SetHosted(bool value) { hosted = value; }

bool Sandbox::WantsFontReload() { return reloadFonts; }

std::uint32_t Sandbox::GameplayOptions()
{
    std::uint32_t options = 0;
    if (godMode.GetState())
        options |= 1u << 0;
    if (neverWanted.GetState())
        options |= 1u << 1;
    if (vehicleGodMode.GetState())
        options |= 1u << 2;
    if (autoRepair.GetState())
        options |= 1u << 4;
    if (noclip.GetState())
        options |= 1u << 5;
    if (keepClean.GetState())
        options |= 1u << 6;
    if (keepVehicleClean.GetState())
        options |= 1u << 7;
    if (bulletproofTyres.GetState())
        options |= 1u << 8;
    if (engineBoost.GetState())
        options |= 1u << 9;
    // The no clip's speed, in thousandths, in bits 16-31 (Victory: mods.rs pump).
    const float speed = std::clamp(noclipSpeed.GetState(), 0.1f, 2.0f);
    options |= static_cast<std::uint32_t>(speed * 1000.0f + 0.5f) << 16;
    return options;
}

bool Sandbox::TakeRepair()
{
    return repairRequested.exchange(false, std::memory_order_acq_rel);
}

float Sandbox::GameplayValue(int index)
{
    if (index == Kaxus::ValueIndex::EngineMultiplier)
        return std::clamp(engineMultiplier.GetState(), 1.0f, 2.0f);
    return 0.0f;
}

void Sandbox::ReloadFonts()
{
    const auto index = Nexus::Menu::Font::g_SelectedFontIndex;
    const std::string selected = index > 0 ? Nexus::Menu::Font::g_CustomFonts[index - 1].Name : "";
    Nexus::Menu::SetupFonts();
    Nexus::Menu::Font::g_SelectedFontIndex = 0;
    const auto& fonts = Nexus::Menu::Font::g_CustomFonts;
    for (int i = 0; i < static_cast<int>(fonts.size()); ++i)
    {
        if (fonts[i].Name == selected)
            Nexus::Menu::Font::g_SelectedFontIndex = i + 1;
    }
    reloadFonts = false;
}

void Sandbox::AllocDescriptor(ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE* cpu, D3D12_GPU_DESCRIPTOR_HANDLE* gpu)
{
    Nexus::Renderer::GetInstance().m_HeapAllocator.Alloc(cpu, gpu);
}

void Sandbox::FreeDescriptor(ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE cpu, D3D12_GPU_DESCRIPTOR_HANDLE gpu)
{
    Nexus::Renderer::GetInstance().m_HeapAllocator.Free(cpu, gpu);
}

void Sandbox::Shutdown()
{
    auto& renderer = Nexus::Renderer::GetInstance();
    Nexus::g_BackgroundTexture.Reset();
    renderer.m_CommandQueue.Reset();
    renderer.m_Device.Reset();
}
