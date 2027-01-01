#pragma once
#include <d3d11_4.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <array>
#include <span>
#include <vector>
#include <algorithm>
#include <cstring>
#include "../CobraLive/src/shader_probe.h"

namespace feed::decal {
using Microsoft::WRL::ComPtr;
using Code=std::span<const UINT>;
// Stream-out consumes post-transform values. Rigid and skinned text
// vertices share this contract even when their position math differs.
inline bool textStream(Code code){
 if(code.size()<8||code[0]!=0x43425844||code[6]!=code.size_bytes())return false;
 ComPtr<ID3D11ShaderReflection> reflection;
 if(FAILED(D3DReflect(code.data(),code.size_bytes(),IID_ID3D11ShaderReflection,&reflection)))return false;
 D3D11_SHADER_DESC desc{};
 if(FAILED(reflection->GetDesc(&desc))||D3D11_SHVER_GET_TYPE(desc.Version)!=D3D11_SHVER_VERTEX_SHADER||desc.OutputParameters!=5)return false;
 const char* names[]={"__USER_TEXT_COLOUR","__USER_TEXT_EMISSIVEBRIGHTNESSSCALE","__USER_TEXT_PACKEDEMISSIVEDATA","__USER_VERTEX_M_TEXCOORD","SV_POSITION"};
 for(UINT i=0;i<5;i++){
  D3D11_SIGNATURE_PARAMETER_DESC e{};
  if(FAILED(reflection->GetOutputParameterDesc(i,&e))||e.Register!=i||e.SemanticIndex||
     _stricmp(e.SemanticName,names[i])||e.Mask!=(i==1||i==2?1:15)||
     e.ComponentType!=(i==2?D3D_REGISTER_COMPONENT_UINT32:D3D_REGISTER_COMPONENT_FLOAT32))return false;
 }
 return true;
}
struct Plan {
 UINT kind=0;
 UINT slot[4]{};
};
inline bool signature(Code code,bool vertex,UINT family=40){
 ComPtr<ID3D11ShaderReflection> reflection;
 if(FAILED(D3DReflect(code.data(),code.size_bytes(),IID_ID3D11ShaderReflection,&reflection)))return false;
 D3D11_SHADER_DESC desc{};
 if(FAILED(reflection->GetDesc(&desc)))return false;
 if(family==27||family==42){
  static const char* names[]={"__USER_VERTEX_FACEINVARIANT","__USER_VERTEX_M_LIGHTINGNORMAL","__USER_VERTEX_M_LIGHTINGTANGENT","__USER_VERTEX_M_TEXCOORD","SV_POSITION"};
  UINT count=vertex||family==27?5:4;
  if((vertex?desc.OutputParameters:desc.InputParameters)!=count||(!vertex&&desc.OutputParameters!=4))return false;
  for(UINT i=0;i<count;i++){
   D3D11_SIGNATURE_PARAMETER_DESC e{};
   if(FAILED(vertex?reflection->GetOutputParameterDesc(i,&e):reflection->GetInputParameterDesc(i,&e)))return false;
   if(e.SemanticIndex||_stricmp(e.SemanticName,i==4&&!vertex?"SV_ISFRONTFACE":names[i]))return false;
   if(i==3&&(e.Mask!=3||e.ComponentType!=D3D_REGISTER_COMPONENT_FLOAT32))return false;
  }
  return true;
 }
 if(vertex?(desc.OutputParameters!=2):(desc.InputParameters!=1||desc.OutputParameters!=4))return false;
 bool uv=false,pos=false;
 for(UINT i=0;i<(vertex?2u:1u);++i){
  D3D11_SIGNATURE_PARAMETER_DESC e{};
  if(FAILED(vertex?reflection->GetOutputParameterDesc(i,&e):reflection->GetInputParameterDesc(i,&e)))return false;
  if(e.SemanticIndex||e.ComponentType!=D3D_REGISTER_COMPONENT_FLOAT32)return false;
  if(!_stricmp(e.SemanticName,"__USER_VERTEX_M_TEXCOORD")&&e.Mask==3)uv=true;
  if(!_stricmp(e.SemanticName,"SV_POSITION")&&e.Mask==15)pos=true;
 }
 return uv&&(!vertex||pos);
}
// Stripped SM5 shaders still retain the signature and executable declarations.
// Slots are inferred from the sample instructions, never from texture identities.
inline Code pixelBody(Code ps){
 if(ps.size()<9||ps[0]!=0x43425844||ps[6]!=ps.size_bytes()||ps[7]>ps.size()-8)return {};
 Code body;
 for(UINT j=0;j<ps[7];++j){
  size_t offset=ps[8+j]/4;
  if(ps[8+j]%4||offset+4>ps.size())return {};
  if(ps[offset]!=0x58454853)continue;
  size_t n=ps[offset+1]/4;
  if(n<2||n>ps.size()-offset-2||ps[offset+2]!=0x50||ps[offset+3]!=n)return {};
  body=ps.subspan(offset+4,n-2);
 }
 return body;
}
inline constexpr UINT groundKind=~0u;
inline bool groundSurface(Code ps){
 Code body=pixelBody(ps);
 // Layered terrain uses a volume and two sets of array textures.
 constexpr UINT dims[]={3,8,8,8,5,8,8,8,3,8,8};
 UINT slots=0;
 while(!body.empty()){
  UINT op=body[0]&2047,n=(body[0]>>24)&127;
  if(op==53&&body.size()>1)n=body[1];
  if(!n||n>body.size())return false;
  if(op==88){
   if(n!=4||body[2]>=std::size(dims)||((body[0]>>11)&31)!=dims[body[2]]||body[3]!=0x5555)return false;
   slots|=1u<<body[2];
  }
  if(op==101)break;
  body=body.subspan(n);
 }
 if(slots!=0x7ff)return false;
 ComPtr<ID3D11ShaderReflection> reflection;
 if(FAILED(D3DReflect(ps.data(),ps.size_bytes(),IID_ID3D11ShaderReflection,&reflection)))return false;
 D3D11_SHADER_DESC desc{};
 if(FAILED(reflection->GetDesc(&desc))||desc.InputParameters!=7||desc.OutputParameters!=4)return false;
 const char* names[]={"__USER_OBJECTPOSITION","__USER_VERTEX_FACEINVARIANT","__USER_VERTEX_M_LIGHTINGNORMAL","__USER_VERTEX_M_LIGHTINGPOSITION","__USER_VERTEX_M_LIGHTINGTANGENT","__USER_VERTEX_M_TEXCOORD","SV_POSITION"};
 for(UINT i=0;i<7;i++){
  D3D11_SIGNATURE_PARAMETER_DESC e{};
  if(FAILED(reflection->GetInputParameterDesc(i,&e))||e.SemanticIndex||_stricmp(e.SemanticName,names[i]))return false;
 }
 return true;
}
inline Plan decode(Code vs,Code ps){
 Code body=pixelBody(ps);
 if(body.empty())return {};
 UINT dims[128]{},samples[4]{},swizzles[4]{},count=0,registers=0,outputs=0,resources=0;
 bool sampler=false;
 std::array<UINT,64> ops{};
 size_t used=0;
 while(!body.empty()){
  UINT op=body[0]&2047,n=(body[0]>>24)&127;
  if(!n||n>body.size())return {};
  auto a=body.first(n);body=body.subspan(n);
  switch(op){
  case 106:case 104:case 98:case 99:break;
  case 89:if(n==4&&a[2]==1&&a[3]==279)break; if(n!=4||a[2]!=2||registers)return {};registers=a[3];break;
  case 90:if(n!=3||a[2]!=0||sampler)return {};sampler=true;break;
  case 101:if(n!=3||a[2]>=4)return {};outputs|=1u<<a[2];break;
  case 88:
   if(n!=4||a[2]>=128||a[3]!=0x5555)return {};
   dims[a[2]]=(a[0]>>11)&31;++resources;break;
  default:
   if(used==ops.size())return {};
   ops[used++]=op;
   if(op==69){
    if(n!=11||count==4||a[8]>=128||a[10]!=0)return {};
    samples[count]=a[8];swizzles[count++]=a[7];
   }
  }
 }
 if(!sampler||outputs!=15||count!=resources)return {};
 // mov, sample, PBR split into diffuse and F0, alpha in both MRTs.
 static constexpr UINT simple[]={54,54,69,69,56,52,54,54,54,50,0,50,56,56,54,54,62};
 static constexpr UINT detail[]={54,56,69,0,50,54,54,69,69,56,54,56,69,56,50,52,50,50,50,0,50,54,54,54,62};
 auto matches=[&](auto& family){return used==std::size(family)&&std::equal(ops.begin(),ops.begin()+used,family);};
 Plan plan{};
 if(count==2&&registers==9&&matches(simple)&&swizzles[0]==0x107e46&&swizzles[1]==0x107786)
  plan={40,{samples[1],samples[0]}};
 if(count==4&&registers==5&&matches(detail)&&swizzles[0]==0x107e46&&swizzles[1]==0x107d26&&swizzles[2]==0x107e46&&swizzles[3]==0x107c96)
  plan={41,{samples[0],samples[1],samples[3],samples[2]}};
 // Masked solids sample opacity first, normal, pigment, then metal.
 // Keep the existing two-sided leaf representation. Grilles cull backs.
 static constexpr UINT cutStart[]={69,0,49,13,16,68,56,56,50,1,55};
 static constexpr UINT cutEnd[]={54,54,69,50,15,0,52,75,56,50,50,16,68,56,16,50,75,16,16,14,0,54,69,69,56,52,50,0,50,56,56,54,54,54,62};
 if(count==4&&(registers==3||registers==4)&&used==(registers==3?46:49)&&
    std::equal(std::begin(cutStart),std::end(cutStart),ops.begin())&&
    std::equal(std::begin(cutEnd),std::end(cutEnd),ops.begin()+used-std::size(cutEnd))&&
    (registers==3||(ops[11]==32&&ops[12]==55&&ops[13]==56))&&
    std::all_of(swizzles,swizzles+4,[](UINT v){return v==0x107e46;}))
  plan={registers==3?42u:27u,{samples[0],samples[1],samples[3],samples[2]}};
 if(!plan.kind)return {};
 for(UINT i=0;i<count;i++){
  if(dims[plan.slot[i]]!=((count==4&&(i==0||(plan.kind==41&&i==2)))?3:8))return {};
  dims[plan.slot[i]]=0;
 }
 return signature(vs,true,plan.kind)&&signature(ps,false,plan.kind)?plan:Plan{};
}
inline bool blendOK(const D3D11_BLEND_DESC& b,const D3D11_DEPTH_STENCIL_DESC& d){
 if(!d.DepthEnable||d.DepthWriteMask!=D3D11_DEPTH_WRITE_MASK_ZERO||d.DepthFunc!=D3D11_COMPARISON_GREATER_EQUAL||
    !b.IndependentBlendEnable||b.AlphaToCoverageEnable)return false;
 for(UINT i=0;i<4;i++){
  auto& r=b.RenderTarget[i];
  if(!r.BlendEnable||r.SrcBlend!=D3D11_BLEND_SRC_ALPHA||r.DestBlend!=D3D11_BLEND_INV_SRC_ALPHA||
     r.BlendOp!=D3D11_BLEND_OP_ADD||r.RenderTargetWriteMask!=(i?7:1))return false;
 }
 return true;
}
inline bool stateOK(ID3D11DeviceContext* c,UINT kind){
 ComPtr<ID3D11BlendState> b;ComPtr<ID3D11DepthStencilState> d;
 c->OMGetBlendState(&b,nullptr,nullptr);c->OMGetDepthStencilState(&d,nullptr);
 if(!b||!d)return false;
 D3D11_BLEND_DESC blend{};D3D11_DEPTH_STENCIL_DESC depth{};
 b->GetDesc(&blend);d->GetDesc(&depth);
 if(kind==27||kind==42){
  if(!depth.DepthEnable||depth.DepthWriteMask!=D3D11_DEPTH_WRITE_MASK_ALL||depth.DepthFunc!=D3D11_COMPARISON_GREATER_EQUAL||blend.RenderTarget[0].BlendEnable)return false;
 }else if(!blendOK(blend,depth))return false;
 ComPtr<ID3D11RasterizerState> raster;c->RSGetState(&raster);
 if(kind==27&&!raster)return false;
 if(raster){D3D11_RASTERIZER_DESC desc{};raster->GetDesc(&desc);if(desc.CullMode!=(kind==27?D3D11_CULL_NONE:D3D11_CULL_BACK)||desc.FrontCounterClockwise)return false;}
 return true;
}
inline bool textureOK(UINT kind,UINT j,const D3D11_SHADER_RESOURCE_VIEW_DESC& s){
 // These families sample slice zero. Elite also binds plain 2D views
 // to array declarations. The atlas uploader selects by actual view type.
 if(s.ViewDimension!=D3D11_SRV_DIMENSION_TEXTURE2D &&
    s.ViewDimension!=D3D11_SRV_DIMENSION_TEXTURE2DARRAY)return false;
 if(kind==27||kind==42){
  if(j==0)return s.ViewDimension==D3D11_SRV_DIMENSION_TEXTURE2D&&s.Format==DXGI_FORMAT_BC4_UNORM;
  return j==2?s.Format==DXGI_FORMAT_BC4_UNORM:s.Format==DXGI_FORMAT_BC7_UNORM_SRGB;
 }
 if(kind==41&&!(j&1))return s.ViewDimension==D3D11_SRV_DIMENSION_TEXTURE2D&&s.Format==DXGI_FORMAT_BC4_UNORM;
 if(j==(kind==40?0u:1u))return s.Format==DXGI_FORMAT_BC5_UNORM;
 return s.Format==DXGI_FORMAT_BC1_UNORM_SRGB||s.Format==DXGI_FORMAT_BC3_UNORM_SRGB||s.Format==DXGI_FORMAT_BC7_UNORM_SRGB;
}
inline std::vector<UINT> read(ID3D11DeviceChild* shader,REFGUID id){
 UINT bytes=0;
 if(FAILED(shader->GetPrivateData(id,&bytes,nullptr))||!bytes||bytes%4||bytes>4194304)return {};
 std::vector<UINT> result(bytes/4);
 if(FAILED(shader->GetPrivateData(id,&bytes,result.data())))return {};
 return result;
}
struct Cache {
 using Key=std::array<BYTE,16>;
 struct Entry {Key vs{},ps{};Plan plan{};bool valid=false;};
 std::array<Entry,256> entries{};
 template<class Load> Plan lookup(const Key& v,const Key& p,Load load){
  const UINT index=v[0]^p[1];
  for(UINT i=0;i<8;i++){
   auto& slot=entries[(index+i)&255];
   if(!slot.valid){slot={v,p,load(),true};return slot.plan;}
   if(v==slot.vs&&p==slot.ps)return slot.plan;
  }
  auto& e=entries[index];
  e={v,p,load(),true};
  return e.plan;
 }
};
}
