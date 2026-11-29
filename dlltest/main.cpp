// Loads KaxusMenu.dll as Victory does and drives it: device, direct queue, window, a
// swap chain whose back buffer is handed over in COPY_DEST and must come back in
// COPY_DEST. The D3D12 debug layer is on; its messages go to kaxus_dlltest.log.
// KAXUS_DLLTEST_FRAMES=n ends after n frames; KAXUS_DLLTEST_FORMAT picks the
// back buffer format (default 87, B8G8R8A8_UNORM; 24 is R10G10B10A2_UNORM).
#include <windows.h>
#include <d3d12.h>
#include <d3d12sdklayers.h>
#include <dxgi1_4.h>
#include <cstdio>
#include <cstdlib>

using Init = int (*)(void*, void*, void*, int);
using Render = void (*)(void*, void*, unsigned, unsigned);
using WndProcFn = int (*)(HWND, UINT, WPARAM, LPARAM);
using IsOpen = int (*)();

static WndProcFn g_MenuProc = nullptr;

static LRESULT CALLBACK Proc(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
{
    if (g_MenuProc && g_MenuProc(hwnd, msg, w, l))
        return 0;
    if (msg == WM_DESTROY)
    {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, w, l);
}

static void Barrier(ID3D12GraphicsCommandList* list, ID3D12Resource* r, D3D12_RESOURCE_STATES a, D3D12_RESOURCE_STATES b)
{
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = r;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = a;
    barrier.Transition.StateAfter = b;
    list->ResourceBarrier(1, &barrier);
}

int main(int argc, char** argv)
{
    const char* dllPath = argc > 1 ? argv[1] : "KaxusMenu.dll";
    const int frames = std::getenv("KAXUS_DLLTEST_FRAMES") ? std::atoi(std::getenv("KAXUS_DLLTEST_FRAMES")) : 0;
    const DXGI_FORMAT format = std::getenv("KAXUS_DLLTEST_FORMAT")
        ? static_cast<DXGI_FORMAT>(std::atoi(std::getenv("KAXUS_DLLTEST_FORMAT"))) : DXGI_FORMAT_B8G8R8A8_UNORM;
    FILE* log = std::fopen("kaxus_dlltest.log", "w");

    ID3D12Debug* debug = nullptr;
    if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug))))
        debug->EnableDebugLayer();

    WNDCLASSEXW wc{sizeof(wc), CS_CLASSDC, Proc, 0, 0, GetModuleHandleW(nullptr), nullptr, nullptr, nullptr, nullptr, L"KaxusDllTest", nullptr};
    RegisterClassExW(&wc);
    RECT rect{0, 0, 1280, 720};
    AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);
    HWND hwnd = CreateWindowW(wc.lpszClassName, L"Kaxus DLL test", WS_OVERLAPPEDWINDOW, 100, 100,
        rect.right - rect.left, rect.bottom - rect.top, nullptr, nullptr, wc.hInstance, nullptr);
    ShowWindow(hwnd, SW_SHOWDEFAULT);

    ID3D12Device* device = nullptr;
    if (FAILED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&device))))
        return 1;
    ID3D12InfoQueue* info = nullptr;
    device->QueryInterface(IID_PPV_ARGS(&info));
    D3D12_COMMAND_QUEUE_DESC qd{D3D12_COMMAND_LIST_TYPE_DIRECT};
    ID3D12CommandQueue* queue = nullptr;
    device->CreateCommandQueue(&qd, IID_PPV_ARGS(&queue));
    IDXGIFactory4* factory = nullptr;
    CreateDXGIFactory1(IID_PPV_ARGS(&factory));
    DXGI_SWAP_CHAIN_DESC1 sd{};
    sd.Width = 1280;
    sd.Height = 720;
    sd.Format = format;
    sd.SampleDesc.Count = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 3;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    IDXGISwapChain1* sc1 = nullptr;
    if (FAILED(factory->CreateSwapChainForHwnd(queue, hwnd, &sd, nullptr, nullptr, &sc1)))
        return 2;
    IDXGISwapChain3* swap = nullptr;
    sc1->QueryInterface(IID_PPV_ARGS(&swap));
    ID3D12CommandAllocator* alloc = nullptr;
    device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&alloc));
    ID3D12GraphicsCommandList* list = nullptr;
    device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, alloc, nullptr, IID_PPV_ARGS(&list));
    list->Close();
    ID3D12Fence* fence = nullptr;
    device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence));
    HANDLE event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    UINT64 fenceValue = 0;

    HMODULE dll = LoadLibraryA(dllPath);
    if (!dll)
    {
        std::fprintf(log, "cannot load %s\n", dllPath);
        return 3;
    }
    auto init = reinterpret_cast<Init>(GetProcAddress(dll, "kaxus_menu_init"));
    auto render = reinterpret_cast<Render>(GetProcAddress(dll, "kaxus_menu_render"));
    auto isOpen = reinterpret_cast<IsOpen>(GetProcAddress(dll, "kaxus_menu_is_open"));
    g_MenuProc = reinterpret_cast<WndProcFn>(GetProcAddress(dll, "kaxus_menu_wndproc"));
    if (!init || !render || !isOpen || !g_MenuProc)
        return 4;

    bool ready = false;
    for (int frame = 0; frames == 0 || frame < frames; ++frame)
    {
        MSG msg;
        bool quit = false;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            quit |= msg.message == WM_QUIT;
        }
        if (quit)
            break;
        if (!ready)
        {
            ready = init(device, queue, hwnd, format) != 0;
            std::fprintf(log, "init: %d\n", ready);
            if (!ready)
                break;
        }
        ID3D12Resource* back = nullptr;
        swap->GetBuffer(swap->GetCurrentBackBufferIndex(), IID_PPV_ARGS(&back));
        alloc->Reset();
        list->Reset(alloc, nullptr);
        // As Victory: the picture arrives by a copy, so the back buffer is in COPY_DEST.
        Barrier(list, back, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_DEST);
        render(list, back, 1280, 720);
        // Frame 60: read the picture back (kaxus_dlltest.raw, 1280x720, 4 bytes a pixel).
        ID3D12Resource* readback = nullptr;
        D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
        if (frame == 60)
        {
            const auto desc = back->GetDesc();
            UINT64 total = 0;
            device->GetCopyableFootprints(&desc, 0, 1, 0, &footprint, nullptr, nullptr, &total);
            D3D12_HEAP_PROPERTIES heap{D3D12_HEAP_TYPE_READBACK};
            D3D12_RESOURCE_DESC buffer{};
            buffer.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
            buffer.Width = total;
            buffer.Height = buffer.DepthOrArraySize = buffer.MipLevels = 1;
            buffer.SampleDesc.Count = 1;
            buffer.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
            device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &buffer, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&readback));
            Barrier(list, back, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COPY_SOURCE);
            D3D12_TEXTURE_COPY_LOCATION dst{readback, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
            dst.PlacedFootprint = footprint;
            D3D12_TEXTURE_COPY_LOCATION src{back, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
            src.SubresourceIndex = 0;
            list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
            Barrier(list, back, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
        }
        Barrier(list, back, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PRESENT);
        list->Close();
        ID3D12CommandList* lists[] = {list};
        queue->ExecuteCommandLists(1, lists);
        swap->Present(1, 0);
        queue->Signal(fence, ++fenceValue);
        fence->SetEventOnCompletion(fenceValue, event);
        WaitForSingleObject(event, INFINITE);
        if (readback)
        {
            void* data = nullptr;
            readback->Map(0, nullptr, &data);
            if (FILE* raw = std::fopen("kaxus_dlltest.raw", "wb"))
            {
                for (UINT y = 0; y < 720; ++y)
                    std::fwrite(static_cast<char*>(data) + y * footprint.Footprint.RowPitch, 4, 1280, raw);
                std::fclose(raw);
            }
            readback->Unmap(0, nullptr);
            readback->Release();
        }
        back->Release();
        if (info)
        {
            for (UINT64 i = 0; i < info->GetNumStoredMessages(); ++i)
            {
                SIZE_T size = 0;
                info->GetMessage(i, nullptr, &size);
                auto* m = static_cast<D3D12_MESSAGE*>(std::malloc(size));
                info->GetMessage(i, m, &size);
                std::fprintf(log, "frame %d d3d12 [%d] %s\n", frame, m->Severity, m->pDescription);
                std::free(m);
            }
            info->ClearStoredMessages();
        }
        if (frame == 30 || frame == 90)
            std::fprintf(log, "frame %d open %d\n", frame, isOpen());
        // Open the menu once by itself (as Insert would) to draw it.
        // A click, as in the game (ImGui takes the mouse capture: WM_CAPTURECHANGED comes back at once).
        if (frame == 40)
        {
            SendMessageW(hwnd, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(400, 300));
            SendMessageW(hwnd, WM_LBUTTONUP, 0, MAKELPARAM(400, 300));
            std::fprintf(log, "frame %d clicked\n", frame);
        }
        if (frame == 20)
        {
            PostMessageW(hwnd, WM_KEYDOWN, VK_INSERT, 0x00520001);
            PostMessageW(hwnd, WM_KEYUP, VK_INSERT, 0xC0520001);
        }
    }
    std::fprintf(log, "done\n");
    std::fclose(log);
    return 0;
}
