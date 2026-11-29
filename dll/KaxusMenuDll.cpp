// KaxusMenu.dll: the Kaxus menu (Nexus UI and Click UI) drawn inside Victory.
//
// Victory loads it (VICTORY_KAXUS_MENU) and calls, all with plain pointers:
//   kaxus_menu_init     once its swap chain exists: device, direct queue, window, back buffer format;
//   kaxus_menu_render   each present, after its own F1 menu, with its direct command list and the
//                       back buffer, which is in COPY_DEST and is left in COPY_DEST;
//   kaxus_menu_wndproc  from its window procedure, for every message (1: taken by the menu);
//   kaxus_menu_is_open  whether the menu is shown, so the title gets no keyboard nor mouse.
// The window procedure runs on the title's thread and the render on Victory's present thread:
// a mutex keeps ImGui on one of them at a time.
#include "Sandbox.hpp"
#include "game/frontend/GUI.hpp"
#include "game/frontend/submenus/Vehicle/SpawnVehicle.hpp"
#include "KaxusFeatures.hpp"
#include <imgui.h>
#include <backends/imgui_impl_dx12.h>
#include <backends/imgui_impl_win32.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <atomic>
#include <iterator>
#include <limits>
#include <mutex>
#include <ShlObj.h>
#include <cstdio>
#include <exception>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace
{
    // Victory may have several presents in the air; ImGui keeps vertex buffers per frame.
    constexpr int kFramesInFlight = 16;
    constexpr int kSrvDescriptors = 64;

    // Recursive: the window procedure is entered again from inside itself (ImGui's
    // SetCapture on a click sends WM_CAPTURECHANGED at once, on the same thread).
    // A plain mutex threw there, and the exception ended Victory (a C++ exception
    // may not cross its Rust window procedure).
    std::recursive_mutex g_Lock;
    bool g_Ready = false;
    HWND g_Window = nullptr;
    ID3D12Device* g_Device = nullptr;
    ID3D12DescriptorHeap* g_SrvHeap = nullptr;
    ID3D12DescriptorHeap* g_RtvHeap = nullptr;
    DXGI_FORMAT g_Format = DXGI_FORMAT_UNKNOWN;
    // Back buffer size over the client area: mouse positions are scaled by it.
    float g_ScaleX = 1.0f;
    float g_ScaleY = 1.0f;
    std::atomic<std::uint32_t> g_GameplayOptions{0};
    // Menu values Victory reads by index (Kaxus::ValueIndex), published like the options.
    std::atomic<float> g_GameplayValues[1]{1.5f};

    // Errors that must not reach Victory: written to Documents\Kaxus\kaxus_menu.log.
    void LogError(const char* where, const char* what)
    {
        char documents[MAX_PATH]{};
        if (FAILED(SHGetFolderPathA(nullptr, CSIDL_PERSONAL, nullptr, 0, documents)))
            return;
        const std::string folder = std::string(documents) + "\\Kaxus";
        const std::string path = folder + "\\kaxus_menu.log";
        CreateDirectoryA(folder.c_str(), nullptr);
        if (FILE* file = std::fopen(path.c_str(), "a"))
        {
            SYSTEMTIME now{};
            GetLocalTime(&now);
            std::fprintf(file, "%04d-%02d-%02d %02d:%02d:%02d %s: %s\n", now.wYear, now.wMonth, now.wDay, now.wHour,
                now.wMinute, now.wSecond, where, what ? what : "unknown exception");
            std::fclose(file);
        }
    }

    // Runs `body`; a C++ exception is logged and swallowed, never thrown to the caller (Rust).
    template<typename F, typename R>
    R Guarded(const char* where, R fallback, F&& body)
    {
        try
        {
            return body();
        }
        catch (const std::exception& error)
        {
            LogError(where, error.what());
        }
        catch (...)
        {
            LogError(where, nullptr);
        }
        return fallback;
    }

    // Render targets need a non-typeless format.
    DXGI_FORMAT RenderFormat(DXGI_FORMAT format)
    {
        switch (format)
        {
        case DXGI_FORMAT_R8G8B8A8_TYPELESS: return DXGI_FORMAT_R8G8B8A8_UNORM;
        case DXGI_FORMAT_B8G8R8A8_TYPELESS: return DXGI_FORMAT_B8G8R8A8_UNORM;
        case DXGI_FORMAT_R10G10B10A2_TYPELESS: return DXGI_FORMAT_R10G10B10A2_UNORM;
        case DXGI_FORMAT_R16G16B16A16_TYPELESS: return DXGI_FORMAT_R16G16B16A16_FLOAT;
        default: return format;
        }
    }

    void Transition(ID3D12GraphicsCommandList* list, ID3D12Resource* resource, D3D12_RESOURCE_STATES from,
        D3D12_RESOURCE_STATES to)
    {
        D3D12_RESOURCE_BARRIER barrier{};
        barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barrier.Transition.pResource = resource;
        barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        barrier.Transition.StateBefore = from;
        barrier.Transition.StateAfter = to;
        list->ResourceBarrier(1, &barrier);
    }
}

