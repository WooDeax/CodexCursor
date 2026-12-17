#include <vector>
#include <commctrl.h>
#include <oleacc.h>
#pragma comment(lib,"oleacc.lib")
#include <cmath>

#include <atomic>
#include <memory>
#include <windowsx.h>
#include <algorithm>
namespace Frame {
constexpr UINT Input=WM_APP+10;
constexpr UINT_PTR Clock=10;
HWND owner{},overlay{},list{},desktop{};
HANDLE inputThread{};
DWORD inputId{};
bool enabled=true,running=false,held=false,drag=false,ctrl=false,shift=false;
bool processing=false,refreshNeeded=true,testing=false;
int opacity=0;
POINT start{},last{};
std::atomic<bool> intercept{false},hookOK{false};
struct Map {
 HWND window{};
 std::vector<RECT> rects;
};
std::shared_ptr<const Map> hitMap;
IAccessible* acc=nullptr;
std::vector<bool> original,selected;
std::vector<RECT> boxes;
ULONGLONG nextRefresh=0;
HWINEVENTHOOK eventHook{};
DWORD shellThread=0;
DWORD transparency=60;
constexpr auto config=L"Software\\CodexCursor";
void setTransparency(DWORD value){
 if(value>100)return;
 transparency=value;
 RegSetKeyValue(HKEY_CURRENT_USER,config,L"FrameTransparency",REG_DWORD,&value,sizeof(value));
}
bool isDesktop(HWND w){
 if(!w)return false;
 wchar_t cls[64]{};
 GetClassName(w,cls,64);
 if(wcscmp(cls,L"SysListView32"))return false;
 GetClassName(GetParent(w),cls,64);
 if(wcscmp(cls,L"SHELLDLL_DefView"))return false;
 GetClassName(GetAncestor(w,GA_ROOT),cls,64);
 if(wcscmp(cls,L"WorkerW")&&wcscmp(cls,L"Progman"))return false;
 return true;
}
HWND findList(){
 HWND result=nullptr;
 EnumWindows([](HWND w,LPARAM data)->BOOL{
  HWND view=FindWindowEx(w,nullptr,L"SHELLDLL_DefView",nullptr);
  if(!view)return TRUE;
  HWND lv=FindWindowEx(view,nullptr,L"SysListView32",nullptr);
  if(!isDesktop(lv))return TRUE;
  *(HWND*)data=lv;return FALSE;
 },(LPARAM)&result);
 return result;
}

void clearCache(){
 std::atomic_store(&hitMap,std::shared_ptr<const Map>{});
 if(acc)acc->Release();
 acc=nullptr;list=nullptr;boxes.clear();
}
long countItems(HWND w){
 DWORD_PTR n=0;
 return SendMessageTimeout(w,LVM_GETITEMCOUNT,0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,100,&n)?(long)n:-1;
}
void CALLBACK dirty(HWINEVENTHOOK,DWORD event,HWND w,LONG obj,LONG,DWORD,DWORD){
 if(w!=list||obj!=OBJID_CLIENT)return;
 if(event==EVENT_OBJECT_CREATE||event==EVENT_OBJECT_DESTROY||
    event==EVENT_OBJECT_REORDER||event==EVENT_OBJECT_LOCATIONCHANGE){
  refreshNeeded=true;
  nextRefresh=GetTickCount64()+120;
 }
}
bool cache(HWND w){
 if(!w||!IsWindow(w))return false;
 IAccessible* a=nullptr;
 if(FAILED(AccessibleObjectFromWindow(w,OBJID_CLIENT,IID_IAccessible,(void**)&a))||!a)return false;
 long n=countItems(w);
 auto next=std::make_shared<Map>();next->window=w;
 bool ok=n>=0&&n<=10000;
 for(long i=1;ok&&i<=n;i++){
  VARIANT id{};id.vt=VT_I4;id.lVal=i;
  long x=0,y=0,width=0,height=0;
  if(a->accLocation(&x,&y,&width,&height,id)==S_OK&&width>0&&height>0)
   next->rects.push_back({x,y,x+width,y+height});
  else if(w==list&&boxes.size()==(size_t)n)next->rects.push_back(boxes[i-1]);
  else ok=false;
 }
 if(!ok||held||countItems(w)!=n){a->Release();return false;}
 if(acc)acc->Release();
 list=w;acc=a;boxes=next->rects;
 std::atomic_store(&hitMap,std::shared_ptr<const Map>(next));
 refreshNeeded=false;
 if(!testing){
  DWORD tid=GetWindowThreadProcessId(w,nullptr);
  if(tid!=shellThread){
   if(eventHook)UnhookWinEvent(eventHook);
   shellThread=tid;
   eventHook=SetWinEventHook(EVENT_OBJECT_CREATE,EVENT_OBJECT_LOCATIONCHANGE,nullptr,dirty,0,tid,WINEVENT_OUTOFCONTEXT);
  }
 }
 return true;
}
void maintain(){
 if(!running||!enabled||held||processing)return;
 const auto now=GetTickCount64();
 if(now<nextRefresh)return;
 if(!IsWindow(list)){clearCache();refreshNeeded=true;}
 if(!refreshNeeded&&countItems(list)==(long)boxes.size()){
  nextRefresh=now+2000;return;
 }
 processing=true;
 HWND w=list?list:findList();
 bool ready=cache(w);
 nextRefresh=GetTickCount64()+(ready?2000:300);
 processing=false;
}
bool blank(POINT p){
 auto map=std::atomic_load(&hitMap);
 if(!map||WindowFromPoint(p)!=map->window)return false;
 for(const auto& rect:map->rects)if(PtInRect(&rect,p))return false;
 return true;
}
// Dedicated input thread. No accessibility calls, rendering, or disk access here.
LRESULT CALLBACK mouse(int code,WPARAM event,LPARAM data){
 static bool owned=false;
 if(code==HC_ACTION&&(event==WM_LBUTTONDOWN||event==WM_LBUTTONUP)){
  const auto point=reinterpret_cast<MSLLHOOKSTRUCT*>(data)->pt;
  const bool down=event==WM_LBUTTONDOWN;
  if(down)owned=intercept&&blank(point);
  bool consume=owned;
  UINT flags=(down?1:0)|(consume?2:0);
  if(down&&consume){
   if(GetAsyncKeyState(VK_CONTROL)&0x8000)flags|=4;
   if(GetAsyncKeyState(VK_SHIFT)&0x8000)flags|=8;
  }
  if(!PostMessage(owner,Input,flags,MAKELPARAM(point.x,point.y)))owned=consume=false;
  if(!down)owned=false;
  if(consume)return 1;
 }
 return CallNextHookEx(nullptr,code,event,data);
}
DWORD WINAPI inputLoop(void*){
 MSG msg;
 PeekMessage(&msg,nullptr,0,0,PM_NOREMOVE);
 HHOOK hook=SetWindowsHookEx(WH_MOUSE_LL,mouse,GetModuleHandle(nullptr),0);
 hookOK=hook!=nullptr;
 if(!hook)return 1;
 while(GetMessage(&msg,nullptr,0,0)>0)DispatchMessage(&msg);
 UnhookWindowsHookEx(hook);
 return 0;
}
void snapshot(){
 original.assign(boxes.size(),false);
 for(int index=-1;;){
  DWORD_PTR result=0;
  if(!SendMessageTimeout(list,LVM_GETNEXTITEM,(WPARAM)index,LVNI_SELECTED,
      SMTO_ABORTIFHUNG|SMTO_BLOCK,80,&result))break;
  if((int)result<=index||result>=boxes.size())break;
  index=(int)result;original[index]=true;
 }
 selected=original;
}
// Selection and painting have separate lifetimes: a shell error cannot erase the frame.
bool selection(POINT p,bool undo=false){
 if(!acc||selected.size()!=boxes.size())return false;
 RECT area{min(start.x,p.x),min(start.y,p.y),max(start.x,p.x),max(start.y,p.y)};
 bool ok=true;
 for(size_t i=0;i<boxes.size();++i){
  RECT hit{};
  bool inside=IntersectRect(&hit,&area,&boxes[i])!=FALSE;
  bool want=undo?original[i]:ctrl?(inside!=original[i]):shift?(inside||original[i]):inside;
  if(want==selected[i])continue;
  VARIANT id{};id.vt=VT_I4;id.lVal=(long)i+1;
  HRESULT hr=acc->accSelect(want?SELFLAG_ADDSELECTION:SELFLAG_REMOVESELECTION,id);
  if(hr==S_OK)selected[i]=want;
  else{refreshNeeded=true;ok=false;}
 }
 return ok;
}
void reset(){
 desktop=nullptr;held=drag=false;opacity=0;
 if(owner)KillTimer(owner,Clock);
 if(overlay)ShowWindow(overlay,SW_HIDE);
}
struct Surface {
 HDC dc{};
 HBITMAP image{};
 HGDIOBJ old{};
 DWORD *bits{};
 int stride=0,rows=0;
 void release(){
  if(dc&&old)SelectObject(dc,old);
  if(image)DeleteObject(image);
  if(dc)DeleteDC(dc);
  dc=nullptr;image=nullptr;bits=nullptr;old=nullptr;stride=rows=0;
 }
 bool reserve(int w,int h){
  if(bits&&w<=stride&&h<=rows)return true;
  release();
  stride=(w+255)&~255;rows=(h+255)&~255;
  if((long long)stride*rows>40000000)return false;
  dc=CreateCompatibleDC(nullptr);
  BITMAPINFO bi{};
  bi.bmiHeader={sizeof(BITMAPINFOHEADER),stride,-rows,1,32,BI_RGB};
  image=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,(void**)&bits,nullptr,0);
  if(!dc||!image||!bits){release();return false;}
  old=SelectObject(dc,image);return true;
 }
 ~Surface(){release();}
} surface;
bool pixelsOK=false;
HWND behindApps(){
 HWND root=GetAncestor(list,GA_ROOT);
 HWND prev=root?GetWindow(root,GW_HWNDPREV):nullptr;
 if(prev==overlay)prev=GetWindow(prev,GW_HWNDPREV);
 if(!prev||(GetWindowLongPtr(prev,GWL_EXSTYLE)&WS_EX_TOPMOST))return HWND_TOP;
 return prev;
}

