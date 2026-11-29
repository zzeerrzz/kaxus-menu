#pragma once
#include <backends/imgui_impl_dx12.h>
#include <cstdint>

namespace Sandbox
{
    void Initialize(ID3D12Device* device, ID3D12CommandQueue* queue, ID3D12DescriptorHeap* heap);
    // Initialize in two steps, for a host that must start the ImGui DX12 backend in between
    // (fonts are made after it: ImGui 1.92 builds them through the backend).
    void Attach(ID3D12Device* device, ID3D12CommandQueue* queue, ID3D12DescriptorHeap* heap);
    void BuildMenu();
    void Shutdown();
    void Draw();
    // In the game (KaxusMenu.dll): no sandbox hint line, no scripted test.
    void SetHosted(bool hosted);
    bool WantsFontReload();
    // Bit 0: God Mode, bit 1: Never Wanted. Read on the render thread and
    // published atomically by KaxusMenu.dll for Victory's script thread.
    std::uint32_t GameplayOptions();
    // The Repair button was pressed since the last call (bit 3 of kaxus_menu_gameplay_options).
    bool TakeRepair();
    // A menu value by index (Kaxus::ValueIndex), read on the render thread like GameplayOptions.
    float GameplayValue(int index);
    void ReloadFonts();
    void AllocDescriptor(ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE*, D3D12_GPU_DESCRIPTOR_HANDLE*);
    void FreeDescriptor(ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE, D3D12_GPU_DESCRIPTOR_HANDLE);
}