static int InitImpl(ID3D12Device* device, ID3D12CommandQueue* queue, HWND window,
    int format)
{
    std::lock_guard<std::recursive_mutex> lock(g_Lock);
    if (g_Ready)
        return 1;
    if (!device || !queue || !window)
        return 0;
    g_Device = device;
    g_Window = window;
    g_Format = RenderFormat(static_cast<DXGI_FORMAT>(format));

    D3D12_DESCRIPTOR_HEAP_DESC srv{};
    srv.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    srv.NumDescriptors = kSrvDescriptors;
    srv.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    D3D12_DESCRIPTOR_HEAP_DESC rtv{};
    rtv.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    rtv.NumDescriptors = 1;
    if (FAILED(device->CreateDescriptorHeap(&srv, IID_PPV_ARGS(&g_SrvHeap)))
        || FAILED(device->CreateDescriptorHeap(&rtv, IID_PPV_ARGS(&g_RtvHeap))))
        return 0;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    // Victory shows or hides the cursor itself (arrow while the menu is open).
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    ImGui::StyleColorsDark();
    ImGui_ImplWin32_Init(window);

    ImGui_ImplDX12_InitInfo info{};
    info.Device = device;
    info.CommandQueue = queue;
    info.NumFramesInFlight = kFramesInFlight;
    info.RTVFormat = g_Format;
    info.DSVFormat = DXGI_FORMAT_UNKNOWN;
    info.SrvDescriptorHeap = g_SrvHeap;
    info.SrvDescriptorAllocFn = Sandbox::AllocDescriptor;
    info.SrvDescriptorFreeFn = Sandbox::FreeDescriptor;
    // The heap allocator first (the backend takes descriptors from it), then the backend,
    // then the menu and its fonts.
    Sandbox::SetHosted(true);
    Sandbox::Attach(device, queue, g_SrvHeap);
    if (!ImGui_ImplDX12_Init(&info))
        return 0;
    Sandbox::BuildMenu();
    Nexus::GUI::Init(); // closed until Insert (or RB + D-pad right)
    g_Ready = true;
    return 1;
}

static void RenderImpl(ID3D12GraphicsCommandList* list, ID3D12Resource* back,
    unsigned width, unsigned height)
{
    std::lock_guard<std::recursive_mutex> lock(g_Lock);
    if (!g_Ready || !list || !back || !width || !height)
        return;

    ImGui_ImplDX12_NewFrame();
    ImGui_ImplWin32_NewFrame();
    // Draw at the back buffer's size, whatever the window's client area is.
    RECT client{};
    GetClientRect(g_Window, &client);
    const float clientW = static_cast<float>(client.right - client.left);
    const float clientH = static_cast<float>(client.bottom - client.top);
    g_ScaleX = clientW > 0 ? width / clientW : 1.0f;
    g_ScaleY = clientH > 0 ? height / clientH : 1.0f;
    ImGui::GetIO().DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
    ImGui::NewFrame();
    Sandbox::Draw();
    g_GameplayOptions.store(Sandbox::GameplayOptions(), std::memory_order_release);
    for (int i = 0; i < static_cast<int>(std::size(g_GameplayValues)); ++i)
        g_GameplayValues[i].store(Sandbox::GameplayValue(i), std::memory_order_release);
    // The preview vehicle goes when the menu closes (either UI).
    static bool wasOpen = false;
    const bool open = Nexus::GUI::IsOpen();
    if (wasOpen && !open)
        Nexus::Submenus::StopVehiclePreview();
    wasOpen = open;
    if (Sandbox::WantsFontReload())
        Sandbox::ReloadFonts();
    ImGui::Render();

    ImDrawData* data = ImGui::GetDrawData();
    if (!data || data->CmdListsCount == 0)
        return;
    const auto rtv = g_RtvHeap->GetCPUDescriptorHandleForHeapStart();
    D3D12_RENDER_TARGET_VIEW_DESC view{};
    view.Format = g_Format;
    view.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
    g_Device->CreateRenderTargetView(back, &view, rtv);
    Transition(list, back, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_RENDER_TARGET);
    list->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
    list->SetDescriptorHeaps(1, &g_SrvHeap);
    ImGui_ImplDX12_RenderDrawData(data, list);
    Transition(list, back, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_DEST);
}

