#pragma once
#include <vector>
#include <string>
#include <algorithm>
namespace feed {
// CPU-rasterized only on selection, preference or resolution changes.
// No swapchain, game window or COM references survive Present.
struct SettingsHud {
 bool open=false;
 unsigned row=0,previous=0;
 static constexpr unsigned count=11;
 // 0 off, 1 DLAA, 2..4 Super Resolution. One reconstruction per image.
 unsigned nvMode=0;
 bool nvRR=false,nvFG=false,nvReflex=false;
 unsigned nvBits() const noexcept {return nvMode|(unsigned(nvRR)<<3)|(unsigned(nvFG)<<4)|(unsigned(nvReflex)<<5);}
 std::string lastRuntime;
 bool input(bool focused,bool& aa,LightModes& lights,unsigned& ao,bool& status){
  auto down=[](int k){return (GetAsyncKeyState(k)&0x8000)!=0;};
  unsigned keys=(down(VK_CONTROL)&&down(VK_F5))|down(VK_UP)<<1|down(VK_DOWN)<<2|
                down(VK_LEFT)<<3|down(VK_RIGHT)<<4|down(VK_RETURN)<<5;
  unsigned hit=keys&~previous;previous=keys;
  if(!focused){open=false;return false;}
  if(hit&1){open=!open;return false;}
  if(!open)return false;
  if(hit&6){row=(row+((hit&2)?count-1:1))%count;return false;}
  if(!(hit&56))return false;
  switch(row){
   case 0:return true;
   case 1:aa=!aa;break;
   case 2:lights.reduced=!lights.reduced;break;
   case 3:ao=(ao+((hit&8)?2:1))%3;break;
   case 4:lights.ambient=!lights.ambient;break;
   case 5:status=!status;break;
   case 6:{
    unsigned sr=nvMode>=2?nvMode-1:0;
    sr=(sr+((hit&8)?3:1))%4;
    nvMode=sr?sr+1:0;
    break;
   }
   case 7:nvMode=nvMode==1?0:1;break;
   case 8:nvRR=!nvRR;break;
   case 9:nvFG=!nvFG;break;
   case 10:nvReflex=!nvReflex;break;
  }
  return false;
 }
 static constexpr int W=444,H=674;
 unsigned last=~0u;
 int w=0,h=0;
 std::vector<DWORD> pixels;
 bool paint(int width,int height,bool bgra,unsigned key,bool path,bool native,bool aa,const LightModes& lights,unsigned ao,bool status){
  const char* runtime=native?"DX11 aktiv. NVIDIA erfordert Pathtracing.": ::nvidiaStatus();
  if(!runtime)runtime="Status unbekannt";
  if(width==w&&height==h&&key==last&&lastRuntime==runtime)return true;
  lastRuntime=runtime;
  last=~0u;
  pixels.resize(size_t(width)*height);
  BITMAPINFO bi{};bi.bmiHeader={sizeof(BITMAPINFOHEADER),width,-height,1,32,BI_RGB};
  void* bits=nullptr;
  HDC dc=CreateCompatibleDC(nullptr);if(!dc)return false;
  HBITMAP bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
  if(!bmp){DeleteDC(dc);return false;}
  auto old=SelectObject(dc,bmp);
  auto X=[&](int v){return MulDiv(v,width,W);};
  auto Y=[&](int v){return MulDiv(v,height,H);};
  const auto amber=RGB(255,154,42),cyan=RGB(81,223,227),ink=RGB(12,14,18),dim=RGB(176,117,65);
  auto box=[&](int l,int t,int r,int b,COLORREF color){
   RECT a{X(l),Y(t),X(r),Y(b)};SetDCBrushColor(dc,color);
   FillRect(dc,&a,(HBRUSH)GetStockObject(DC_BRUSH));
  };
  auto font=[&](int size,int weight,const wchar_t* name){
   return CreateFontW(-Y(size),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
    CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,name);
  };
  HFONT title=font(30,700,L"Bahnschrift"),body=font(19,500,L"Bahnschrift"),hintFont=font(14,500,L"Segoe UI"),mono=font(15,700,L"Consolas");
  SetBkMode(dc,TRANSPARENT);
  auto text=[&](int l,int t,int r,int b,HFONT f,COLORREF color,const wchar_t* s,UINT align=DT_LEFT){
   RECT a{X(l),Y(t),X(r),Y(b)};auto prior=SelectObject(dc,f);
   SetTextColor(dc,color);DrawTextW(dc,s,-1,&a,align|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
   SelectObject(dc,prior);
  };
  box(0,0,W,H,ink);box(0,0,W,3,amber);box(0,3,W,59,RGB(43,27,17));
  box(0,59,W,60,dim);box(0,H-2,W,H,dim);
  for(int j=0;j<3;j++){
   int a=19+j*8;
   for(int k=0;k<23;k++)box(a+(22-k)/3,19+k,a+(22-k)/3+4,20+k,amber);
  }
  text(56,2,149,59,title,amber,L"EDPT");
  text(143,4,318,59,hintFont,RGB(239,184,121),L"GRAFIKOPTIONEN");
  box(345,17,424,44,RGB(11,33,38));
  text(345,17,424,44,mono,cyan,native?L"DX11":L"DX12",DT_CENTER);
  box(12,331,432,332,dim);
  text(20,333,425,361,mono,cyan,L"NVIDIA  /  AUSWAHL");
  const wchar_t* modes[]={L"AUS",L"AUS",L"QUALITY",L"BALANCED",L"PERFORMANCE"};
  const wchar_t* labels[]={L"Pathtracing",L"EDPT Anti-Aliasing",L"Schattenstrahlen",L"Ambient Occlusion",L"Umgebungslicht",L"Statusbalken",
   L"DLSS Super Resolution",L"DLAA",L"Ray Reconstruction",L"Frame Generation",L"NVIDIA Reflex"};
  const wchar_t* values[]={path?L"AN":L"AUS",aa?L"AN":L"AUS",lights.reduced?L"REDUZIERT":L"VOLL",
   ao==2?L"FULLSCREEN":ao?L"NUR COCKPIT":L"AUS",lights.ambient?L"AN":L"AUS",status?L"AN":L"AUS",
   modes[nvMode],nvMode==1?L"GEW\u00c4HLT":L"AUS",nvRR?L"GEW\u00c4HLT":L"AUS",nvFG?L"GEW\u00c4HLT":L"AUS",nvReflex?L"AN":L"AUS"};
  for(unsigned i=0;i<count;i++){
   int y=72+int(i)*42+(i>=6?38:0);bool sel=i==row;
   box(12,y,432,y+39,sel?amber:RGB(34,25,20));
   box(12,y,15,y+39,sel?RGB(255,222,159):RGB(100,58,25));
   text(25,y,254,y+39,body,sel?ink:RGB(255,180,89),labels[i]);
   text(258,y,412,y+39,mono,sel?ink:cyan,values[i],DT_CENTER);
   if(sel){text(246,y,265,y+39,body,ink,L"<");text(407,y,431,y+39,body,ink,L">");}
  }
  wchar_t live[256]{};
  if(!MultiByteToWideChar(CP_UTF8,0,lastRuntime.c_str(),-1,live,256))wcscpy_s(live,L"Status unbekannt");
  text(20,576,425,599,hintFont,cyan,live);
  const wchar_t* hint=row==10?L"Reflex: Treiberstatus im STRG + F11 Bericht.":row==9||nvFG?L"FG pausiert im Men\u00fc. Fenster, Flip, VSync aus."
    :row==8&&!nvMode?L"Ohne DLSS arbeitet RR in nativer Aufl\u00f6sung."
    :L"DLAA und Super Resolution sind Alternativen.";
  text(20,599,425,622,hintFont,RGB(239,184,121),hint);
  box(12,629,432,630,dim);
  text(20,631,426,671,hintFont,amber,L"\u2191\u2193  Auswahl      \u2190\u2192  \u00c4ndern       STRG + F5  Schlie\u00dfen",DT_CENTER);
  GdiFlush();
  auto src=static_cast<DWORD*>(bits);
  for(size_t i=0;i<pixels.size();i++){
   DWORD v=src[i];pixels[i]=0xff000000u|(bgra?v:((v&0xff)<<16)|(v&0xff00)|((v>>16)&255));
  }
  SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
  for(auto f:{title,body,hintFont,mono})DeleteObject(f);
  w=width;h=height;last=key;return true;
 }
 void draw(IDXGISwapChain* chain,bool path,bool native,bool aa,const LightModes& lights,unsigned ao,bool status) noexcept {
  if(!open)return;
  try{
   ComPtr<ID3D11Texture2D> back;
   if(FAILED(chain->GetBuffer(0,IID_PPV_ARGS(&back))))return;
   D3D11_TEXTURE2D_DESC t{};back->GetDesc(&t);
   bool bgra=t.Format==DXGI_FORMAT_B8G8R8A8_UNORM||t.Format==DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
   if(t.SampleDesc.Count!=1||(!bgra&&t.Format!=DXGI_FORMAT_R8G8B8A8_UNORM&&t.Format!=DXGI_FORMAT_R8G8B8A8_UNORM_SRGB))return;
   int scale=std::min({(int)t.Height*100/1080,(int)t.Width*90/W,250});
   if(scale<30)return;
   unsigned key=row|(path<<12)|(native<<4)|(aa<<5)|(lights.bits()<<2)|(ao<<8)|(status<<10)|(bgra<<11)|(nvBits()<<13);
   if(!paint(W*scale/100,H*scale/100,bgra,key,path,native,aa,lights,ao,status))return;
   ComPtr<ID3D11Device> d;back->GetDevice(&d);
   ComPtr<ID3D11DeviceContext> c;d->GetImmediateContext(&c);
   UINT x=t.Width/24,y=(t.Height-h)/2;
   D3D11_BOX dst{x,y,0,x+UINT(w),y+UINT(h),1};
   c->UpdateSubresource(back.Get(),0,&dst,pixels.data(),w*4,0);
  }catch(...){open=false;}
 }
};
}
