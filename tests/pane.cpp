// cl /EHsc /std:c++17 /W4 tests\pane.cpp
#include "../native/Pane.hpp"
#include <cstdio>
#include <vector>
static int bad=0;
static void ok(bool x,const char *what){if(!x)++bad;printf("%s %s\n",x?"ok  ":"FAIL",what);}
static void spin(int ms){const auto end=GetTickCount64()+ms;while(GetTickCount64()<end){MSG m;while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}Sleep(10);}}
static COLORREF at(int x,int y){
    HDC s=GetDC(nullptr),m=CreateCompatibleDC(s);HBITMAP b=CreateCompatibleBitmap(s,1,1);auto o=SelectObject(m,b);
    BitBlt(m,0,0,1,1,s,x,y,SRCCOPY|CAPTUREBLT);const auto c=GetPixel(m,0,0);SelectObject(m,o);DeleteObject(b);DeleteDC(m);ReleaseDC(nullptr,s);return c;
}
int main(){
    // A white window of "the game" below
    WNDCLASSW k{};k.lpfnWndProc=DefWindowProcW;k.hInstance=GetModuleHandleW(nullptr);k.lpszClassName=L"Game";k.hbrBackground=static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH));RegisterClassW(&k);
    HWND game=CreateWindowExW(WS_EX_TOPMOST,L"Game",L"Game",WS_POPUP|WS_VISIBLE,50,50,500,500,nullptr,nullptr,k.hInstance,nullptr);SetForegroundWindow(game);spin(500);
    const auto front=GetForegroundWindow();
    std::vector<unsigned> p(300*200);
    for(int y=0;y<200;++y)for(int x=0;x<300;++x)p[y*300+x]=x<100?0xffff0000u:x<200?0x80008000u:0u;      // red, half green, nothing
    StudioPane::Pane pane;
    ok(pane.show(100,100,300,200,p.data(),1200),"shown");spin(700);
    const auto red=at(150,200),half=at(250,200),none=at(350,200);
    printf("colours (BGR) %06lx %06lx %06lx\n",red,half,none);
    ok(red==RGB(255,0,0),"solid");ok(none==RGB(255,255,255),"transparent");
    ok(abs(int(GetRValue(half))-127)<6&&GetGValue(half)>250,"half transparent");
    ok(WindowFromPoint({150,200})==game,"clicks go through");ok(GetForegroundWindow()==front,"keeps the focus of the game");
    const bool hidden=pane.protect(true);printf("affinity %d error %lu\n",int(hidden),pane.error);ok(hidden,"hidden from capture");spin(500);
    ok(at(150,200)==RGB(255,255,255),"capture sees the game only");
    pane.hide();spin(200);for(auto &v:p)v=0xff0000ffu;ok(pane.show(120,100,300,200,p.data(),1200)&&pane.visible(),"again");spin(500);ok(at(150,200)==RGB(255,255,255),"still hidden after hide and show");
    ok(pane.protect(false),"open again");spin(500);ok(at(150,200)==RGB(0,0,255),"visible again");
    std::vector<unsigned> q(100*80,0xff00ff00u);ok(pane.show(100,100,100,80,q.data(),400),"other size");spin(400);ok(at(150,150)==RGB(0,255,0)&&at(250,150)==RGB(255,255,255),"other size drawn");
    printf("failures %d\n",bad);return bad;
}
