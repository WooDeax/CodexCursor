#define main pointerTest
#include "PointerTest.cpp"
#undef main
int main(){
 if(pointerTest())return 1;
 TextGuard g; HWND a=(HWND)1,b=(HWND)2;
 for(int t=0;t<1600;t+=16)if(!g.update((t/16+1)%2,a,t,true))return 2;
 if(g.update(0,a,1700,true))return 3;
 g.update(1,a,1800,true);
 if(g.update(0,b,1810,true))return 4;
 g.update(1,b,1820,true);
 if(g.update(-1,b,1830,true))return 5;
 auto ar=LoadCursor(nullptr,IDC_ARROW),ib=LoadCursor(nullptr,IDC_IBEAM);
 auto initial=extent(ar);
 bool ok=assignRole(0,1,false)&&ar!=ib&&ar==LoadCursor(nullptr,IDC_ARROW)&&extent(ar).cx==extent(ib).cx&&extent(ar).cx!=initial.cx;
 apply(false);
 printf("Text guard + native image restoration: %d",ok);
 return ok&&extent(ar).cx==initial.cx?0:6;
}