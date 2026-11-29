#include "TextureManager.hpp"
#include "VideoTexture.hpp"
#include "Renderer.hpp"
#include "ImageLoader.hpp"
#include <filesystem>
#include <algorithm>
#include <memory>
#include <unordered_map>
#include <ShlObj.h>
#include <cmath>
#include <iostream>
#define LOG(level) std::clog << "\n"

namespace Nexus
{
    // Get Documents/Nexus path
    static std::string GetNexusDocumentsPath()
    {
        char path[MAX_PATH];
        if (SUCCEEDED(SHGetFolderPathA(NULL, CSIDL_PERSONAL, NULL, 0, path)))
        {
            return std::string(path) + "\\Nexus";
        }
        return "";
    }

    // Find background image in Documents/Nexus
    static std::string FindBackgroundImage()
    {
        std::string basePath = GetNexusDocumentsPath();
        if (basePath.empty()) return "";
        
        // Check for different filenames and formats
        std::vector<std::string> names = {"bg", "background"};
        std::vector<std::string> extensions = {".png", ".jpg", ".jpeg", ".PNG", ".JPG", ".JPEG"};
        
        for (const auto& name : names)
        {
            for (const auto& ext : extensions)
            {
                std::string fullPath = basePath + "\\" + name + ext;
                if (std::filesystem::exists(fullPath))
                {
                    return fullPath;
                }
            }
        }
        
        return "";
    }

