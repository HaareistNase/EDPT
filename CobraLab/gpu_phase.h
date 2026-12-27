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
enum class Phase {other,lamp,screen,effects,atmosphere,instruments,cabin,panel,flare,tail};
inline Phase identify(Digest v,Digest p){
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
