#define UNICODE
#define _UNICODE
#include <windows.h>
#include "Frame.h"
// Exercise the real Win32 popup loop without sending input to the user's desktop.
static bool observed, passed,closed=true;
void CALLBACK sample(HWND w,UINT,UINT_PTR id,DWORD){
 KillTimer(w,id);
 if(id==2){closed=false;EndMenu();return;}
 GUITHREADINFO g{sizeof(g)};
 observed=GetGUIThreadInfo(GetCurrentThreadId(),&g)&&Frame::menuOrCapture(g);
 Frame::Buttons b;
 bool intercept=b.capture(b.update(WM_LBUTTONDOWN),!Frame::passToWindows(w));
 passed=!intercept&&!b.capture(b.update(WM_LBUTTONUP),false);
 if(!SetTimer(w,2,900,sample)){closed=false;EndMenu();return;}
 passed=passed&&b.capture(b.update(WM_RBUTTONDOWN),!Frame::passToWindows(w,true))
   &&b.capture(b.update(WM_RBUTTONUP),false);
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR,int){
 HWND w=CreateWindowEx(WS_EX_TOOLWINDOW,L"STATIC",L"Codex Cursor test",WS_POPUP,
   0,0,1,1,nullptr,nullptr,h,nullptr);
 if(!w)return 2;
 HMENU menu=CreatePopupMenu();
 AppendMenu(menu,MF_DISABLED,1,L"Codex Cursor");
 if(!SetTimer(w,1,100,sample))return 3;
 TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,30,30,0,w,nullptr);
 DestroyMenu(menu);
 DestroyWindow(w);
 return !observed?4:!passed?5:!closed?6:0;
}
