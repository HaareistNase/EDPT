#pragma once
#include "gpu_feed.h"
#include "../CobraLive/src/shader_probe.h"
namespace feed {
using Digest=std::array<BYTE,16>;
constexpr Digest digest(const char* hex){
 Digest bytes{};
 for(int i=0;i<32;i++){
  int x=hex[i]>='a'?hex[i]-'a'+10:hex[i]-'0';
  bytes[i/2]=BYTE(bytes[i/2]*16+x);
 }
 return bytes;
}
enum class Phase {other,lamp,screen,effects,atmosphere,instruments,cabin,panel,flare,tail,volume,beam,halo,limb,arcs,clouds,air,sprites,streaks,glow,terrainEnd,displayBase,signage,padLight,alphaBatch,alphaTrail,scatterMrt,scatterResolve};
inline Phase identify(Digest v,Digest p){
 // Intermediate draw between the two scattering layers, EID 12268.
 if(v==digest("8bdad70a3eb78dc0b9ec4a266c507e7f")&&p==digest("f45ab3ad7b612f6a53bc6fa76e11045d"))return Phase::scatterResolve;
 // Atmos062 frame 18972, events 12237/12288 and 12258/12308.
 if(v==digest("f26720b0d42bc23b3df00c125a689dc5")&&p==digest("3b40efe24ec3ec0cf62b9fda3492d5b6"))return Phase::scatterMrt;
 if(v==digest("d654a85e54e4b8876f3d494b8db2a4cf")&&p==digest("0f22960f4e25643e807d2b7e12f6f4e5"))return Phase::scatterResolve;
 // RenderDoc 129543 events 20724/49 and 20850/98, before the cockpit.
 if(v==digest("28d1c15bc0cffe6390166eb3afc8dd07")&&p==digest("165963de226484b7d442fc1c47784b4d"))return Phase::alphaBatch;
 if(v==digest("d035eea99499b1e15b64d5ffd001c0f3")&&p==digest("20a662416599c976b075a40d4e94c387"))return Phase::alphaTrail;
 if(v==digest("26e00c3a39e1656d7b2ce1e9e66d7e49")&&
    (p==digest("0ea9865fc29fb66176a97189ebe940ff")||p==digest("b7ba1b05748956cfa8842a3852455a4e")))return Phase::lamp;
 if((v==digest("1707d7b5ca5dbddb8d3621fde8c7fe72")||v==digest("83a37faa1e03535f433ff1bfaf98de03"))&&
    p==digest("40dc80bdef773ed78162ada79e28b182"))return Phase::screen;
 if(v==digest("365f2c5f05b9af147a90430560aa506c")&&p==digest("717810b329e3e3fc33a4164dcfabd1ff"))return Phase::effects;
 if(v==digest("2fc98b978bab639aab479e385cc42faa")&&p==digest("26953d7f9ff901b255e93c4fb7a9d665"))return Phase::atmosphere;
 if(v==digest("3899c5362764697467bae3e6df7034ff")&&p==digest("3f4859b57f276c1624064afdd71c3981"))return Phase::instruments;
 if(v==digest("f55ad8405065db3aa54e36b7997325fd")&&p==digest("20294e06fc8dd15d6bb1b3e0d4f15efb"))return Phase::panel;
 if(v==digest("107267b1ba418e1faec2a83d7ee4b5e9")&&p==digest("de0e3533e6bc5685fcc87a707a35237a"))return Phase::cabin;
 if(v==digest("27201caab1ec32a7a4a8d2732cbfec99")&&p==digest("ae914dfefbea0290121ab6566ef53d5e"))return Phase::flare;
 if(v==digest("3732904a912db3cb248749c4a90e71c5")&&p==digest("706484e380f7d2da7d7bca5dde718e97"))return Phase::tail;
 if(v==digest("d78f5c3f90f0b4c6cd6c41cfc34cd968")&&p==digest("3655c9ef7b518645136c801d6f49301d"))return Phase::volume;
 if(v==digest("4ff782a08c7e6b7977bdcb3bee5e66a3")&&p==digest("0f8b78d23adc89894bb455ecc1607dac"))return Phase::beam;
 if(v==digest("f774955b2d0c4c91fe1a15cb531aa7e2")&&p==digest("bfbcc4edf9946177905d22e99866dc46"))return Phase::halo;
 if(v==digest("9daaf46d9932e629a534e362539dad0a")&&p==digest("56dd2a63dce96bbd209f86dd80861508"))return Phase::limb;
 if(v==digest("e664b02135c44c69c00d926a778a8633")&&p==digest("38f143acd0841e15497380c7f4c99570"))return Phase::arcs;
 if(v==digest("4b01bdbf06df668fd73f412414c6aefc")&&p==digest("d3541105b9b22d94d27ab0ff655ad7ff"))return Phase::clouds;
 if(v==digest("bf4677fcaeb02613fe1a5e139e815050")&&p==digest("13952397e9d0b83c77ddf5fd0cb8dd2a"))return Phase::air;
 if(v==digest("2e84f0fa60299f72da90fa60e19b99a6")&&p==digest("ae826aea936cc7a89f381866d566bd08"))return Phase::sprites;
 if(v==digest("9c1537335cd5cbacfddf4882b8ce8678")&&p==digest("63dc478ddbe9f0645efb75541cfab2a9"))return Phase::streaks;
 if(v==digest("9ffeb37e281454115b81cd260740a00a")&&p==digest("aad7419988bc86cb68e9c2c0da1cc3c0"))return Phase::glow;
 if(v==digest("e47006300edd2f71b50b383fd903bca1")&&p==digest("5ad9a37b32b33a7e1a81ec59e1063d7e"))return Phase::terrainEnd;
 if(v==digest("643b59c080832633a50aed57ac651749")&&p==digest("c7f4f552ed5148df64fe7ddaec74d73f"))return Phase::displayBase;
 if(v==digest("9c1b7a89583944a63e6a98ca0eec68cb")&&p==digest("83aade37c7dd64045a20b3e557c60248"))return Phase::signage;
 // 129543:21189/21197, 240547:17280/17288, 242877:19641/19649.
 if(v==digest("25c91b51ef9ad43208041d7f9d8512bc")&&
    (p==digest("417b5e3da3532733763f67bc5fe035ea")||
     p==digest("ee721239b912aef2b09e5a60dc8f916c")))return Phase::padLight;
 return Phase::other;
}
inline Phase boundPhase(ID3D11DeviceContext* c){
 ComPtr<ID3D11VertexShader> vs;ComPtr<ID3D11PixelShader> ps;
 c->VSGetShader(&vs,nullptr,nullptr);c->PSGetShader(&ps,nullptr,nullptr);
 Digest v{},p{};UINT a=16,b=16;
 if(!vs||!ps||FAILED(vs->GetPrivateData(kEdpeDxbcDigestGuid,&a,v.data()))||a!=16||
   FAILED(ps->GetPrivateData(kEdpeDxbcDigestGuid,&b,p.data()))||b!=16)return Phase::other;
 return identify(v,p);
}
}
