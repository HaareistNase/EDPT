#pragma comment(lib,"d3dcompiler.lib")
#include <DirectXPackedVector.h>
#include <windows.h>
#include <cassert>
#include <vector>
#include <fstream>
#include <string>
#include "../src/edpt_compositor_v74.h"
using namespace edpt_compositor74;
constexpr GUID kEdpeShaderHashGuid =
    {0x761fe44e, 0x16ab, 0x4e3f, {0x8c, 0xa5, 0xe5, 0x21, 0xf6, 0x11, 0x4d, 0x6a}};
bool isConfirmedShipCockpitHudPair(std::uint64_t vs_hash, std::uint64_t ps_hash) {
    // Ship-cockpit holographic instrumentation whose presence proves an active ship
    // cockpit (as opposed to on-foot suit HUD / menus using kGuiText/kUiWidget).
    if (vs_hash == 0x81216C77F90DEDD6ull || vs_hash == 0x9A80F437CC6C9D3Cull || // Cockpit holo panels (stock lit A2965EC2 / 2A24AB58, EDHM 16F88966, unlit B4786E0A, text 41B9D7B2, icons B357E4E5, radar sweep C610FB6F, AB82734F)
        vs_hash == 0x1989E6D3B405FDE0ull || // Cockpit holo panels (DisableGuiEffects variant PS EAB8A1C95A13FFBE)
        vs_hash == 0x925ACEDA0153AA5Bull || // Planetary / Orbital Cruise shadowless holo panels (kUiVsHoloNoShadow)
        vs_hash == 0xDF3503CD07F9B10Cull || // Radar disc & stalks hologram family (kHoloFamiliesTake)
        vs_hash == 0x5453D19B6D362364ull || // Radar stalks hologram family (kHoloFamiliesTake)
        vs_hash == 0x44DDCDEBAEA137D8ull || // Radar hologram family
        vs_hash == 0xA2C2D5510BF1926Dull || // Radar contact hologram family 1 (kHoloFamiliesTake)
        vs_hash == 0x9B34C331902DC1EDull || // Radar contact hologram family 2 (kHoloFamiliesTake)
        vs_hash == 0x9611A454527F7FEBull || // Radar contact hologram family 3 (kHoloFamiliesTake)
        vs_hash == 0xB932058F26B76691ull) { // Radar contact hologram family 4 (kHoloFamiliesTake)
        return true;
    }
    return ((vs_hash == 0x2CECEC3065EF0D4Aull && ps_hash == 0xA4D03619D631B186ull) ||
            (vs_hash == 0x0465548F9DE478A3ull && ps_hash == 0x59A23EE4E4F29063ull)) || // Cockpit HUD stencil setup & frosted panel backdrops (A4D03619 / 59A23EE4; color draws pass through to Cobra HDR scene)
           (vs_hash == 0xF8D8A92E96419901ull && ps_hash == 0x16196F69ADE35E77ull) || // Hologram icon core (kHoloFamiliesTake)
           (vs_hash == 0x1989B75BF034ECC3ull &&
            (ps_hash == 0xDB79AE788E049DFDull || ps_hash == 0x0082491602416C98ull)) || // Radar contact triangles & elevation stalks
           ((vs_hash == 0xC7FA0C0F5DD49180ull || vs_hash == 0x922068CF3AB866A7ull) &&
            ps_hash == 0x6EEF165A350DA30Full) || // Orbit / exclusion lines (kOrbitLines)
           (vs_hash == 0xA47A3315FFF5E2E4ull && ps_hash == 0x869FFF43E875906Eull) || // Supercruise speed/distance bars (kSupercruiseBars)
           (vs_hash == 0x27CC03C6B975C020ull && ps_hash == 0xE477BE9350D37DBBull) || // Cockpit 3D curved holo panel (parallax, stencil 0x04)
           (vs_hash == 0x320587120A79EEC0ull && ps_hash == 0x5BEB7F1695E118C3ull);   // Cockpit HUD panel overlay (stencil == 0x04)
}

