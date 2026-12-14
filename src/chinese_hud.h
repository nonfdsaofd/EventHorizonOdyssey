#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <GL/gl.h>
#include <algorithm>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

class ChineseHud {
public:
    ChineseHud() = default;
    ~ChineseHud() { release(); }
    ChineseHud(const ChineseHud&) = delete;
    ChineseHud& operator=(const ChineseHud&) = delete;

    bool init(int width, int height) {
        if (!resize(width, height)) return false;
        glGenTextures(1, &texture_);
        glBindTexture(GL_TEXTURE_2D, texture_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        return true;
    }

    bool resize(int width, int height) {
        width = std::max(1, width); height = std::max(1, height);
        if (dc_ && width == width_ && height == height_) return true;
        if (dc_) releaseBitmap();
        width_ = width; height_ = height;
        dc_ = CreateCompatibleDC(nullptr);
        if (!dc_) return false;
        BITMAPINFO bmi = {};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = width_;
        bmi.bmiHeader.biHeight = -height_; // top-down DIB
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;
        dib_ = CreateDIBSection(dc_, &bmi, DIB_RGB_COLORS, &bits_, nullptr, 0);
        if (!dib_ || !bits_) return false;
        oldBitmap_ = (HBITMAP)SelectObject(dc_, dib_);
        rgba_.resize((size_t)width_ * height_ * 4);
        SetBkMode(dc_, TRANSPARENT);
        return true;
    }

    void begin() {
        if (bits_) std::memset(bits_, 0, (size_t)width_ * height_ * 4);
        SetBkMode(dc_, TRANSPARENT);
        SetTextAlign(dc_, TA_LEFT | TA_TOP);
    }

    void text(int x, int y, int size, COLORREF color, const std::wstring& value, bool bold = false, int maxWidth = 0) {
        if (!dc_ || value.empty()) return;
        const unsigned key = (unsigned(size) << 1) | (bold ? 1u : 0u);
        HFONT font = nullptr;
        auto found = fonts_.find(key);
        if (found == fonts_.end()) {
            font = CreateFontW(-size, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL,
                               FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                               OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
                               L"Microsoft YaHei UI");
            fonts_[key] = font;
        } else font = found->second;
        HGDIOBJ old = SelectObject(dc_, font);
        SetTextColor(dc_, color);
        RECT rc = {x, y, maxWidth > 0 ? x + maxWidth : width_ - 8, y + std::max(size * 4, 80)};
        UINT flags = DT_LEFT | DT_TOP | DT_NOPREFIX | (maxWidth > 0 ? DT_WORDBREAK : DT_SINGLELINE);
        DrawTextW(dc_, value.c_str(), (int)value.size(), &rc, flags);
        SelectObject(dc_, old);
    }

    void upload() {
        if (!bits_ || !texture_) return;
        const unsigned char* src = (const unsigned char*)bits_;
        for (size_t i = 0, n = (size_t)width_ * height_; i < n; ++i) {
            const unsigned char b = src[i*4+0], g = src[i*4+1], r = src[i*4+2];
            const unsigned char a = std::max(r, std::max(g,b));
            if (a == 0) {
                rgba_[i*4+0] = rgba_[i*4+1] = rgba_[i*4+2] = rgba_[i*4+3] = 0;
            } else {
                rgba_[i*4+0] = (unsigned char)std::min(255, int(r) * 255 / a);
                rgba_[i*4+1] = (unsigned char)std::min(255, int(g) * 255 / a);
                rgba_[i*4+2] = (unsigned char)std::min(255, int(b) * 255 / a);
                rgba_[i*4+3] = a;
            }
        }
        glBindTexture(GL_TEXTURE_2D, texture_);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width_, height_, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba_.data());
    }

    GLuint texture() const { return texture_; }
    int width() const { return width_; }
    int height() const { return height_; }

    void release() {
        releaseBitmap();
        for (auto& item : fonts_) if (item.second) DeleteObject(item.second);
        fonts_.clear();
        if (texture_) { glDeleteTextures(1, &texture_); texture_ = 0; }
    }

private:
    void releaseBitmap() {
        if (dc_ && oldBitmap_) SelectObject(dc_, oldBitmap_);
        if (dib_) DeleteObject(dib_);
        if (dc_) DeleteDC(dc_);
        dc_ = nullptr; dib_ = nullptr; bits_ = nullptr; oldBitmap_ = nullptr;
    }
    HDC dc_ = nullptr;
    HBITMAP dib_ = nullptr;
    HBITMAP oldBitmap_ = nullptr;
    void* bits_ = nullptr;
    GLuint texture_ = 0;
    int width_ = 0, height_ = 0;
    std::vector<unsigned char> rgba_;
    std::unordered_map<unsigned, HFONT> fonts_;
};
