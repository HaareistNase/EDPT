#include "CobraLab/texture_writes.h"
#include <cassert>
#include <cstdio>
#include <random>
#include <thread>

using feed::TextureWrites;
int main(){
 TextureWrites cache;
 D3D11_TEXTURE2D_DESC desc{1024,1024,11,1,DXGI_FORMAT_BC7_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE};
 assert(TextureWrites::eligible(desc));
 auto reject=[](auto d){assert(!TextureWrites::eligible(d));};
 for(auto f:{D3D11_BIND_UNORDERED_ACCESS,D3D11_BIND_RENDER_TARGET,D3D11_BIND_DEPTH_STENCIL,D3D11_BIND_VIDEO_ENCODER}){
  auto d=desc;d.BindFlags|=f;reject(d);
 }
 for(auto f:{D3D11_RESOURCE_MISC_SHARED,D3D11_RESOURCE_MISC_SHARED_NTHANDLE,D3D11_RESOURCE_MISC_RESOURCE_CLAMP,D3D11_RESOURCE_MISC_TILED}){
  auto d=desc;d.MiscFlags=f;reject(d);
 }
 for(auto u:{D3D11_USAGE_STAGING,D3D11_USAGE_DYNAMIC,D3D11_USAGE_IMMUTABLE}){
  auto d=desc;d.Usage=u;reject(d);
 }
 auto ms=desc;ms.SampleDesc.Count=2;reject(ms);
 auto cpu=desc;cpu.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;reject(cpu);
 size_t ids[256]{};
 auto r=[&](size_t i){return reinterpret_cast<ID3D11Resource*>(&ids[i]);};
 auto observe=[&](size_t i){return cache.observe(r(i),desc);};
 assert(!observe(0));
 cache.enable(true);
 auto p=observe(0);assert(p);
 cache.write(r(1));assert(observe(0)==p);
 cache.write(r(0));assert(observe(0)!=p);
 p=observe(0);cache.write(nullptr);assert(observe(0)!=p);
 p=observe(0);std::thread([]{TextureWrites::external(nullptr);}).join();assert(observe(0)!=p);
 p=observe(0);cache.enable(false);cache.enable(true);assert(observe(0)!=p);
 auto immutable=desc;immutable.Usage=D3D11_USAGE_IMMUTABLE;
 p=cache.observe(r(0),immutable);cache.write(nullptr);assert(cache.observe(r(0),immutable)==p);
 cache.begin();cache.begin();assert(cache.records.empty());
 std::mt19937 rng(4711);
 TextureWrites::Stamp prev[256]{};
 bool dirty[256]{};
 int reuse=0,miss=0;
 for(unsigned i=0;i<1000000;++i){
  auto j=rng()%256;
  if(i%3000==0)cache.begin();
  switch(rng()%2048){
   case 0:cache.write(nullptr);for(auto& x:dirty)x=true;break;
   default:
    if(rng()%7==0){cache.write(r(j));dirty[j]=true;break;}
    auto current=observe(j);
    assert(current);
    if(prev[j]==current){assert(!dirty[j]);++reuse;}
    else ++miss;
    prev[j]=current;dirty[j]=false;
  }
 }
 assert(reuse>500000);
 printf("PASS 1M randomized content checks, hits %d misses %d, no false reuse, eligibility, pruning, epoch and thread invalidation\n",reuse,miss);
}
