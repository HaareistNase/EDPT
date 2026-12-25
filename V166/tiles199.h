// 4 x 3 tiles, aligned to the 8x8 adaptive groups. Each owns a stable ID range.
// Compare and compact on GPU, read the 12 counts once, then issue only dirty BLAS builds.
const bool seed=!worldFrames || memcmp(view188,camera.endpoints,64);
memcpy(view188,camera.endpoints,64);
auto dispatch199=[&](UINT flags,UINT x,UINT y){
 camera.m=flags|8388608u;
 l->SetComputeRoot32BitConstants(4,52,&camera,0);l->Dispatch(x,y,1);
 l->ResourceBarrier(1,&barrier);
};
dispatch199(65537,1,1);
if(!seed)dispatch199(65536|262144,480,270);
l->EndQuery(ticks,D3D12_QUERY_TYPE_TIMESTAMP,13);
dispatch199(64|262144|2048|524288|(seed?65536:0),480,270);
camera.m=0;
auto tileBarrier=cp;tileBarrier.Transition={grid,0,ua,D3D12_RESOURCE_STATE_COPY_SOURCE};
l->ResourceBarrier(1,&tileBarrier);
l->CopyBufferRegion(changes188,0,grid,flags188,48);
if(submit())return 2;
OK(alloc->Reset());OK(l->Reset(alloc,nullptr));bind188();
UINT* counts=nullptr;OK(changes188->Map(0,nullptr,(void**)&counts));
UINT n[12];memcpy(n,counts,sizeof n);changes188->Unmap(0,nullptr);
tileBarrier.Transition={grid,0,D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE};
l->ResourceBarrier(1,&tileBarrier);
l->EndQuery(ticks,D3D12_QUERY_TYPE_TIMESTAMP,14);
UINT changed=0,total=0;
for(UINT tile=0;tile<12;tile++){
 if(n[tile]>cap199 || (seed && !n[tile]))return 7;
 if(n[tile]){
  active199[tile]=n[tile];++changed;
  auto g=geom;
  g.Triangles.IndexCount=n[tile]*6;g.Triangles.VertexCount=n[tile]*4;
  g.Triangles.IndexBuffer=va16+U(nv16)*48+U(tile)*cap199*24;
  g.Triangles.VertexBuffer.StartAddress=va16+U(tile)*cap199*48;
  auto w=world;w.Inputs.pGeometryDescs=&g;
  w.DestAccelerationStructureData+=tile*stride199;
  w.ScratchAccelerationStructureData+=tile*scratch199;
  l->BuildRaytracingAccelerationStructure(&w,0,nullptr);
 }
 total+=active199[tile];
}
geom.Triangles.IndexCount=total*6;
action188=changed?1:2;
built199+=changed;
if(changed && changed<12)++partial199;
if(changed)l->ResourceBarrier(1,&barrier);
l->EndQuery(ticks,D3D12_QUERY_TYPE_TIMESTAMP,15);