static void composeBeforeShipHud97(ID3D11DeviceContext* context) noexcept {
 auto& compositor=edpt_compositor74::state;
 if(!compositor.armed||context!=compositor.ctx.Get())return;
 try {
  Microsoft::WRL::ComPtr<ID3D11VertexShader> vertex;
  context->VSGetShader(&vertex,nullptr,nullptr);
  UINT64 vs=0,ps=0;UINT size=sizeof(vs);
  if(!vertex||FAILED(vertex->GetPrivateData(kEdpeShaderHashGuid,&size,&vs))||!vs)return;
  // Orbit paths and supercruise bars alone do not prove a cockpit HUD.
  if(vs==0xC7FA0C0F5DD49180ull||vs==0x922068CF3AB866A7ull||vs==0xA47A3315FFF5E2E4ull)return;
  if(!isConfirmedShipCockpitHudPair(vs,0)&&vs!=0x2CECEC3065EF0D4Aull&&vs!=0x0465548F9DE478A3ull&&
     vs!=0xF8D8A92E96419901ull&&vs!=0x1989B75BF034ECC3ull&&vs!=0x27CC03C6B975C020ull&&vs!=0x320587120A79EEC0ull)return;
  Microsoft::WRL::ComPtr<ID3D11PixelShader> pixel;
  context->PSGetShader(&pixel,nullptr,nullptr);
  size=sizeof(ps);
  if(!pixel||FAILED(pixel->GetPrivateData(kEdpeShaderHashGuid,&size,&ps)))return;
  if(ps&&isConfirmedShipCockpitHudPair(vs,ps))compositor.beforeHud(context,vs,ps);
 } catch(...){compositor.armed=false;}
}


// Exercise the actual sky shader on a synthetic single-pixel star and a broad source.
void sky174(ID3D11Device* d,ID3D11DeviceContext* dc){
 std::ifstream file("../neural.hlsl");
 std::string source((std::istreambuf_iterator<char>(file)),{});
 auto start=source.find("float3 reflectedSky174(");
 auto end=source.find("bool segment(",start);
 assert(start!=std::string::npos && end!=std::string::npos);
 auto stable=source.find("float3 stable177(");
 auto endStable=source.find("[numthreads",stable);
 assert(stable!=std::string::npos && endStable!=std::string::npos);
 auto brdf=source.find("float3 schlick(float3");
 auto endDisc=source.find("#endif",brdf);
 assert(brdf!=std::string::npos && endDisc!=std::string::npos);
 std::string h=R"(
 struct Mat{float3 diffuse,f0;float r;};
 #define SINGLE172
 float visibility(float3 origin,float3 l){return origin.x==0 || l.x>0 ? 1 : 0;}
 )"+source.substr(brdf,endDisc+6-brdf)+R"(
 static float4 farH=float4(0,0,1,0),ax=float4(1,0,0,0),ay=float4(0,1,0,0);
 static uint mode=256;
 static float4 sunDir;
 static bool broad;
 float depth16(uint i){return 0;}
 struct Fixture{uint Load(uint addr){return addr/4-2560*1440*6;}};
 static Fixture surface16;
 float3 unpack165(uint i){return (broad||i==720*2560+1280)?float3(8,4,2):0;}
 float3 radianceAt(float3 d,float r){return 0;}
 )"+source.substr(start,end-start)+R"(
 static const uint A=2560*1440;
 static float4 oldX=float4(1,0,0,0),oldY=float4(0,1,0,0),oldFar=float4(0,0,1,0),oldNear=float4(0,0,1,1);
 float3 eye166(){return 0;}
 struct History177{
  uint4 Load4(uint addr){return uint4(f32tof16(10.),0,asuint(1.),0x01ff8080);}
  void Store2(uint addr,uint2 data){}
  void Store(uint addr,uint data){}
 };
 static History177 pixels;
 void half4store(uint off,float4 val){}
 )"+source.substr(stable,endStable-stable)+R"(
 RWBuffer<float> results:register(u0);
 [numthreads(4,1,1)]void main(uint id:SV_GroupIndex){
  sunDir=float4(0,1,0,id==3?1:0);broad=id==2;
  results[id]=sky166C(float3(0,0,1),.6,id!=0).r;
  Mat m;m.f0=.06;m.diffuse=.15;m.r=.09;
  float3 n=float3(0,0,1),x=float3(1,0,0);
  float3 l=normalize(n+x*(.07257*id/3));
  results[4+id]=brdf(m,n,n,l).r;
  mode=8192;
  results[12+id]=stable177(720*2560+1280,float3(0,0,id==2?2:1),id==3?x:n,id==1?2:1,float3(0,0,0)).r;
  results[8+id]=sunDisc175(m,n,n,n,n,x,.07257,float3(id>=2?1:0,0,0)).r;
 })";
 ComPtr<ID3DBlob> code,errors;
 auto hr=D3DCompile(h.data(),h.size(),nullptr,nullptr,nullptr,"main","cs_5_0",0,0,&code,&errors);
 if(FAILED(hr)&&errors)puts((char*)errors->GetBufferPointer());
 assert(SUCCEEDED(hr));
 ComPtr<ID3D11ComputeShader> cs;
 assert(SUCCEEDED(d->CreateComputeShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&cs)));
 D3D11_BUFFER_DESC b{64,D3D11_USAGE_DEFAULT,D3D11_BIND_UNORDERED_ACCESS};
 ComPtr<ID3D11Buffer> gpu,read;
 assert(SUCCEEDED(d->CreateBuffer(&b,nullptr,&gpu)));
 b.Usage=D3D11_USAGE_STAGING;b.BindFlags=0;b.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
 assert(SUCCEEDED(d->CreateBuffer(&b,nullptr,&read)));
 D3D11_UNORDERED_ACCESS_VIEW_DESC view{DXGI_FORMAT_R32_FLOAT,D3D11_UAV_DIMENSION_BUFFER};
 view.Buffer.NumElements=16;
 ComPtr<ID3D11UnorderedAccessView> out;
 assert(SUCCEEDED(d->CreateUnorderedAccessView(gpu.Get(),&view,&out)));
 dc->CSSetShader(cs.Get(),nullptr,0);dc->CSSetUnorderedAccessViews(0,1,out.GetAddressOf(),nullptr);
 dc->Dispatch(1,1,1);dc->ClearState();dc->CopyResource(read.Get(),gpu.Get());
 D3D11_MAPPED_SUBRESOURCE mapped{};
 assert(SUCCEEDED(dc->Map(read.Get(),0,D3D11_MAP_READ,0,&mapped)));
 auto v=(float*)mapped.pData;
 printf("Sky direct %.4f reflected %.4f broad %.4f hangar %.4f\n",v[0],v[1],v[2],v[3]);
 assert(v[0]==8 && fabs(v[1]-.012)<.00001 && v[2]==8 && v[3]==8);
 printf("Solar highlight center %.4f edge %.4f integrated %.4f\n",v[4],v[7],v[8]);
 assert(v[4]>v[8] && v[8]>v[7] && v[8]==v[9] && v[10]>0 && v[10]<v[8] && v[10]==v[11]);
 printf("Gloss 10 -> 0: %.3f changed material/depth/normal %.3f %.3f %.3f\n",v[12],v[13],v[14],v[15]);
 assert(fabs(v[12]-8.4)<.001 && v[13]==0 && v[14]==0 && v[15]==0);
 printf("Partial solar visibility %.4f\n",v[10]);
 dc->Unmap(read.Get(),0);
}

