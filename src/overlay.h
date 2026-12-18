#pragma once
#include <windows.h>
#include <memory>
#include <vector>
#include "snow.h"

namespace snow {
class Overlay {
    HWND window = nullptr;
    HDC dc = nullptr;
    HBITMAP image = nullptr;
    HGDIOBJ original = nullptr;
    uint32_t* pixels = nullptr;
    Field field;
    POINT corner{};
    SIZE size{};
public:
    ~Overlay() {
        if (window) DestroyWindow(window);
        if (original) SelectObject(dc,original);
        if (image) DeleteObject(image);
        if (dc) DeleteDC(dc);
    }
    bool open(const RECT& bounds,int intensity) {
        corner = {bounds.left,bounds.top};
        size = {bounds.right-bounds.left,bounds.bottom-bounds.top};
        if (size.cx<=0 || size.cy<=0 || int64_t(size.cx)*size.cy>64000000) return false;
        window=CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW |
                               WS_EX_NOACTIVATE | WS_EX_TOPMOST,L"SnowDay.Flakes",L"",WS_POPUP,
                               corner.x,corner.y,size.cx,size.cy,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
        if (!window) return false;
        dc=CreateCompatibleDC(nullptr);
        if (!dc) return false;
        BITMAPINFO info{};
        auto& h=info.bmiHeader;
        h.biSize=sizeof(h); h.biWidth=size.cx; h.biHeight=-size.cy;
        h.biPlanes=1; h.biBitCount=32; h.biCompression=BI_RGB;
        void* bits=nullptr;
        image=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
        if (!image || !bits) return false;
        pixels=static_cast<uint32_t*>(bits);
        original=SelectObject(dc,image);
        if (!original || original==HGDI_ERROR) { original=nullptr; return false; }
        std::fill(pixels,pixels+size.cx*size.cy,0u);
        field.reset(size.cx,size.cy,intensity,GetTickCount()+uint32_t(corner.x)+uint32_t(corner.y)*7531u);
        if (!update(0,0,false)) return false;
        ShowWindow(window,SW_SHOWNOACTIVATE);
        return true;
    }
    bool update(float elapsed,float alpha,bool melting) {
        field.render(pixels,elapsed,melting);
        POINT origin{};
        BLENDFUNCTION blend{AC_SRC_OVER,0,BYTE(clamp(alpha)*255),AC_SRC_ALPHA};
        return UpdateLayeredWindow(window,nullptr,&corner,&size,dc,&origin,0,&blend,ULW_ALPHA)!=FALSE;
    }
};
struct Screens {
    std::vector<std::unique_ptr<Overlay>> all;
    int intensity=1;
    static BOOL CALLBACK add(HMONITOR monitor,HDC,LPRECT,LPARAM data) {
        auto self=reinterpret_cast<Screens*>(data);
        MONITORINFO info{};
        info.cbSize=sizeof(info);
        auto layer=std::make_unique<Overlay>();
        if (GetMonitorInfoW(monitor,&info) && layer->open(info.rcMonitor,self->intensity))
            self->all.push_back(std::move(layer));
        return TRUE;
    }
    void refresh(bool enabled,int level) {
        all.clear();
        intensity=level;
        if (enabled) EnumDisplayMonitors(nullptr,nullptr,add,reinterpret_cast<LPARAM>(this));
    }
};
}
