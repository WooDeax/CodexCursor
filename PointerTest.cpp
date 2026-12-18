#include "Cursor.cpp"
#include <array>

// Inspect the actual alpha bounds Windows reports for each system role.
SIZE extent(HCURSOR cursor){
 ICONINFO info{};
 if(!cursor||!GetIconInfo(cursor,&info))return {};
 BITMAP bm{};
 GetObject(info.hbmColor,sizeof(bm),&bm);
 int w=bm.bmWidth,h=bm.bmHeight;
 std::vector<DWORD> data(w*h);
 BITMAPINFO bi{};
 bi.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
 HDC dc=GetDC(nullptr);
 if(w&&h)GetDIBits(dc,info.hbmColor,0,h,data.data(),&bi,DIB_RGB_COLORS);
 ReleaseDC(nullptr,dc);
 DeleteObject(info.hbmColor);DeleteObject(info.hbmMask);
 int x0=w,y0=h,x1=-1,y1=-1;
 for(int y=0;y<h;y++)for(int x=0;x<w;x++)if(data[y*w+x]>>24>=128){
  x0=min(x0,x);y0=min(y0,y);x1=max(x1,x);y1=max(y1,y);
 }
 return {max(0,x1-x0+1),max(0,y1-y0+1)};
}
int main(){
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 if(!loadIcons())return 2;
 SIZE observed[3][N]{};
 bool ok=true;
 for(int step=0;step<3;step++){
  if(apply(step==1)!=N)ok=false;
  for(int i=0;i<N;i++)
   observed[step][i]=extent(LoadCursor(nullptr,MAKEINTRESOURCE(roles[i])));
 }
 for(int i=0;i<N;i++){
  SIZE a=observed[0][i],b=observed[1][i],c=observed[2][i];
  bool pass=b.cx>0&&b.cy>0&&b.cx<a.cx&&b.cy<a.cy&&a.cx==c.cx&&a.cy==c.cy;
  printf("%lu: %ldx%ld -> %ldx%ld -> %ldx%ld %s\n",roles[i],a.cx,a.cy,b.cx,b.cy,c.cx,c.cy,pass?"OK":"FAIL");
  ok&=pass;
 }
 if(!FindWindow(L"CodexArrowKit",L"Codex Cursor"))restore();
 return ok?0:1;
}
