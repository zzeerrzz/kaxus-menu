#pragma once
// stb_image - public domain image loader
// Minimal version for PNG/JPG loading

#ifndef STBI_INCLUDE_STB_IMAGE_H
#define STBI_INCLUDE_STB_IMAGE_H

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

// Use Windows GDI+ for image loading (simpler, already available)
#include <Windows.h>
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")

namespace Nexus
{
    struct ImageData
    {
        unsigned char* pixels = nullptr;
        int width = 0;
        int height = 0;
        int channels = 4; // RGBA
        
        bool IsValid() const { return pixels != nullptr && width > 0 && height > 0; }
        
        void Free()
        {
            if (pixels)
            {
                delete[] pixels;
                pixels = nullptr;
            }
            width = height = 0;
        }
    };
    
    // Load image using GDI+
    inline ImageData LoadImageFromFile(const std::wstring& filepath)
    {
        ImageData result;
        
        // Initialize GDI+
        Gdiplus::GdiplusStartupInput gdiplusStartupInput;
        ULONG_PTR gdiplusToken;
        Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, NULL);
        
        // Load image
        Gdiplus::Bitmap* bitmap = Gdiplus::Bitmap::FromFile(filepath.c_str());
        if (bitmap && bitmap->GetLastStatus() == Gdiplus::Ok)
        {
            result.width = bitmap->GetWidth();
            result.height = bitmap->GetHeight();
            result.channels = 4;
            result.pixels = new unsigned char[result.width * result.height * 4];
            
            Gdiplus::BitmapData bitmapData;
            Gdiplus::Rect rect(0, 0, result.width, result.height);
            
            if (bitmap->LockBits(&rect, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &bitmapData) == Gdiplus::Ok)
            {
                unsigned char* src = (unsigned char*)bitmapData.Scan0;
                unsigned char* dst = result.pixels;
                
                for (int y = 0; y < result.height; y++)
                {
                    unsigned char* srcRow = src + y * bitmapData.Stride;
                    for (int x = 0; x < result.width; x++)
                    {
                        // GDI+ is BGRA, we need RGBA
                        dst[0] = srcRow[2]; // R
                        dst[1] = srcRow[1]; // G
                        dst[2] = srcRow[0]; // B
                        dst[3] = srcRow[3]; // A
                        dst += 4;
                        srcRow += 4;
                    }
                }
                
                bitmap->UnlockBits(&bitmapData);
            }
            else
            {
                result.Free();
            }
            
            delete bitmap;
        }
        
        Gdiplus::GdiplusShutdown(gdiplusToken);
        return result;
    }
    
    // String conversion helper
    inline std::wstring StringToWString(const std::string& str)
    {
        if (str.empty()) return std::wstring();
        int size_needed = MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), NULL, 0);
        std::wstring wstrTo(size_needed, 0);
        MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), &wstrTo[0], size_needed);
        return wstrTo;
    }
    
    inline ImageData LoadImageFromFile(const std::string& filepath)
    {
        return LoadImageFromFile(StringToWString(filepath));
    }
}

#endif // STBI_INCLUDE_STB_IMAGE_H
