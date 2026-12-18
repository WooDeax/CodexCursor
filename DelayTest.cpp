#define UNICODE
#define _UNICODE
#include <windows.h>
#include <atomic>
#include <thread>
#include <cstdio>
// Keep the installed system pointers untouched during this isolated test.
static std::atomic<int> calls{0};
static HANDLE complete;
static BOOL testCursor(HCURSOR c,DWORD){
 DestroyCursor(c);
 if(++calls%17==0)SetEvent(complete);
 return TRUE;
}
#define SetSystemCursor testCursor
#define SystemParametersInfoW(...) TRUE
#define CallNextHookEx(...) 0
#include "Cursor.cpp"
int main(){
 if(!loadIcons())return 2;
 complete=CreateEvent(nullptr,FALSE,FALSE,nullptr);
 Frame::cursorSignal=CreateEvent(nullptr,FALSE,FALSE,nullptr);
 cursorWorker=CreateThread(nullptr,0,cursorLoop,nullptr,0,nullptr);
 Frame::intercept=true;
 Frame::heartbeat=GetTickCount64();
 bool finished=false;
 std::thread driver([&]{
  Sleep(1450);
  if(Frame::readyForGesture(GetTickCount64()))return;
  MSLLHOOKSTRUCT info{};
  for(UINT msg:{WM_MBUTTONDOWN,WM_MBUTTONUP,WM_MOUSEWHEEL})
   Frame::mouse(HC_ACTION,msg,(LPARAM)&info);
  if(Frame::buttonHeld||WaitForSingleObject(complete,60)!=WAIT_TIMEOUT)return;
  for(UINT msg:{WM_LBUTTONDOWN,WM_LBUTTONUP,WM_RBUTTONDOWN,WM_RBUTTONUP}){
   Frame::mouse(HC_ACTION,msg,(LPARAM)&info);
   if(WaitForSingleObject(complete,200)!=WAIT_OBJECT_0)return;
  }
  finished=calls==68&&!Frame::buttonHeld;
 });
 Sleep(2500); // No UI message pumping or heartbeat on the main thread.
 driver.join();
 Frame::heartbeat=GetTickCount64();
 stopping=true;SetEvent(Frame::cursorSignal);
 WaitForSingleObject(cursorWorker,1000);
 printf("delay=2500ms, updates=%d, resumed=%d\n",calls.load(),int(Frame::readyForGesture(GetTickCount64())));
 return finished&&Frame::readyForGesture(GetTickCount64())?0:3;
}