int main(){
 Continuity101 test;
 for(int i=1;i<=3;i++)assert(!test.decide(true,i));
 assert(test.decide(true,4));
 for(int i=0;i<100;i++){
  assert(test.decide(false,10+30*i));assert(test.decide(false,20+30*i));
  assert(test.decide(true,30+30*i));
 }
 assert(!test.decide(false,3100));
 for(int i=0;i<4;i++)assert(test.decide(true,3110+i)==(i==3));
 assert(test.decide(false,3120)&&test.decide(false,3130)&&!test.decide(false,3140));
 for(int i=0;i<10;i++){assert(!test.decide(true,3150+2*i));assert(!test.decide(false,3151+2*i));}
 puts("Continuity PASS");
 State latch;latch.calibrated=latch.prior=true;
 for(int i=1;i<=4;i++)latch.continuity.decide(true,i);
 for(int i=5;i<=4052;i++){
  latch.identified=false;
  bool early=(i%4)!=0;
  bool paired=true;
  for(int j=0;j<198;j++)assert(latch.begin102(j?false:early||paired,i));
  latch.continuity.decide(true,i);
 }
 latch.identified=false;assert(!latch.begin102(false,4053));assert(!latch.begin102(true,4053));
 latch.identified=false;assert(!latch.begin102(true,4300));
 puts("Frame latch PASS");

 ComPtr<ID3D11Device>d;ComPtr<ID3D11DeviceContext> c;
 assert(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&d,nullptr,&c)));
 sky174(d.Get(),c.Get());
 {
  ComPtr<ID3D11Device5> device5;ComPtr<ID3D11DeviceContext4> dc4;
  assert(SUCCEEDED(d.As(&device5))&&SUCCEEDED(c.As(&dc4)));
  Receiver167 retiring;
  assert(!retiring.pending172());
  assert(SUCCEEDED(device5->CreateFence(0,D3D11_FENCE_FLAG_NONE,IID_PPV_ARGS(&retiring.fence))));
  HANDLE event172=CreateEventW(nullptr,FALSE,FALSE,nullptr);assert(event172);
  for(UINT64 value=2;value<=64;value+=2){
   retiring.lastSignal172=value;
   assert(retiring.pending172());
   assert(SUCCEEDED(retiring.fence->SetEventOnCompletion(value,event172)));
   assert(SUCCEEDED(dc4->Signal(retiring.fence.Get(),value)));dc4->Flush();
   assert(WaitForSingleObject(event172,3000)==WAIT_OBJECT_0);
   assert(!retiring.pending172());
  }
  CloseHandle(event172);puts("D3D11 deferred retirement 32 cycles PASS");
 }
 auto& s=edpt_compositor74::state; assert(s.init(d.Get()));
