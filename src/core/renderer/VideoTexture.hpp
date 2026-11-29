#pragma once
#include <string>
#include <vector>
#include <d3d12.h>
#include <wrl/client.h>
#include "imgui.h"
#include "TextureManager.hpp" 

namespace Nexus
{
    class VideoTexture
    {
    public:
        VideoTexture();
        ~VideoTexture();

        // Load video (fallback to frames folder)
        bool Load(const std::string& path);

        // Update animation state
        void Update(float deltaTime);

        // Get ImGui texture ID for current frame
        ImTextureID GetImTextureID() const;

        // Check if loaded
        bool IsLoaded() const;

        int GetWidth() const;
        int GetHeight() const;

    private:
        struct Frame
        {
            Microsoft::WRL::ComPtr<ID3D12Resource> Resource;
            D3D12_GPU_DESCRIPTOR_HANDLE GpuHandle;
            int Width;
            int Height;
        };

        std::vector<BackgroundTexture> m_Frames; // Reuse existing struct
        int m_CurrentFrameIndex;
        float m_Timer;
        float m_FPS;
        bool m_IsLoaded;
        int m_Width;
        int m_Height;
    };

    // Global instance
    inline VideoTexture g_VideoLogoTexture;
}