    // Generic texture loader - loads a single image into a BackgroundTexture
    static bool LoadTextureInternal(const std::string& filepath, BackgroundTexture& outTexture)
    {
        if (filepath.empty() || !std::filesystem::exists(filepath))
            return false;

        ImageData imageData = LoadImageFromFile(filepath);
        if (!imageData.IsValid())
            return false;

        // Oversized images would take hundreds of MB of VRAM for a menu background.
        if (imageData.width > 8192 || imageData.height > 8192)
        {
            LOG(WARNING) << "Image too large (max 8192x8192): " << filepath;
            imageData.Free();
            return false;
        }

        auto& renderer = Renderer::GetInstance();
        ID3D12Device* device = renderer.m_Device.Get();
        if (!device)
        {
            imageData.Free();
            return false;
        }

        // Safety: check if heap allocator has free slots
        if (renderer.m_HeapAllocator.FreeIndices.Size <= 0)
        {
            LOG(WARNING) << "Descriptor heap full, cannot load texture: " << filepath;
            imageData.Free();
            return false;
        }

        // Allocate descriptor
        // A texture that already owns a descriptor (swapped background slots) keeps it.
        if (outTexture.CpuHandle.ptr == 0)
            renderer.m_HeapAllocator.Alloc(&outTexture.CpuHandle, &outTexture.GpuHandle);

        // Create texture resource
        D3D12_HEAP_PROPERTIES heapProps = {};
        heapProps.Type = D3D12_HEAP_TYPE_DEFAULT;

        D3D12_RESOURCE_DESC desc = {};
        desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        desc.Width = imageData.width;
        desc.Height = imageData.height;
        desc.DepthOrArraySize = 1;
        desc.MipLevels = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
        desc.Flags = D3D12_RESOURCE_FLAG_NONE;

        HRESULT hr = device->CreateCommittedResource(
            &heapProps, D3D12_HEAP_FLAG_NONE, &desc,
            D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
            IID_PPV_ARGS(&outTexture.Resource));

        if (FAILED(hr))
        {
            LOG(WARNING) << "Failed to create texture resource (HRESULT: " << std::hex << hr << ")";
            imageData.Free();
            return false;
        }

        // Create upload buffer
        UINT64 uploadPitch = (imageData.width * 4 + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1u)
            & ~(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1u);
        UINT64 uploadSize = imageData.height * uploadPitch;

        D3D12_HEAP_PROPERTIES uploadHeapProps = {};
        uploadHeapProps.Type = D3D12_HEAP_TYPE_UPLOAD;

        D3D12_RESOURCE_DESC uploadDesc = {};
        uploadDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        uploadDesc.Width = uploadSize;
        uploadDesc.Height = 1;
        uploadDesc.DepthOrArraySize = 1;
        uploadDesc.MipLevels = 1;
        uploadDesc.Format = DXGI_FORMAT_UNKNOWN;
        uploadDesc.SampleDesc.Count = 1;
        uploadDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

        hr = device->CreateCommittedResource(
            &uploadHeapProps, D3D12_HEAP_FLAG_NONE, &uploadDesc,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
            IID_PPV_ARGS(&outTexture.UploadBuffer));

        if (FAILED(hr))
        {
            outTexture.Resource.Reset();
            imageData.Free();
            return false;
        }

        // Copy pixel data
        void* mapped = nullptr;
        D3D12_RANGE range = { 0, 0 };
        hr = outTexture.UploadBuffer->Map(0, &range, &mapped);
        if (SUCCEEDED(hr))
        {
            for (int y = 0; y < imageData.height; y++)
            {
                memcpy((unsigned char*)mapped + y * uploadPitch,
                    imageData.pixels + y * imageData.width * 4,
                    imageData.width * 4);
            }
            outTexture.UploadBuffer->Unmap(0, nullptr);
        }

        // Copy from upload buffer to texture
        ComPtr<ID3D12CommandAllocator> cmdAlloc;
        ComPtr<ID3D12GraphicsCommandList> cmdList;
        
        hr = device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&cmdAlloc));
        if (FAILED(hr)) return false;

        hr = device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, cmdAlloc.Get(), nullptr, IID_PPV_ARGS(&cmdList));
        if (FAILED(hr)) return false;

        D3D12_TEXTURE_COPY_LOCATION srcLocation = {};
        srcLocation.pResource = outTexture.UploadBuffer.Get();
        srcLocation.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        srcLocation.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        srcLocation.PlacedFootprint.Footprint.Width = imageData.width;
        srcLocation.PlacedFootprint.Footprint.Height = imageData.height;
        srcLocation.PlacedFootprint.Footprint.Depth = 1;
        srcLocation.PlacedFootprint.Footprint.RowPitch = (UINT)uploadPitch;

        D3D12_TEXTURE_COPY_LOCATION dstLocation = {};
        dstLocation.pResource = outTexture.Resource.Get();
        dstLocation.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dstLocation.SubresourceIndex = 0;

        cmdList->CopyTextureRegion(&dstLocation, 0, 0, 0, &srcLocation, nullptr);

        D3D12_RESOURCE_BARRIER barrier = {};
        barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barrier.Transition.pResource = outTexture.Resource.Get();
        barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
        barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        cmdList->ResourceBarrier(1, &barrier);
        cmdList->Close();

        ID3D12CommandList* cmdLists[] = { cmdList.Get() };
        renderer.m_CommandQueue->ExecuteCommandLists(1, cmdLists);

        ComPtr<ID3D12Fence> fence;
        HANDLE fenceEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
        device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence));
        renderer.m_CommandQueue->Signal(fence.Get(), 1);
        fence->SetEventOnCompletion(1, fenceEvent);
        WaitForSingleObject(fenceEvent, INFINITE);
        CloseHandle(fenceEvent);

        D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
        srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srvDesc.Texture2D.MipLevels = 1;
        device->CreateShaderResourceView(outTexture.Resource.Get(), &srvDesc, outTexture.CpuHandle);

        outTexture.Width = imageData.width;
        outTexture.Height = imageData.height;
        outTexture.IsLoaded = true;
        outTexture.LoadedPath = filepath;

        imageData.Free();
        return true;
    }

    bool LoadBackgroundTexture(const std::string& filepath)
    {
        return LoadTextureInternal(filepath, g_BackgroundTexture);
    }

    bool LoadLogoTexture(const std::string& filepath)
    {
        return LoadTextureInternal(filepath, g_LogoTexture);
    }

    // Background swaps use two descriptor slots: the new image is uploaded into the spare slot, then the slots
    // are exchanged. The slot that was just retired is only reused several frames later, when the GPU is done.
    static BackgroundTexture s_BackgroundSpare;
    static int s_BackgroundSwapFrame = -1000;
    static std::string s_PendingBackgroundPath;
    static bool s_PendingBackgroundClear = false;

    static void RemoveBackgroundFilesInDocuments()
    {
        const std::string basePath = GetNexusDocumentsPath();
        if (basePath.empty()) return;
        for (const char* name : {"bg", "background"})
            for (const char* ext : {".png", ".jpg", ".jpeg", ".PNG", ".JPG", ".JPEG"})
            {
                std::error_code ec;
                std::filesystem::remove(basePath + "\\" + name + ext, ec);
            }
    }

    void RequestBackgroundImage(const std::string& path)
    {
        s_PendingBackgroundPath = path;
        s_PendingBackgroundClear = false;
    }

    void RequestClearBackgroundImage()
    {
        s_PendingBackgroundClear = true;
        s_PendingBackgroundPath.clear();
    }

    std::string GetBackgroundImagePath()
    {
        return FindBackgroundImage();
    }

    static bool SwapInBackgroundImage(const std::string& source)
    {
        const std::string basePath = GetNexusDocumentsPath();
        if (basePath.empty() || !std::filesystem::exists(source))
            return false;

        // Keep a copy in Documents\Nexus so the choice survives the original file being moved or deleted.
        std::string stored = source;
        std::error_code ec;
        std::string extension = std::filesystem::path(source).extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        const std::string destination = basePath + "\\background" + extension;
        if (!std::filesystem::equivalent(source, destination, ec))
        {
            RemoveBackgroundFilesInDocuments();
            std::filesystem::create_directories(basePath, ec);
            std::filesystem::copy_file(source, destination, std::filesystem::copy_options::overwrite_existing, ec);
            if (!ec)
                stored = destination;
        }

        const auto cpu = s_BackgroundSpare.CpuHandle;
        const auto gpu = s_BackgroundSpare.GpuHandle;
        s_BackgroundSpare.Resource.Reset();
        s_BackgroundSpare.UploadBuffer.Reset();
        s_BackgroundSpare.IsLoaded = false;
        s_BackgroundSpare.CpuHandle = cpu;
        s_BackgroundSpare.GpuHandle = gpu;
        if (!LoadTextureInternal(stored, s_BackgroundSpare))
        {
            LOG(WARNING) << "Could not load background image: " << stored;
            return false;
        }
        std::swap(g_BackgroundTexture, s_BackgroundSpare);
        g_BackgroundTexture.LoadAttempted = true;
        s_BackgroundSwapFrame = ImGui::GetFrameCount();
        LOG(INFO) << "Background image set: " << stored;
        return true;
    }

    void TryLoadBackgroundFromDocuments()
    {
        if (s_PendingBackgroundClear)
        {
            s_PendingBackgroundClear = false;
            RemoveBackgroundFilesInDocuments();
            g_BackgroundTexture.IsLoaded = false;
            g_BackgroundTexture.LoadAttempted = true;
            return;
        }
        if (!s_PendingBackgroundPath.empty())
        {
            if (ImGui::GetFrameCount() - s_BackgroundSwapFrame >= 6)
            {
                const std::string path = std::move(s_PendingBackgroundPath);
                s_PendingBackgroundPath.clear();
                SwapInBackgroundImage(path);
            }
            return;
        }

        if (g_BackgroundTexture.LoadAttempted)
            return;

        g_BackgroundTexture.LoadAttempted = true;
        std::string imagePath = FindBackgroundImage();
        if (!imagePath.empty())
        {
            LOG(INFO) << "Found background image: " << imagePath;
            LoadBackgroundTexture(imagePath);
        }
    }

    void TryLoadLogoFromDocuments()
    {
        if (g_LogoTexture.LoadAttempted)
            return;

        g_LogoTexture.LoadAttempted = true;
        std::string basePath = GetNexusDocumentsPath();
        if (basePath.empty()) return;

        std::string logoPath = basePath + "\\500x500_logo.png";
        if (std::filesystem::exists(logoPath))
        {
            LOG(INFO) << "Found logo image: " << logoPath;
            LoadLogoTexture(logoPath);
        }
    }

    // =========================================================
    // SPRITE SHEET ATLAS APPROACH for animated logo
    // =========================================================
    // Instead of creating N separate GPU textures (each needing a descriptor),
    // we composite all frames into ONE large atlas texture on the CPU,
    // upload it as a single GPU resource with a single descriptor,
    // and animate by changing UV coordinates.
    // This completely avoids descriptor heap exhaustion.

    // Helper: Load an image from file and return raw pixel data
    struct RawFrame {
        std::vector<unsigned char> pixels;
        int width = 0;
        int height = 0;
    };

    static void ReplacePurpleHue(RawFrame& frame, const ImVec4& replacement)
    {
        float targetHue = 0.0f;
        float targetSaturation = 0.0f;
        float targetValue = 0.0f;
        ImGui::ColorConvertRGBtoHSV(replacement.x, replacement.y, replacement.z,
            targetHue, targetSaturation, targetValue);

        const size_t pixelCount = static_cast<size_t>(frame.width) * frame.height;
        for (size_t pixel = 0; pixel < pixelCount; ++pixel)
        {
            auto* rgba = frame.pixels.data() + pixel * 4;
            float r = rgba[0] / 255.0f;
            float g = rgba[1] / 255.0f;
            float b = rgba[2] / 255.0f;
            float hue = 0.0f;
            float saturation = 0.0f;
            float value = 0.0f;
            ImGui::ColorConvertRGBtoHSV(r, g, b, hue, saturation, value);

            // The official animation uses a violet material around 230-325 degrees.
            // Neutral whites, greys, black matte and specular highlights stay untouched.
            if (saturation < 0.16f || hue < 0.64f || hue > 0.90f)
                continue;

            const float recoloredSaturation = targetSaturation < 0.05f
                ? 0.0f
                : std::clamp(saturation * (0.65f + 0.35f * targetSaturation), 0.0f, 1.0f);
            ImGui::ColorConvertHSVtoRGB(targetHue, recoloredSaturation, value, r, g, b);
            rgba[0] = static_cast<unsigned char>(std::clamp(r, 0.0f, 1.0f) * 255.0f + 0.5f);
            rgba[1] = static_cast<unsigned char>(std::clamp(g, 0.0f, 1.0f) * 255.0f + 0.5f);
            rgba[2] = static_cast<unsigned char>(std::clamp(b, 0.0f, 1.0f) * 255.0f + 0.5f);
        }
    }

    static RawFrame LoadRawFrame(const std::string& filepath)
    {
        RawFrame result;
        ImageData img = LoadImageFromFile(filepath);
        if (!img.IsValid()) return result;

        result.width = img.width;
        result.height = img.height;
        result.pixels.resize(img.width * img.height * 4);
        memcpy(result.pixels.data(), img.pixels, img.width * img.height * 4);
        img.Free();
        return result;
    }

    static bool LoadAnimatedTextureInternal(const std::string& folderPath, float fps, AnimatedTexture& targetTexture,
        bool sidebarLogo = false, const ImVec4* purpleReplacement = nullptr, bool grayscale = false)
    {
        if (folderPath.empty() || !std::filesystem::exists(folderPath))
        {
            LOG(WARNING) << "Animated texture folder not found: " << folderPath;
            return false;
        }

        targetTexture.Reset();
        targetTexture.FPS = fps;

        // Collect all frame paths
        std::vector<std::string> framePaths;
        for (const auto& entry : std::filesystem::directory_iterator(folderPath))
        {
            if (entry.is_regular_file())
            {
                std::string ext = entry.path().extension().string();
                if (ext == ".png" || ext == ".PNG")
                {
                    framePaths.push_back(entry.path().string());
                }
            }
        }

        // Sort by filename
        std::sort(framePaths.begin(), framePaths.end());

        if (framePaths.empty())
        {
            LOG(WARNING) << "No PNG frames found in: " << folderPath;
            return false;
        }

        LOG(INFO) << "Found " << framePaths.size() << " frames in folder";

        // SAFETY: Sample down to MAX_FRAMES to keep atlas size reasonable
        // With 500x500 frames and 16 frames = 2000x2000 atlas = ~16MB VRAM (very safe)
        // The original banner ends with a clean turn against black. Keep that
        // continuous sequence for the sidebar and leave the banner itself intact.
        if (sidebarLogo && framePaths.size() >= 151
            && std::filesystem::path(framePaths[106]).stem() == "frame_0106"
            && std::filesystem::path(framePaths[150]).stem() == "frame_0150")
        {
            framePaths = {framePaths.begin() + 106, framePaths.begin() + 151};
        }
        const size_t MAX_FRAMES = sidebarLogo ? 48 : 16;
        std::vector<std::string> selectedPaths;
        
        if (framePaths.size() <= MAX_FRAMES)
        {
            selectedPaths = framePaths;
        }
        else
        {
            float step = (float)framePaths.size() / (float)MAX_FRAMES;
            for (float i = 0; i < framePaths.size() && selectedPaths.size() < MAX_FRAMES; i += step)
            {
                size_t idx = (size_t)i;
                if (idx < framePaths.size())
                    selectedPaths.push_back(framePaths[idx]);
            }
        }

        LOG(INFO) << "Loading " << selectedPaths.size() << " frames for atlas (sampled from " << framePaths.size() << ")";

        // Step 1: Load all frames into CPU memory
        std::vector<RawFrame> rawFrames;
        int frameW = 0, frameH = 0;

        for (const auto& path : selectedPaths)
        {
            RawFrame frame = LoadRawFrame(path);
            if (frame.width == 0 || frame.height == 0)
            {
                LOG(WARNING) << "Failed to load frame: " << path;
                continue;
            }

            // Color replacement is independent from the banner-specific crop. This lets
            // the notification animation use the same selective purple-only processing.
            if (purpleReplacement)
                ReplacePurpleHue(frame, *purpleReplacement);

            if (sidebarLogo)
            {
                // Crop out the video borders and key the near-black matte.
                // Transparent pixels let the same panel surface show through.
                const int width = std::min(frame.width, frame.height);
                const int left = (frame.width - width) / 2;
                std::vector<unsigned char> cropped(width * frame.height * 4);
                for (int y = 0; y < frame.height; ++y)
                {
                    for (int x = 0; x < width; ++x)
                    {
                        const auto* src = &frame.pixels[(y * frame.width + left + x) * 4];
                        auto* dst = &cropped[(y * width + x) * 4];
                        std::memcpy(dst, src, 4);
                        const int brightness = std::max({src[0], src[1], src[2]});
                        dst[3] = static_cast<unsigned char>(src[3] * std::clamp(brightness - 7, 0, 17) / 17);
                    }
                }
                frame.pixels = std::move(cropped);
                frame.width = width;
            }

            if (grayscale)
            {
                // Value-only copy: multiplied by the accent at draw time it gives a logo of any color
                // without re-uploading a texture per color.
                const size_t count = static_cast<size_t>(frame.width) * frame.height;
                for (size_t pixel = 0; pixel < count; ++pixel)
                {
                    auto* rgba = frame.pixels.data() + pixel * 4;
                    const int value = std::min(255, static_cast<int>(std::max({rgba[0], rgba[1], rgba[2]}) * 1.15f));
                    rgba[0] = rgba[1] = rgba[2] = static_cast<unsigned char>(value);
                }
            }

            if (frameW == 0)
            {
                frameW = frame.width;
                frameH = frame.height;
            }
            else if (frame.width != frameW || frame.height != frameH)
            {
                // Skip frames with mismatched dimensions
                LOG(WARNING) << "Skipping frame with mismatched dimensions: " << path;
                continue;
            }

            rawFrames.push_back(std::move(frame));
        }

        if (rawFrames.empty())
        {
            LOG(FATAL) << "No frames loaded successfully for atlas";
            return false;
        }

        // Step 2: Calculate atlas layout (square-ish grid)
        int numFrames = (int)rawFrames.size();
        int cols = (int)std::ceil(std::sqrt((double)numFrames));
        int rows = (int)std::ceil((double)numFrames / cols);
        int atlasW = cols * frameW;
        int atlasH = rows * frameH;

        LOG(INFO) << "Building atlas: " << atlasW << "x" << atlasH 
                  << " (" << cols << "x" << rows << " grid, " << numFrames << " frames of " << frameW << "x" << frameH << ")";

        // Step 3: Composite all frames into a single RGBA buffer
        std::vector<unsigned char> atlasPixels(atlasW * atlasH * 4, 0);

        for (int i = 0; i < numFrames; i++)
        {
            int col = i % cols;
            int row = i / cols;
            int offsetX = col * frameW;
            int offsetY = row * frameH;

            const auto& frame = rawFrames[i];
            for (int y = 0; y < frameH; y++)
            {
                memcpy(
                    &atlasPixels[((offsetY + y) * atlasW + offsetX) * 4],
                    &frame.pixels[y * frameW * 4],
                    frameW * 4
                );
            }
        }

        // Step 4: Upload atlas as a SINGLE GPU texture (1 descriptor!)
        auto& renderer = Renderer::GetInstance();
        ID3D12Device* device = renderer.m_Device.Get();
        if (!device)
        {
            LOG(WARNING) << "No D3D12 device for atlas upload";
            return false;
        }

        if (renderer.m_HeapAllocator.FreeIndices.Size <= 0)
        {
            LOG(WARNING) << "Descriptor heap full, cannot load animated atlas";
            return false;
        }

        BackgroundTexture& atlas = targetTexture.AtlasTexture;

        // Create GPU texture resource for the atlas
        D3D12_HEAP_PROPERTIES heapProps = {};
        heapProps.Type = D3D12_HEAP_TYPE_DEFAULT;

        D3D12_RESOURCE_DESC texDesc = {};
        texDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        texDesc.Width = atlasW;
        texDesc.Height = atlasH;
        texDesc.DepthOrArraySize = 1;
        texDesc.MipLevels = 1;
        texDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        texDesc.SampleDesc.Count = 1;
        texDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
        texDesc.Flags = D3D12_RESOURCE_FLAG_NONE;

        HRESULT hr = device->CreateCommittedResource(
            &heapProps, D3D12_HEAP_FLAG_NONE, &texDesc,
            D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
            IID_PPV_ARGS(&atlas.Resource));

        if (FAILED(hr))
        {
            LOG(WARNING) << "Failed to create atlas texture resource";
            return false;
        }

        // Upload buffer
        UINT64 uploadPitch = (atlasW * 4 + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1u)
            & ~(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1u);
        UINT64 uploadSize = atlasH * uploadPitch;

        D3D12_HEAP_PROPERTIES uploadHeapProps = {};
        uploadHeapProps.Type = D3D12_HEAP_TYPE_UPLOAD;

        D3D12_RESOURCE_DESC uploadDesc = {};
        uploadDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        uploadDesc.Width = uploadSize;
        uploadDesc.Height = 1;
        uploadDesc.DepthOrArraySize = 1;
        uploadDesc.MipLevels = 1;
        uploadDesc.Format = DXGI_FORMAT_UNKNOWN;
        uploadDesc.SampleDesc.Count = 1;
        uploadDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

        hr = device->CreateCommittedResource(
            &uploadHeapProps, D3D12_HEAP_FLAG_NONE, &uploadDesc,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
            IID_PPV_ARGS(&atlas.UploadBuffer));

        if (FAILED(hr))
        {
            atlas.Resource.Reset();
            return false;
        }

        // Map and copy atlas pixels
        void* mapped = nullptr;
        D3D12_RANGE range = { 0, 0 };
        hr = atlas.UploadBuffer->Map(0, &range, &mapped);
        if (SUCCEEDED(hr))
        {
            for (int y = 0; y < atlasH; y++)
            {
                memcpy(
                    (unsigned char*)mapped + y * uploadPitch,
                    &atlasPixels[y * atlasW * 4],
                    atlasW * 4
                );
            }
            atlas.UploadBuffer->Unmap(0, nullptr);
        }

        // Execute GPU copy
        ComPtr<ID3D12CommandAllocator> cmdAlloc;
        ComPtr<ID3D12GraphicsCommandList> cmdList;

        hr = device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&cmdAlloc));
        if (FAILED(hr)) return false;

        hr = device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, cmdAlloc.Get(), nullptr, IID_PPV_ARGS(&cmdList));
        if (FAILED(hr)) return false;

        D3D12_TEXTURE_COPY_LOCATION srcLoc = {};
        srcLoc.pResource = atlas.UploadBuffer.Get();
        srcLoc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        srcLoc.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        srcLoc.PlacedFootprint.Footprint.Width = atlasW;
        srcLoc.PlacedFootprint.Footprint.Height = atlasH;
        srcLoc.PlacedFootprint.Footprint.Depth = 1;
        srcLoc.PlacedFootprint.Footprint.RowPitch = (UINT)uploadPitch;

        D3D12_TEXTURE_COPY_LOCATION dstLoc = {};
        dstLoc.pResource = atlas.Resource.Get();
        dstLoc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dstLoc.SubresourceIndex = 0;

        cmdList->CopyTextureRegion(&dstLoc, 0, 0, 0, &srcLoc, nullptr);

        D3D12_RESOURCE_BARRIER barrier = {};
        barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barrier.Transition.pResource = atlas.Resource.Get();
        barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
        barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        cmdList->ResourceBarrier(1, &barrier);
        cmdList->Close();

        ID3D12CommandList* cmdLists[] = { cmdList.Get() };
        renderer.m_CommandQueue->ExecuteCommandLists(1, cmdLists);

        ComPtr<ID3D12Fence> fence;
        HANDLE fenceEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
        device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence));
        renderer.m_CommandQueue->Signal(fence.Get(), 1);
        fence->SetEventOnCompletion(1, fenceEvent);
        WaitForSingleObject(fenceEvent, INFINITE);
        CloseHandle(fenceEvent);

        D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
        srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srvDesc.Texture2D.MipLevels = 1;
        renderer.m_HeapAllocator.Alloc(&atlas.CpuHandle, &atlas.GpuHandle);
        device->CreateShaderResourceView(atlas.Resource.Get(), &srvDesc, atlas.CpuHandle);

        atlas.Width = atlasW;
        atlas.Height = atlasH;
        atlas.IsLoaded = true;

        // Step 5: Store atlas metadata for UV calculation
        targetTexture.AtlasCols = cols;
        targetTexture.AtlasRows = rows;
        targetTexture.FrameWidth = frameW;
        targetTexture.FrameHeight = frameH;
        targetTexture.TotalFrames = numFrames;
        targetTexture.Width = frameW;
        targetTexture.Height = frameH;
        targetTexture.IsLoaded = true;
        targetTexture.CurrentFrame = 0;
        targetTexture.FrameTime = 0.0f;

        // Free CPU atlas pixels (they've been uploaded to GPU)
        // atlasPixels goes out of scope automatically

        LOG(INFO) << "Animated texture atlas loaded: " << numFrames << " frames, atlas " 
                  << atlasW << "x" << atlasH << " (1 GPU descriptor used)";

        return true;
    }

    // Public wrapper for logo (notifications)
    bool LoadAnimatedLogoTexture(const std::string& folderPath, float fps)
    {
        return LoadAnimatedTextureInternal(folderPath, fps, g_AnimatedLogoTexture);
    }

    void TryLoadAnimatedLogoFromDocuments()
    {
        // Load animated logo frames from Documents/Nexus/logo_frames folder (for notifications)
        static bool attempted = false;
        if (attempted) return;
        attempted = true;

        std::string basePath = GetNexusDocumentsPath();
        if (basePath.empty()) return;

        std::string framesPath = basePath + "\\logo_frames";
        if (!std::filesystem::exists(framesPath))
        {
            LOG(INFO) << "No logo_frames folder found, skipping animated logo";
            return;
        }

        LOG(INFO) << "Loading animated logo (Atlas Mode - single GPU texture)...";
        if (LoadAnimatedTextureInternal(framesPath, 10.0f, g_AnimatedLogoTexture))
        {
            LOG(INFO) << "Animated logo loaded successfully!";
        }
    }

	AnimatedTexture* GetNotificationLogoTexture(ImVec4 colorize)
	{
		TryLoadAnimatedLogoFromDocuments();
		AnimatedTexture* logo = &g_AnimatedLogoTexture;
		const bool requestColorization = colorize.x < 0.999f || colorize.y < 0.999f || colorize.z < 0.999f;
		if (!requestColorization)
			return logo->IsLoaded ? logo : nullptr;

		static std::unordered_map<uint32_t, std::unique_ptr<AnimatedTexture>> colorizedLogos;
		const auto channel = [](float value) {
			return static_cast<uint32_t>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f);
		};
		const uint32_t colorKey = channel(colorize.x) | (channel(colorize.y) << 8) | (channel(colorize.z) << 16);
		auto& variant = colorizedLogos[colorKey];
		if (!variant)
		{
			variant = std::make_unique<AnimatedTexture>();
			const std::string basePath = GetNexusDocumentsPath();
			const std::string framesPath = basePath.empty() ? std::string{} : basePath + "\\logo_frames";
			if (!framesPath.empty())
				LoadAnimatedTextureInternal(framesPath, 10.0f, *variant, false, &colorize);
			variant->LoadAttempted = true;
		}
		return variant->IsLoaded ? variant.get() : (logo->IsLoaded ? logo : nullptr);
	}

    void TryLoadAnimatedBannerFromDocuments()
    {
        // Load banner frames from Documents/Nexus/2_logo_frames folder (for menu title bar)
        static bool attempted = false;
        if (attempted) return;
        attempted = true;

        std::string basePath = GetNexusDocumentsPath();
        if (basePath.empty()) return;

        std::string framesPath = basePath + "\\2_logo_frames";
        if (!std::filesystem::exists(framesPath))
        {
            LOG(INFO) << "No 2_logo_frames folder found, skipping animated banner";
            return;
        }

        LOG(INFO) << "Loading animated banner (Atlas Mode - single GPU texture)...";
        if (LoadAnimatedTextureInternal(framesPath, 10.0f, g_AnimatedBannerTexture))
        {
            LOG(INFO) << "Animated banner loaded successfully!";
        }
    }

    void DrawSidebarLogo(ImDrawList* drawList, ImVec2 min, ImVec2 max, float opacity, ImVec4 colorize)
    {
        if (opacity <= 0.0f)
            return;

        static AnimatedTexture originalLogo;
        static std::unordered_map<uint32_t, std::unique_ptr<AnimatedTexture>> colorizedLogos;
        const std::string basePath = GetNexusDocumentsPath();
        const std::string framesPath = basePath.empty() ? std::string{} : basePath + "\\2_logo_frames";

        if (!originalLogo.LoadAttempted)
        {
            if (!framesPath.empty())
                LoadAnimatedTextureInternal(framesPath, 24.0f, originalLogo, true);
            originalLogo.LoadAttempted = true;
        }

        AnimatedTexture* logo = &originalLogo;
        const bool requestColorization = colorize.x < 0.999f || colorize.y < 0.999f || colorize.z < 0.999f;
        if (requestColorization && !framesPath.empty())
        {
            const auto channel = [](float value) {
                return static_cast<uint32_t>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f);
            };
            const uint32_t colorKey = channel(colorize.x) | (channel(colorize.y) << 8) | (channel(colorize.z) << 16);
            auto& variant = colorizedLogos[colorKey];
            if (!variant)
            {
                variant = std::make_unique<AnimatedTexture>();
                LoadAnimatedTextureInternal(framesPath, 24.0f, *variant, true, &colorize);
                variant->LoadAttempted = true;
            }
            if (variant->IsLoaded)
                logo = variant.get();
        }

        const ImTextureID texture = logo->GetImTextureID();
        if (!texture)
            return;

        logo->Update(ImGui::GetIO().DeltaTime);
        const float size = std::min((max.x - min.x) * 0.38f, (max.y - min.y) * 0.48f);
        const ImVec2 center((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
        const ImVec2 half(size * 0.5f, size * 0.5f);
        ImVec2 uvMin, uvMax;
        logo->GetCurrentUV(uvMin, uvMax);
        const ImVec2 texel(0.5f / logo->AtlasTexture.Width, 0.5f / logo->AtlasTexture.Height);
        drawList->AddImage(texture, center - half, center + half, uvMin + texel, uvMax - texel,
            ImGui::GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, opacity * 0.29f)));
    }

    void DrawBackgroundImage(ImDrawList* drawList, ImVec2 pos, ImVec2 size, float opacity, float rounding, ImDrawFlags roundingFlags)
    {
        if (!g_BackgroundTexture.IsLoaded)
            return;

        ImU32 tintColor = ImGui::GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, opacity));
        float windowAspect = size.x / size.y;
        float imageAspect = (float)g_BackgroundTexture.Width / (float)g_BackgroundTexture.Height;

        ImVec2 uv0(0, 0), uv1(1, 1);
        if (windowAspect > imageAspect)
        {
            float scale = windowAspect / imageAspect;
            float offset = (1.0f - 1.0f / scale) / 2.0f;
            uv0.y = offset;
            uv1.y = 1.0f - offset;
        }
        else
        {
            float scale = imageAspect / windowAspect;
            float offset = (1.0f - 1.0f / scale) / 2.0f;
            uv0.x = offset;
            uv1.x = 1.0f - offset;
        }

        if (rounding > 0.0f)
            drawList->AddImageRounded(g_BackgroundTexture.GetImTextureID(), pos, ImVec2(pos.x + size.x, pos.y + size.y), uv0, uv1, tintColor, rounding, roundingFlags);
        else
            drawList->AddImage(g_BackgroundTexture.GetImTextureID(), pos, ImVec2(pos.x + size.x, pos.y + size.y), uv0, uv1, tintColor);
    }

    // =========================================================
    // VideoTexture Implementation (Safe Pre-load Mode)
    // =========================================================

    // Same animation as DrawSidebarLogo, from a single value-only atlas multiplied by `tint` at draw time, so
    // following the accent costs nothing per color change.
    void DrawSidebarLogoTinted(ImDrawList* drawList, ImVec2 min, ImVec2 max, float opacity, ImVec4 tint)
    {
        if (opacity <= 0.0f)
            return;

        static AnimatedTexture grayLogo;
        if (!grayLogo.LoadAttempted)
        {
            const std::string basePath = GetNexusDocumentsPath();
            if (!basePath.empty())
                LoadAnimatedTextureInternal(basePath + "\\2_logo_frames", 24.0f, grayLogo, true, nullptr, true);
            grayLogo.LoadAttempted = true;
        }

        const ImTextureID texture = grayLogo.GetImTextureID();
        if (!texture)
            return;

        grayLogo.Update(ImGui::GetIO().DeltaTime);
        const float size = std::min((max.x - min.x) * 0.38f, (max.y - min.y) * 0.48f);
        const ImVec2 center((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
        const ImVec2 half(size * 0.5f, size * 0.5f);
        ImVec2 uvMin, uvMax;
        grayLogo.GetCurrentUV(uvMin, uvMax);
        const ImVec2 texel(0.5f / grayLogo.AtlasTexture.Width, 0.5f / grayLogo.AtlasTexture.Height);
        drawList->AddImage(texture, center - half, center + half, uvMin + texel, uvMax - texel,
            ImGui::GetColorU32(ImVec4(tint.x, tint.y, tint.z, opacity * 0.32f)));
    }

    VideoTexture::VideoTexture() : m_CurrentFrameIndex(0), m_Timer(0.0f), m_FPS(24.0f), m_IsLoaded(false), m_Width(0), m_Height(0)
    {
    }

    VideoTexture::~VideoTexture()
    {
        m_Frames.clear();
    }

    bool VideoTexture::Load(const std::string& path)
    {
        if (path.empty() || !std::filesystem::exists(path)) return false;

        m_Frames.clear();
        m_CurrentFrameIndex = 0;

        if (std::filesystem::is_directory(path))
        {
            LOG(INFO) << "Scanning video frames (Safe Mode): " << path;
            std::vector<std::string> allPaths;
            for (const auto& entry : std::filesystem::directory_iterator(path))
            {
                if (entry.is_regular_file())
                {
                   std::string ext = entry.path().extension().string();
                   if (ext == ".png" || ext == ".PNG")
                       allPaths.push_back(entry.path().string());
                }
            }
            std::sort(allPaths.begin(), allPaths.end());

            // CRITICAL: Limit to 20 frames MAX to prevent Descriptor Heap overflow.
            const size_t MAX_SAFE_FRAMES = 20;
            std::vector<std::string> framesToLoad;

            if (allPaths.size() <= MAX_SAFE_FRAMES)
            {
                framesToLoad = allPaths;
            }
            else
            {
                float step = (float)allPaths.size() / (float)MAX_SAFE_FRAMES;
                for (float i = 0; i < allPaths.size(); i += step)
                {
                    size_t idx = (size_t)i;
                    if (idx < allPaths.size())
                        framesToLoad.push_back(allPaths[idx]);
                }
            }

            LOG(INFO) << "Loading " << framesToLoad.size() << " frames (sampled from " << allPaths.size() << ")";

            for (const auto& p : framesToLoad)
            {
                BackgroundTexture t;
                if (LoadTextureInternal(p, t))
                {
                    if (m_Width == 0)
                    {
                        m_Width = t.Width;
                        m_Height = t.Height;
                    }
                    m_Frames.push_back(std::move(t));
                }
            }
        }
        
        m_IsLoaded = !m_Frames.empty();
        return m_IsLoaded;
    }

    void VideoTexture::Update(float deltaTime)
    {
        if (!m_IsLoaded || m_Frames.size() <= 1) return;

        m_Timer += deltaTime;
        float delay = 1.0f / m_FPS;

        if (m_Timer >= delay)
        {
            m_Timer -= delay;
            m_CurrentFrameIndex = (m_CurrentFrameIndex + 1) % m_Frames.size();
        }
    }

    ImTextureID VideoTexture::GetImTextureID() const
    {
        if (!m_IsLoaded || m_Frames.empty())
            return (ImTextureID)0;
        
        size_t idx = static_cast<size_t>(m_CurrentFrameIndex);
        if (idx >= m_Frames.size())
            idx = 0;
        
        return m_Frames[idx].GetImTextureID();
    }
    
    bool VideoTexture::IsLoaded() const { return m_IsLoaded; }
    int VideoTexture::GetWidth() const { return m_Width; }
    int VideoTexture::GetHeight() const { return m_Height; }
}
