// File Explorer uses DirectUI rather than the desktop's SysListView32.
// Only cache the visible folder view. Never intercept toolbar/tree/header input.
namespace Folder {
using Microsoft::WRL::ComPtr;
struct Hit { HWND pane{}; RECT bounds{}; std::vector<RECT> blocked; };
struct File {
 RECT bounds;
 ComPtr<IUIAutomationSelectionItemPattern> pattern;
 bool original=false,selected=false;
};
std::shared_ptr<const Hit> hits;
ComPtr<IUIAutomation> automation;
ComPtr<IUIAutomationElement> view;
std::vector<File> files;
HWND pane{};
RECT bounds{};
bool active=false;
ULONGLONG next=0;
constexpr UINT Flag=64;
bool isPane(HWND w){
 if(!w)return false;
 wchar_t name[80]{};
 GetClassName(GetAncestor(w,GA_ROOT),name,80);
 if(wcscmp(name,L"CabinetWClass"))return false;
 GetClassName(w,name,80);
 if(wcscmp(name,L"DirectUIHWND")&&wcscmp(name,L"SysListView32"))return false;
 for(HWND t=w;t;t=GetParent(t)){
  GetClassName(t,name,80);
  if(!wcscmp(name,L"SHELLDLL_DefView"))return true;
 }
 return false;
}
bool blankAt(POINT p){
 auto h=std::atomic_load(&hits);
 if(!h||!PtInRect(&h->bounds,p)||WindowFromPoint(p)!=h->pane)return false;
 for(auto& r:h->blocked)if(PtInRect(&r,p))return false;
 return true;
}
void invalidate(){
 std::atomic_store(&hits,std::shared_ptr<const Hit>{});
 next=0;
}
ComPtr<IUIAutomationCondition> type(int id){
 VARIANT v{};v.vt=VT_I4;v.lVal=id;
 ComPtr<IUIAutomationCondition> c;
 automation->CreatePropertyCondition(UIA_ControlTypePropertyId,v,&c);
 return c;
}
bool scan(HWND w){
 if(!isPane(w)||!IsWindowVisible(w))return false;
 if(!automation&&FAILED(CoCreateInstance(CLSID_CUIAutomation,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&automation))))return false;
 ComPtr<IUIAutomationElement> root,lv;
 if(FAILED(automation->ElementFromHandle(w,&root))||!root)return false;
 auto listType=type(UIA_ListControlTypeId);
 if(!listType||FAILED(root->FindFirst(TreeScope_Subtree,listType.Get(),&lv))||!lv)return false;
 auto hit=std::make_shared<Hit>();
 hit->pane=w;
 RECT r{},area{};
 if(FAILED(lv->get_CurrentBoundingRectangle(&r))||!GetWindowRect(w,&area)||!IntersectRect(&hit->bounds,&r,&area))return false;
 hit->bounds.right-=GetSystemMetrics(SM_CXVSCROLL);
 hit->bounds.bottom-=GetSystemMetrics(SM_CYHSCROLL);
 ComPtr<IUIAutomationCacheRequest> req;
 if(FAILED(automation->CreateCacheRequest(&req)))return false;
 req->AddProperty(UIA_BoundingRectanglePropertyId);
 req->AddProperty(UIA_ControlTypePropertyId);
 req->AddProperty(UIA_SelectionItemIsSelectedPropertyId);
 req->AddPattern(UIA_SelectionItemPatternId);
 ComPtr<IUIAutomationCondition> visible;
 VARIANT no{};no.vt=VT_BOOL;no.boolVal=VARIANT_FALSE;
 automation->CreatePropertyCondition(UIA_IsOffscreenPropertyId,no,&visible);
 auto item=type(UIA_ListItemControlTypeId),header=type(UIA_HeaderControlTypeId);
 ComPtr<IUIAutomationCondition> any,both;
 if(FAILED(automation->CreateOrCondition(item.Get(),header.Get(),&any))||
    FAILED(automation->CreateAndCondition(visible.Get(),any.Get(),&both)))return false;
 ComPtr<IUIAutomationElementArray> arr;
 if(FAILED(lv->FindAllBuildCache(TreeScope_Descendants,both.Get(),req.Get(),&arr))||!arr)return false;
 int n=0;if(FAILED(arr->get_Length(&n))||n>1500)return false;
 std::vector<File> cached;
 for(int i=0;i<n;++i){
  ComPtr<IUIAutomationElement> el;
  CONTROLTYPEID kind{};
  if(FAILED(arr->GetElement(i,&el))||!el||FAILED(el->get_CachedBoundingRectangle(&r))||FAILED(el->get_CachedControlType(&kind)))return false;
  hit->blocked.push_back(r);
  if(kind==UIA_HeaderControlTypeId){hit->bounds.top=max(hit->bounds.top,r.bottom);continue;}
  File f{};f.bounds=r;
  if(FAILED(el->GetCachedPatternAs(UIA_SelectionItemPatternId,IID_PPV_ARGS(&f.pattern)))||!f.pattern)return false;
  BOOL yes=FALSE;
  if(FAILED(f.pattern->get_CachedIsSelected(&yes))&&FAILED(f.pattern->get_CurrentIsSelected(&yes)))return false;
  f.original=f.selected=yes!=FALSE;
  cached.push_back(f);
 }
 if(IsRectEmpty(&hit->bounds))return false;
 if(cached.empty()){
  // Only accept an actual empty folder, not a view whose items are unavailable.
  ComPtr<IUIAutomationElement> existing;
  if(FAILED(lv->FindFirst(TreeScope_Descendants,item.Get(),&existing))||existing)return false;
 }
 pane=w;bounds=hit->bounds;files.swap(cached);view=lv;
 std::atomic_store(&hits,std::shared_ptr<const Hit>(hit));
 return true;
}
void maintain(){
 if(active)return;
 POINT p;if(!GetCursorPos(&p))return;
 HWND w=WindowFromPoint(p);
 if(w==pane&&GetTickCount64()<next)return;
 // Preserve the last confirmed hit map while a popup covers the pane.
 // blankAt still requires a direct hit on that exact window.
 if(!isPane(w)){
  if(pane&&!IsWindowVisible(pane)){invalidate();pane=nullptr;files.clear();view.Reset();}
  return;
 }
 if(!scan(w))invalidate();
 next=GetTickCount64()+1500;
}
bool begin(POINT p,bool preserve){
 HWND w=WindowFromPoint(p);
 if(!scan(w)||!PtInRect(&bounds,p))return false;
 for(auto& f:files)if(PtInRect(&f.bounds,p))return false;
 SetForegroundWindow(GetAncestor(pane,GA_ROOT));
 view->SetFocus();
 if(!preserve)for(auto& f:files)if(f.selected&&SUCCEEDED(f.pattern->RemoveFromSelection()))f.selected=false;
 active=true;return true;
}
void select(POINT a,POINT b,bool undo){
 RECT area{min(a.x,b.x),min(a.y,b.y),max(a.x,b.x),max(a.y,b.y)};
 for(auto& f:files){
  RECT hit{};
  bool inside=IntersectRect(&hit,&area,&f.bounds)!=0;
  bool want=undo?f.original:ctrl?(inside!=f.original):shift?(inside||f.original):inside;
  if(f.selected!=want&&SUCCEEDED(want?f.pattern->AddToSelection():f.pattern->RemoveFromSelection()))f.selected=want;
 }
}
LPARAM menu(POINT p,bool drag){
 if(drag)for(auto& f:files)if(f.selected){
  p={f.bounds.left+16,(f.bounds.top+f.bounds.bottom)/2};break;
 }
 return MAKELPARAM(p.x,p.y);
}
}
