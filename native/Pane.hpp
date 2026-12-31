#pragma once
// A transparent window above everything. Clicks go through it and a capture of the screen does not see it.
// Windows refuses to hide the translucent windows of Qt (UpdateLayeredWindow, error 8), so this one takes
// its transparency from the desktop compositor. Only Win32, tests/pane.cpp checks it without Qt and OBS.
#include <windows.h>
#include <dwmapi.h>
#include <cstring>
#pragma comment(lib,"dwmapi.lib")
#pragma comment(lib,"gdi32.lib")
#pragma comment(lib,"user32.lib")
namespace StudioPane {
class Pane {
    HWND window=nullptr;
    HDC ink=nullptr;
    HBITMAP map=nullptr;
    HGDIOBJ old=nullptr;
    void *bits=nullptr;
    int wide=0,tall=0;
    static LRESULT CALLBACK handle(HWND w,UINT msg,WPARAM a,LPARAM b){
        auto *self=reinterpret_cast<Pane *>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if(msg==WM_ERASEBKGND)return 1;
        if(msg==WM_NCHITTEST)return HTTRANSPARENT;
        if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
        if(msg==WM_CLOSE)return 0;
        if(msg==WM_PAINT){
            PAINTSTRUCT ps;HDC to=BeginPaint(w,&ps);
            if(self&&self->ink)BitBlt(to,0,0,self->wide,self->tall,self->ink,0,0,SRCCOPY);
            EndPaint(w,&ps);return 0;
        }
        return DefWindowProcW(w,msg,a,b);
    }
    void release(){
        if(ink){SelectObject(ink,old);DeleteDC(ink);ink=nullptr;}
        if(map){DeleteObject(map);map=nullptr;}
        bits=nullptr;wide=tall=0;
    }
    bool open(){
        if(window)return true;
        const auto app=GetModuleHandleW(nullptr);
        WNDCLASSW kind{};kind.lpfnWndProc=handle;kind.hInstance=app;kind.lpszClassName=L"KR4V3RStudioPane";
        RegisterClassW(&kind);                                   // the second time it is there already
        window=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TRANSPARENT|WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,kind.lpszClassName,L"KR4V3R Studio Chat",WS_POPUP,0,0,8,8,nullptr,nullptr,app,nullptr);
        if(!window)return false;
        SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(this));
        SetLayeredWindowAttributes(window,0,255,LWA_ALPHA);
        // An empty region means no blur, only the alpha of the picture.
        DWM_BLURBEHIND glass{};glass.dwFlags=DWM_BB_ENABLE|DWM_BB_BLURREGION;glass.fEnable=TRUE;glass.hRgnBlur=CreateRectRgn(0,0,-1,-1);
        DwmEnableBlurBehindWindow(window,&glass);DeleteObject(glass.hRgnBlur);
        return true;
    }
public:
    bool secret=false;
    unsigned long error=0;
    Pane()=default;
    Pane(const Pane &)=delete;
    Pane &operator=(const Pane &)=delete;
    ~Pane(){if(window){SetWindowLongPtrW(window,GWLP_USERDATA,0);DestroyWindow(window);}release();}
    HWND handle() const {return window;}
    bool visible() const {return window&&IsWindowVisible(window);}
    void hide(){if(visible())ShowWindow(window,SW_HIDE);}
    // Needs Windows 10 2004. False: the capture will see the window.
    bool protect(bool want){
        if(!open())return false;
        const bool good=SetWindowDisplayAffinity(window,want?0x11:0);
        error=good?0:GetLastError();secret=want&&good;return good;
    }
    // Real pixels of the monitor, 32 bit premultiplied BGRA.
    bool show(int x,int y,int w,int h,const void *pixels,int stride){
        if(w<=0||h<=0||!pixels||!open())return false;
        if(w!=wide||h!=tall){
            release();
            BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=w;info.bmiHeader.biHeight=-h;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
            ink=CreateCompatibleDC(nullptr);map=CreateDIBSection(ink,&info,DIB_RGB_COLORS,&bits,nullptr,0);
            if(!map||!bits){release();return false;}
            old=SelectObject(ink,map);wide=w;tall=h;
        }
        GdiFlush();
        for(int row=0;row<h;++row)std::memcpy(static_cast<char *>(bits)+size_t(row)*w*4,static_cast<const char *>(pixels)+size_t(row)*stride,size_t(w)*4);
        SetWindowPos(window,HWND_TOPMOST,x,y,w,h,SWP_NOACTIVATE|SWP_NOOWNERZORDER|SWP_SHOWWINDOW);
        InvalidateRect(window,nullptr,FALSE);UpdateWindow(window);
        return true;
    }
    // Some games put themselves above everything again.
    void above(){if(visible())SetWindowPos(window,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOOWNERZORDER);}
};
}