#include "surfacecheck.h"
 D3D11_TEXTURE2D_DESC t{};t.Width=768;t.Height=432;t.ArraySize=t.MipLevels=t.SampleDesc.Count=1;
 t.Format=DXGI_FORMAT_R8G8B8A8_UNORM;t.BindFlags=D3D11_BIND_SHADER_RESOURCE;
 std::vector<UINT> pixels(768*432,0x05ff0040);
 for(int y=0;y<432;y++){pixels[y*768]=0;pixels[y*768+7]=0x83ff0040;pixels[y*768+8]=0x03ff0040;pixels[y*768+50]=0x01ffffff;pixels[y*768+60]=0x15ffffff;}
 D3D11_SUBRESOURCE_DATA data{pixels.data(),768*4,0};
 assert(SUCCEEDED(d->CreateTexture2D(&t,&data,&s.local)));
 assert(SUCCEEDED(d->CreateShaderResourceView(s.local.Get(),nullptr,&s.srv)));
 t.Format=DXGI_FORMAT_R11G11B10_FLOAT;t.BindFlags=D3D11_BIND_RENDER_TARGET;
 ComPtr<ID3D11Texture2D> scene,read;ComPtr<ID3D11RenderTargetView>rt;
 assert(SUCCEEDED(d->CreateTexture2D(&t,nullptr,&scene)));
 assert(SUCCEEDED(d->CreateRenderTargetView(scene.Get(),nullptr,&rt)));
 t.Usage=D3D11_USAGE_STAGING;t.BindFlags=0;t.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
 assert(SUCCEEDED(d->CreateTexture2D(&t,nullptr,&read)));
 float base[]={.2f,.09f,.04f,1};c->ClearRenderTargetView(rt.Get(),base);
 auto r=rt.Get();c->OMSetRenderTargets(1,&r,nullptr);
 D3D11_VIEWPORT vp{0,0,768,432,0,1};c->RSSetViewports(1,&vp);
 latch.srv=state.srv;
 for(int i=4053;i<8053;i++){
  latch.identified=false;
  assert(latch.begin102(false,i));
  latch.continuity.decide(true,i);
 }
 assert(latch.deferredProof==4000);
 latch.identified=false;assert(!latch.begin102(false,8253));
 puts("Deferred camera PASS");
 s.rw=768;s.rh=432;s.good=s.armed=true;
 s.beforeHud(c.Get(),1,1);
 assert(s.calibrated&&!s.applied&&s.seen);

 s.armed=true;s.skipped=33;s.panelDraws=6;
 c->VSSetShader(s.vs.Get(),nullptr,0);c->PSSetShader(s.ps.Get(),nullptr,0);
 composeBeforeShipHud97(c.Get());assert(!s.applied);
 UINT64 vh=0x81216C77F90DEDD6ull,ph=0xA2965EC2ull;
 s.vs->SetPrivateData(kEdpeShaderHashGuid,8,&vh);s.ps->SetPrivateData(kEdpeShaderHashGuid,8,&ph);
 composeBeforeShipHud97(c.Get());composeBeforeShipHud97(c.Get());assert(s.applied==1);

 ComPtr<ID3D11RenderTargetView> restored;c->OMGetRenderTargets(1,&restored,nullptr);assert(restored.Get()==r);
 ComPtr<ID3D11DeviceContext1> c1;assert(SUCCEEDED(c.As(&c1)));
 D3D11_RECT hud{100,400,130,420};float orange[]={1,.4f,.02f,1};c1->ClearView(restored.Get(),orange,&hud,1);
 c->CopyResource(read.Get(),scene.Get());D3D11_MAPPED_SUBRESOURCE m{};
 assert(SUCCEEDED(c->Map(read.Get(),0,D3D11_MAP_READ,0,&m)));
 assert(((UINT*)((char*)m.pData+16*m.RowPitch))[16]!=((UINT*)((char*)m.pData+16*m.RowPitch))[70]);
 auto row=(UINT*)((char*)m.pData+410*m.RowPitch);
 printf("sky=%x cockpit=%x HUD=%x\n",row[0],row[20],row[101]);
 assert(row[7]==row[8]&&row[8]==row[20]&&row[0]==0);puts("Opaque frame PASS");
 assert(row[0]!=row[1] && row[50]==row[60] && row[50]!=row[0]);
 assert(row[0]!=row[20]&&row[20]!=row[101]&&row[101]!=row[0]&&row[20]==row[140]);
 c->Unmap(read.Get(),0);puts("PASS");
}