static int WndProcImpl(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    std::lock_guard<std::recursive_mutex> lock(g_Lock);
    if (!g_Ready || ImGui::GetCurrentContext() == nullptr)
        return 0;
    if (message == WM_MOUSEMOVE || message == WM_LBUTTONDOWN || message == WM_LBUTTONUP || message == WM_RBUTTONDOWN
        || message == WM_RBUTTONUP || message == WM_MBUTTONDOWN || message == WM_MBUTTONUP)
    {
        const int x = static_cast<int>(static_cast<short>(LOWORD(lparam)) * g_ScaleX);
        const int y = static_cast<int>(static_cast<short>(HIWORD(lparam)) * g_ScaleY);
        lparam = MAKELPARAM(x, y);
    }
    ImGui_ImplWin32_WndProcHandler(window, message, wparam, lparam);
    // While the menu is shown, keys and clicks are its own.
    const bool open = Nexus::GUI::IsOpen();
    if (!open)
        return 0;
    switch (message)
    {
    case WM_KEYDOWN: case WM_KEYUP: case WM_SYSKEYDOWN: case WM_SYSKEYUP: case WM_CHAR:
    case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_RBUTTONDOWN: case WM_RBUTTONUP:
    case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_MOUSEWHEEL:
        return 1;
    default:
        return 0;
    }
}

extern "C" __declspec(dllexport) int kaxus_menu_init(ID3D12Device* device, ID3D12CommandQueue* queue, HWND window,
    int format)
{
    return Guarded("kaxus_menu_init", 0, [&] { return InitImpl(device, queue, window, format); });
}

extern "C" __declspec(dllexport) void kaxus_menu_render(ID3D12GraphicsCommandList* list, ID3D12Resource* back,
    unsigned width, unsigned height)
{
    Guarded("kaxus_menu_render", 0, [&] { RenderImpl(list, back, width, height); return 0; });
}

extern "C" __declspec(dllexport) int kaxus_menu_wndproc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return Guarded("kaxus_menu_wndproc", 0, [&] { return WndProcImpl(window, message, wparam, lparam); });
}

extern "C" __declspec(dllexport) int kaxus_menu_is_open()
{
    return g_Ready && Nexus::GUI::IsOpen() ? 1 : 0;
}

extern "C" __declspec(dllexport) void kaxus_menu_set_vehicle_catalog(
    const Nexus::Submenus::VehicleCatalogWire* vehicles, std::size_t count)
{
    Guarded("kaxus_menu_set_vehicle_catalog", 0, [&] {
        Nexus::Submenus::SetSpawnerVehicles(vehicles, count);
        return 0;
    });
}

extern "C" __declspec(dllexport) int kaxus_menu_take_vehicle_spawn(std::uint64_t* model)
{
    if (!model)
        return 0;
    return Guarded("kaxus_menu_take_vehicle_spawn", 0, [&] {
        Nexus::Submenus::VehicleHash selected = 0;
        if (!Nexus::Submenus::TakePendingVehicleSpawn(selected))
            return 0;
        *model = selected;
        return 1;
    });
}

extern "C" __declspec(dllexport) std::uint32_t kaxus_menu_gameplay_options()
{
    // Bits: 0 god mode, 1 never wanted, 2 vehicle god mode, 3 repair now (once, taken here).
    return g_GameplayOptions.load(std::memory_order_acquire) | (Sandbox::TakeRepair() ? 1u << 3 : 0u);
}

// A menu value by index (Kaxus::ValueIndex): 0 = Vehicle > Handling > Engine Multiplier. NaN
// for an unknown index (Victory then keeps its default).
extern "C" __declspec(dllexport) float kaxus_menu_gameplay_value(int index)
{
    if (index < 0 || index >= static_cast<int>(std::size(g_GameplayValues)))
        return std::numeric_limits<float>::quiet_NaN();
    return g_GameplayValues[index].load(std::memory_order_acquire);
}

// A command the menu queued (KaxusFeatures.hpp); 1 if one was taken.
extern "C" __declspec(dllexport) int kaxus_menu_take_command(Kaxus::Command* out)
{
    if (!out)
        return 0;
    return Guarded("kaxus_menu_take_command", 0, [&] { return Kaxus::Take(*out) ? 1 : 0; });
}

// A list from the game (weapons, vehicle items, outfit items); copied at once.
extern "C" __declspec(dllexport) void kaxus_menu_set_list(int kind, const Kaxus::ListEntryWire* entries, std::size_t count)
{
    Guarded("kaxus_menu_set_list", 0, [&] {
        Kaxus::SetList(kind, entries, count);
        return 0;
    });
}