bool draw(POINT a,POINT b,int alpha){
 const int x=min(a.x,b.x),y=min(a.y,b.y),width=abs(a.x-b.x)+2,height=abs(a.y-b.y)+2;
 if(!surface.reserve(width,height))return false;
 DWORD fillAlpha=MulDiv(100-transparency,alpha,100);
 DWORD* pixels=surface.bits;
 int stride=surface.stride;
 for(int j=0;j<height;j++){
  DWORD* row=pixels+j*stride;
  if(j<2||j>=height-2||width<=4)memset(row,255,width*4);
  else{
   row[0]=row[1]=row[width-2]=row[width-1]=0xffffffffu;
   std::fill(row+2,row+width-2,fillAlpha<<24);
  }
 }
 int radius=min(9,min(width,height)/2);
 for(int j=0;j<radius;j++)for(int i=0;i<radius;i++){
  double dx=radius-i-0.5,dy=radius-j-0.5;
  double dist=radius-sqrt(dx*dx+dy*dy);
  int outer=(int)(255*max(0.,min(1.,dist+.5)));
  int inner=(int)(255*max(0.,min(1.,dist-1.5)));
  DWORD white=outer-inner;
  DWORD color=((white+inner*fillAlpha/255)<<24)|(white*0x010101);
  pixels[j*stride+i]=pixels[j*stride+width-1-i]=pixels[(height-1-j)*stride+i]=pixels[(height-1-j)*stride+width-1-i]=color;
 }
 pixelsOK=(pixels[(height/2)*stride+width/2]>>24)==fillAlpha && (pixels[stride+width/2]>>24)>190;
 BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
 POINT at{x-1,y-1},origin{};SIZE size{width,height};
 if(!UpdateLayeredWindow(overlay,nullptr,&at,&size,surface.dc,&origin,0,&blend,ULW_ALPHA))return false;
 if(!IsWindowVisible(overlay)){
  if(!SetWindowPos(overlay,behindApps(),0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE|SWP_SHOWWINDOW|SWP_NOOWNERZORDER))
   return false;
  SetProp(overlay,L"FrameShown",(HANDLE)1);
 }
 return true;
}
void begin(POINT p,UINT flags){
 reset();
 if(!list||!IsWindow(list))return;
 held=true;desktop=list;start=last=p;ctrl=flags&4;shift=flags&8;
 if(owner)SetTimer(owner,Clock,15,nullptr);
 if(!testing)SetForegroundWindow(GetAncestor(list,GA_ROOT));
 snapshot();
 if(!testing&&!ctrl&&!shift)selection(p);
}
void step(POINT p,bool end=false){
 if(!held)return;
 if(!IsWindow(list)){reset();refreshNeeded=true;return;}
 if(!drag&&abs(p.x-start.x)<GetSystemMetrics(SM_CXDRAG)&&abs(p.y-start.y)<GetSystemMetrics(SM_CYDRAG))return;
 if(!end&&drag&&last.x==p.x&&last.y==p.y&&opacity==255)return;
 drag=true;last=p;opacity=min(255,opacity+120);
 draw(start,p,opacity);
 if(!testing&&!selection(p)&&end){
  // Recover a disconnected accessibility object without losing the rectangle.
  IAccessible* replacement=nullptr;
  if(countItems(list)==(long)boxes.size()&&SUCCEEDED(AccessibleObjectFromWindow(list,OBJID_CLIENT,IID_IAccessible,(void**)&replacement))&&replacement){
   acc->Release();acc=replacement;
   selection(p);
  }
 }
}
void input(UINT flags,POINT point){
 if(!(flags&2)||!running||!enabled)return;
 if(flags&1)begin(point,flags);
 else if(held){
  step(point,true);
  reset();
 }
}
void tick(){
 if(!held)return;
 if(GetAsyncKeyState(VK_ESCAPE)&0x8000){
  selection(start,true);reset();return;
 }
 POINT p;
 if(GetCursorPos(&p))step(p);
}
void shutdown(){
 intercept=false;
 if(inputThread){
  PostThreadMessage(inputId,WM_QUIT,0,0);
  WaitForSingleObject(inputThread,1000);CloseHandle(inputThread);
 }
 if(eventHook)UnhookWinEvent(eventHook);
 clearCache();reset();
}
bool selectionTest(){
 testing=true;
 HWND parent=CreateWindow(L"STATIC",L"",WS_POPUP,0,0,400,300,nullptr,nullptr,GetModuleHandle(nullptr),nullptr);
 HWND lv=CreateWindow(WC_LISTVIEW,L"",WS_CHILD|WS_VISIBLE|LVS_ICON,0,0,400,300,parent,nullptr,GetModuleHandle(nullptr),nullptr);
 if(!lv)return false;
 LVITEM item{};item.mask=LVIF_TEXT;wchar_t text[]=L"Test";item.pszText=text;
 ListView_InsertItem(lv,&item);item.iItem=1;ListView_InsertItem(lv,&item);
 bool ok=cache(lv)&&boxes.size()==2;
 start={-100,-100};snapshot();
 POINT all{1000,1000};
 if(ok)ok=selection(all)&&ListView_GetSelectedCount(lv)==2&&selection(start)&&ListView_GetSelectedCount(lv)==0;
 if(ok){
  selection(all);snapshot();ctrl=true;
  ok=selection(all)&&ListView_GetSelectedCount(lv)==0&&selection(start,true)&&ListView_GetSelectedCount(lv)==2;
  ctrl=false;shift=true;ok=ok&&selection(start)&&ListView_GetSelectedCount(lv)==2;
 }
 clearCache();DestroyWindow(parent);return ok;
}
bool test(){
 testing=running=true;
 if(!cache(findList()))return false;
 // Test initial input and re-entry without ever changing the desktop's selection.
 POINT a{120,120},b{450,300};
 HWND probe=CreateWindowEx(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"STATIC",L"",WS_POPUP,200,170,75,60,nullptr,nullptr,GetModuleHandle(nullptr),nullptr);
 if(!probe)return false;
 ShowWindow(probe,SW_SHOWNOACTIVATE);
 bool ok=true;
 for(int i=0;i<3;i++){
  input(3,a);
  step({121,121});
  ok=ok&&!IsWindowVisible(overlay);
  step(b);step(b);step(b);
  RECT r{};GetWindowRect(overlay,&r);
  ok=ok&&IsWindowVisible(overlay)&&opacity==255&&r.left==119&&r.top==119&&r.right==451&&r.bottom==301&&pixelsOK;
  ok=ok&&!(GetWindowLongPtr(overlay,GWL_EXSTYLE)&WS_EX_TOPMOST);
  bool aboveDesktop=false,belowProbe=false;
  for(HWND h=GetWindow(overlay,GW_HWNDPREV);h;h=GetWindow(h,GW_HWNDPREV))
   if(h==probe){belowProbe=true;break;}
  for(HWND h=GetWindow(overlay,GW_HWNDNEXT);h;h=GetWindow(h,GW_HWNDNEXT))
   if(h==GetAncestor(list,GA_ROOT)){aboveDesktop=true;break;}
  ok=ok&&belowProbe&&aboveDesktop;
  input(2,b);
  ok=ok&&!IsWindowVisible(overlay);
 }
 DestroyWindow(probe);
 DWORD saved=transparency;
 for(DWORD v=0;v<=100;v+=5){
  transparency=v;
  ok=ok&&draw(b,a,255)&&pixelsOK;
 }
 transparency=saved;
 reset();clearCache();return ok;
}
bool init(){
 DWORD bytes=sizeof(transparency);
 if(RegGetValue(HKEY_CURRENT_USER,config,L"FrameTransparency",RRF_RT_REG_DWORD,nullptr,&transparency,&bytes)!=ERROR_SUCCESS||transparency>100)transparency=60;
 WNDCLASS wc{};wc.hInstance=GetModuleHandle(nullptr);wc.lpfnWndProc=DefWindowProc;wc.lpszClassName=L"CodexMarqueeLayer";
 RegisterClass(&wc);
 overlay=CreateWindowEx(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,wc.lpszClassName,L"Codex Marquee",WS_POPUP,0,0,0,0,nullptr,nullptr,wc.hInstance,nullptr);
 return overlay!=nullptr;
}
}
