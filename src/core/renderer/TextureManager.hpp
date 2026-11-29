#pragma once
#include <d3d12.h>
#include <wrl/client.h>
#include <string>
#include <vector>
#include <imgui.h>

namespace Nexus
{
    using Microsoft::WRL::ComPtr;
    
    // Global textures (Forward declaration)
    struct BackgroundTexture;
    struct AnimatedTexture;
    
    // Texture structure for D3D12
    struct BackgroundTexture
    {
        ComPtr<ID3D12Resource> Resource;
        ComPtr<ID3D12Resource> UploadBuffer;
        D3D12_CPU_DESCRIPTOR_HANDLE CpuHandle = {};
        D3D12_GPU_DESCRIPTOR_HANDLE GpuHandle = {};
        int Width = 0;
        int Height = 0;
        bool IsLoaded = false;
        bool LoadAttempted = false;
        std::string LoadedPath;
        
        ImTextureID GetImTextureID() const
        {
            return (ImTextureID)GpuHandle.ptr;
        }
        
        void Reset()
        {
            Resource.Reset();
            UploadBuffer.Reset();
            CpuHandle = {};
            GpuHandle = {};
            Width = 0;
            Height = 0;
            IsLoaded = false;
            LoadAttempted = false;
            LoadedPath.clear();
        }
    };

    // =========================================================
    // ATLAS-BASED animated texture (uses 1 GPU descriptor!)
    // =========================================================
    // All animation frames are packed into a single sprite-sheet atlas.
    // Animation is achieved by computing UV coordinates for the current frame.
    // This avoids descriptor heap exhaustion which caused nvwgf2umx.dll crashes.
    struct AnimatedTexture
    {
        // The single atlas texture (1 GPU descriptor)
        BackgroundTexture AtlasTexture;

        // Atlas layout metadata
        int AtlasCols = 0;      // Number of columns in the grid
        int AtlasRows = 0;      // Number of rows in the grid
        int FrameWidth = 0;     // Width of a single frame in pixels
        int FrameHeight = 0;    // Height of a single frame in pixels
        int TotalFrames = 0;    // Total number of frames

        // Animation state
        int CurrentFrame = 0;
        int Direction = 1; // 1 = forward, -1 = backward (boomerang/ping-pong)
        float FrameTime = 0.0f;
        float FPS = 24.0f;
        bool IsLoaded = false;
        bool LoadAttempted = false;
        int Width = 0;   // Width of a single frame (for external reference)
        int Height = 0;  // Height of a single frame
        bool EnableBoomerang = true;

        // Get the atlas texture ID (always the same single texture)
        ImTextureID GetImTextureID() const
        {
            if (!IsLoaded || !AtlasTexture.IsLoaded)
                return (ImTextureID)0;
            return AtlasTexture.GetImTextureID();
        }

        // Get UV coordinates for the current frame within the atlas
        void GetCurrentUV(ImVec2& uv0, ImVec2& uv1) const
        {
            if (!IsLoaded || AtlasCols == 0 || AtlasRows == 0)
            {
                uv0 = ImVec2(0, 0);
                uv1 = ImVec2(1, 1);
                return;
            }

            int col = CurrentFrame % AtlasCols;
            int row = CurrentFrame / AtlasCols;

            float colF = (float)AtlasCols;
            float rowF = (float)AtlasRows;

            uv0 = ImVec2((float)col / colF, (float)row / rowF);
            uv1 = ImVec2((float)(col + 1) / colF, (float)(row + 1) / rowF);
        }

        void Update(float deltaTime)
        {
            if (!IsLoaded || TotalFrames <= 1)
                return;

            FrameTime += deltaTime;
            float frameDelay = 1.0f / FPS;

            while (FrameTime >= frameDelay)
            {
                FrameTime -= frameDelay;

                if (EnableBoomerang && TotalFrames > 1)
                {
                    // Boomerang/Ping-Pong logic
                    int nextFrame = CurrentFrame + Direction;

                    if (nextFrame >= TotalFrames)
                    {
                        nextFrame = TotalFrames - 2;
                        if (nextFrame < 0) nextFrame = 0;
                        Direction = -1;
                    }
                    else if (nextFrame < 0)
                    {
                        nextFrame = 1;
                        if (nextFrame >= TotalFrames) nextFrame = 0;
                        Direction = 1;
                    }

                    CurrentFrame = nextFrame;
                }
                else
                {
                    // Normal loop
                    CurrentFrame = (CurrentFrame + 1) % TotalFrames;
                }
            }
        }

        void Reset()
        {
            AtlasTexture.Reset();
            AtlasCols = 0;
            AtlasRows = 0;
            FrameWidth = 0;
            FrameHeight = 0;
            TotalFrames = 0;
            CurrentFrame = 0;
            Direction = 1;
            FrameTime = 0.0f;
            IsLoaded = false;
            LoadAttempted = false;
            Width = 0;
            Height = 0;
        }
    };

    // Global textures
    inline BackgroundTexture g_BackgroundTexture;
    inline BackgroundTexture g_LogoTexture;
    inline AnimatedTexture g_AnimatedLogoTexture;   // Square frames for notifications (logo_frames)
    inline AnimatedTexture g_AnimatedBannerTexture;  // Banner frames for menu title bar (2_logo_frames)

    // Functions implemented in TextureManager.cpp
    bool LoadBackgroundTexture(const std::string& filepath);
    bool LoadLogoTexture(const std::string& filepath);
    bool LoadAnimatedLogoTexture(const std::string& folderPath, float fps = 24.0f);
	AnimatedTexture* GetNotificationLogoTexture(ImVec4 colorize = ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
    void DrawSidebarLogo(ImDrawList* drawList, ImVec2 min, ImVec2 max, float opacity,
        ImVec4 colorize = ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
    void DrawBackgroundImage(ImDrawList* drawList, ImVec2 pos, ImVec2 size, float opacity,
        float rounding = 0.0f, ImDrawFlags roundingFlags = 0);
    void DrawSidebarLogoTinted(ImDrawList* drawList, ImVec2 min, ImVec2 max, float opacity, ImVec4 tint);
    void RequestBackgroundImage(const std::string& path);
    void RequestClearBackgroundImage();
    std::string GetBackgroundImagePath();
    void TryLoadBackgroundFromDocuments();
    void TryLoadLogoFromDocuments();
    void TryLoadAnimatedLogoFromDocuments();
    void TryLoadAnimatedBannerFromDocuments();
}
