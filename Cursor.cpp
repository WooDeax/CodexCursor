#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shellapi.h>
#include <cstdio>
#include <cstdlib>
#include "Frame.h"
struct Labels {
 const wchar_t* pause;
 const wchar_t* resume;
 const wchar_t* box;
 const wchar_t* black;
 const wchar_t* clear;
 const wchar_t* fill;
 const wchar_t* quit;
 const wchar_t* tip;
};
constexpr Labels English{
 L"Pause",
 L"Resume",
 L"Selection box on desktop and in File Explorer",
 L" — solid black",
 L" — no fill",
 L"Fill transparency",
 L"Exit and restore Windows pointers",
 L"Codex Cursor • Click for settings"
};
constexpr Labels Russian{
 L"Приостановить",
 L"Включить",
 L"Рамка на рабочем столе и в Проводнике",
 L" — чёрный",
 L" — без заливки",
 L"Прозрачность заливки",
 L"Выход и возврат курсоров Windows",
 L"Codex Cursor • Нажмите для настройки"
};
constexpr auto languageKey=L"Software\\CodexCursor";
bool readRussian(){
 DWORD value=0,size=sizeof(value);
 return RegGetValue(HKEY_CURRENT_USER,languageKey,L"Russian",RRF_RT_REG_DWORD,nullptr,&value,&size)==ERROR_SUCCESS&&value==1;
}
bool russian=readRussian();
Labels ui=russian?Russian:English;
void setLanguage(bool ru){
 DWORD value=ru;
 if(RegSetKeyValue(HKEY_CURRENT_USER,languageKey,L"Russian",REG_DWORD,&value,sizeof(value))!=ERROR_SUCCESS){
  MessageBox(nullptr,ru?L"Не удалось сохранить язык.":L"Could not save the language.",L"Codex Cursor",MB_OK|MB_ICONWARNING);
  return;
 }
 russian=ru;
 ui=ru?Russian:English;
}
constexpr DWORD roles[]={32512,32513,32514,32515,32516,32631,32642,32643,32644,32645,32646,32648,32649,32650,32651,32671,32672};
constexpr int N=_countof(roles);
HCURSOR icons[N][2]{};
NOTIFYICONDATAW tray{sizeof(tray)};
bool enabled=true,pressed=false;
UINT taskbar;
bool loadIcons(){
 auto inst=GetModuleHandle(nullptr);
 auto res=FindResource(inst,MAKEINTRESOURCE(100),RT_RCDATA);
 if(!res)return false;
 auto data=(const BYTE*)LockResource(LoadResource(inst,res));
 int n=32,best=999;
 size_t offset=0,pos=0;
 int target=GetSystemMetrics(SM_CXCURSOR);
 DWORD size=32,len=sizeof(size);
 if(RegGetValue(HKEY_CURRENT_USER,L"Control Panel\\Cursors",L"CursorBaseSize",RRF_RT_REG_DWORD,nullptr,&size,&len)==0&&size>32&&size<=128)
 target=MulDiv(size,GetDpiForSystem(),96);
 int sizes[]={32,40,48,56,64,80,96,128};
 for(int s:sizes){
  if(abs(s-target)<best){n=s;offset=pos;best=abs(s-target);}
  pos+=N*2*(2+4*s*s);
 }
 if(!data||pos!=SizeofResource(inst,res))return false;
 data+=offset;
 BITMAPINFO bi{};
 bi.bmiHeader={sizeof(BITMAPINFOHEADER),n,-n,1,32,BI_RGB};
 BYTE zeros[2048]{};
 for(auto& row:icons)for(auto& icon:row){
  void* bits=nullptr;
  HBITMAP color=CreateDIBSection(nullptr,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
  HBITMAP mask=CreateBitmap(n,n,1,1,zeros);
  if(!color||!mask||!bits)return false;
  memcpy(bits,data+2,n*n*4);
  ICONINFO ii{FALSE,data[0],data[1],mask,color};
  icon=(HCURSOR)CreateIconIndirect(&ii);
  DeleteObject(color);DeleteObject(mask);
  if(!icon)return false;
  data+=2+4*n*n;
 }
 return true;
}
void restore(){SystemParametersInfo(SPI_SETCURSORS,0,nullptr,0);}
bool assignRole(int role,int image,bool down){
 auto h=(HCURSOR)CopyImage(icons[image][down],IMAGE_CURSOR,0,0,0);
 return h&&SetSystemCursor(h,roles[role]);
}
int apply(bool down){
 pressed=down;int good=0;
 for(int i=0;i<N;i++){
  if(assignRole(i,i,down))++good;
 }
 return good;
}
// Cursor feedback must not wait for folder enumeration or UI Automation calls.
HANDLE cursorWorker{};
std::atomic<bool> cursorEnabled{true},reapply{true},stopping{false};
struct TextGuard {
 HWND window{};
 ULONGLONG lastText{};
 bool update(int role,HWND target,ULONGLONG now,bool moving){
  if(!target||target!=window||now-lastText>=80)window=nullptr;
  if(role==1&&target&&(moving||window)){
   window=target;lastText=now;
  }else if(role!=0)window=nullptr;
  return window!=nullptr;
 }
};
DWORD WINAPI cursorLoop(void*){
 bool active=false,masked=false;
 TextGuard guard;
 ULONGLONG until=0;
 DWORD delay=INFINITE;
 while(WaitForSingleObject(Frame::cursorSignal,delay)!=WAIT_FAILED){
  if(stopping)break;
  delay=INFINITE;
  if(!cursorEnabled){if(active)restore();active=masked=false;guard={};Frame::watchingMotion=true;Frame::motionPending=false;continue;}
  bool down=Frame::buttonHeld.load();
  bool force=reapply.exchange(false);
  if(!active||force||pressed!=down){apply(down);masked=false;guard={};}
  active=true;
  auto now=GetTickCount64();
  Frame::watchingMotion=true;
  if(Frame::motionPending.exchange(false))until=now+120;
  bool moving=now<until;
  bool want=false;
  if(moving&&!down){
   CURSORINFO ci{sizeof(ci)};
   int role=-1;
   if(GetCursorInfo(&ci)&&ci.flags==CURSOR_SHOWING)
    role=ci.hCursor==LoadCursor(nullptr,IDC_IBEAM)?1:ci.hCursor==LoadCursor(nullptr,IDC_ARROW)?0:-1;
   want=guard.update(role,role==1||guard.window?WindowFromPoint(ci.ptScreenPos):nullptr,now,moving);
  }else guard={};
  if(want!=masked&&assignRole(0,want?1:0,down))masked=want;
  if(moving||masked)delay=12;
  else {Frame::watchingMotion=false;if(Frame::motionPending)delay=0;}
 }
 restore();
 return 0;
}
void toggle(bool on){
 enabled=on;
 Frame::running=on;
 Frame::intercept=on&&Frame::enabled;
 cursorEnabled=on;reapply=true;SetEvent(Frame::cursorSignal);
 Frame::heartbeat=GetTickCount64();
 if(on){SetTimer(tray.hWnd,1,120,nullptr);Frame::maintain();}
 else{Frame::reset();KillTimer(tray.hWnd,1);}
}
LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==taskbar&&taskbar){
  Shell_NotifyIcon(NIM_ADD,&tray);
  Frame::refreshNeeded=true;Frame::nextRefresh=0;
  if(enabled){reapply=true;SetEvent(Frame::cursorSignal);Frame::maintain();}
  return 0;
 }
 switch(msg){
 case WM_CANCELMODE:
  if(Frame::trayMenu){EndMenu();return 0;}
  break;
 case WM_APP+31:
  return (Frame::hookOK?1:0)|(Frame::intercept?2:0)|
    (Frame::acc&&IsWindow(Frame::list)?4:0)|(Frame::held?8:0)|
    (GetProp(Frame::overlay,L"FrameShown")?16:0)|(Frame::rawOK?32:0);
 case Frame::Input:{
  if(enabled){
   POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
   Frame::input((UINT)wp,pt);
  }
  return 0;}
 case WM_TIMER:{
  if(!enabled)return 0;
  Frame::heartbeat=GetTickCount64();
  if(wp==Frame::Clock)Frame::tick();
  else {
   Frame::maintain();
   if(Frame::enabled&&!Frame::held)Frame::Folder::maintain();
  }
  return 0;}
 case WM_DISPLAYCHANGE:Frame::refreshNeeded=true;Frame::nextRefresh=0;return 0;
 case WM_APP+1:
  if((lp==WM_RBUTTONUP||lp==WM_LBUTTONUP)&&!Frame::trayMenu.exchange(true)){
   POINT p;GetCursorPos(&p);
   HMENU menu=CreatePopupMenu();
   AppendMenu(menu,MF_STRING,1,enabled?ui.pause:ui.resume);
   AppendMenu(menu,MF_STRING|(Frame::enabled?MF_CHECKED:0),3,ui.box);
   HMENU levels=CreatePopupMenu();
   for(DWORD t=0;t<=100;t+=5){
    wchar_t text[64];
    swprintf_s(text,L"%lu%%%s",t,t==0?ui.black:t==100?ui.clear:L"");
    AppendMenu(levels,MF_STRING|(Frame::transparency==t?MF_CHECKED:0),100+t,text);
   }
   AppendMenu(menu,MF_POPUP,(UINT_PTR)levels,ui.fill);
   HMENU languages=CreatePopupMenu();
   AppendMenu(languages,MF_STRING,10,L"English");
   AppendMenu(languages,MF_STRING,11,L"Русский");
   CheckMenuRadioItem(languages,10,11,russian?11:10,MF_BYCOMMAND);
   AppendMenu(menu,MF_POPUP,(UINT_PTR)languages,L"Language / Язык");
   AppendMenu(menu,MF_STRING,2,ui.quit);
   SetForegroundWindow(w);
   int cmd=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,w,nullptr);
   PostMessage(w,WM_NULL,0,0);
   Frame::trayMenu=false;
   DestroyMenu(menu);
   if(cmd==10||cmd==11){
    setLanguage(cmd==11);
    wcscpy_s(tray.szTip,ui.tip);
    Shell_NotifyIcon(NIM_MODIFY,&tray);
   }
   if(cmd==1)toggle(!enabled);
   if(cmd>=100&&cmd<=200)Frame::setTransparency(cmd-100);
   if(cmd==3){Frame::reset();Frame::enabled=!Frame::enabled;Frame::intercept=enabled&&Frame::enabled;Frame::nextRefresh=0;Frame::maintain();}
   if(cmd==2)DestroyWindow(w);
  }return 0;
 case WM_ENDSESSION:if(wp){Frame::reset();restore();}return 0;
 case WM_DESTROY:
  toggle(false);Frame::shutdown();
  stopping=true;SetEvent(Frame::cursorSignal);WaitForSingleObject(cursorWorker,1500);
  Shell_NotifyIcon(NIM_DELETE,&tray);PostQuitMessage(0);return 0;
 }
 return DefWindowProc(w,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR args,int){
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 if(!Frame::init())return 4;
 if(!wcsncmp(args,L"/selection-test",15))return Frame::selectionTest()?19:6;
 if(!wcsncmp(args,L"/frame-test",11)){
  bool ok=Frame::test();
  Frame::reset();return ok?17:5;
 }
 HANDLE mutex=CreateMutex(nullptr,FALSE,L"Local\\CodexArrowKit1");
 if(!mutex||GetLastError()==ERROR_ALREADY_EXISTS)return 0;
 if(!loadIcons())return 2;
 if(!wcsncmp(args,L"/test",5)){
  int a=apply(false),b=apply(true);restore();
  return a*100+b;
 }
 WNDCLASS wc{};wc.lpfnWndProc=proc;wc.hInstance=inst;wc.lpszClassName=L"CodexArrowKit";
 RegisterClass(&wc);taskbar=RegisterWindowMessage(L"TaskbarCreated");
 HWND w=CreateWindow(wc.lpszClassName,L"Codex Cursor",WS_POPUP,0,0,0,0,nullptr,nullptr,inst,nullptr);
 if(!w)return 3;
 tray.hWnd=w;tray.uID=1;tray.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;tray.uCallbackMessage=WM_APP+1;
 tray.hIcon=LoadIcon(inst,MAKEINTRESOURCE(1));wcscpy_s(tray.szTip,ui.tip);
 Shell_NotifyIcon(NIM_ADD,&tray);
 Frame::owner=w;
 Frame::cursorSignal=CreateEvent(nullptr,FALSE,FALSE,nullptr);
 if(!Frame::cursorSignal)return 6;
 cursorWorker=CreateThread(nullptr,0,cursorLoop,nullptr,0,nullptr);
 if(!cursorWorker)return 7;
 Frame::inputThread=CreateThread(nullptr,0,Frame::inputLoop,nullptr,0,&Frame::inputId);
 toggle(true);
 MSG m;
 while(GetMessage(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessage(&m);}
 return 0;
}
