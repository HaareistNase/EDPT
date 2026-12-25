  UINT transport=mapped103?*(UINT*)(mapped103+792+64):0;
  bool direct=(transport==0x164 || transport==0x191) && link164;
  bool active16=(direct||transport==0x160) && assets.size()==33;
  action188=0;
  if(active16){
   void* ptr;
   if(!direct){
    OK(surfaceUpload->Map(0,nullptr,&ptr));
    memcpy(ptr,mapped103+796+64,bytes16);surfaceUpload->Unmap(0,nullptr);
   }
   D3D12_RESOURCE_BARRIER cp{};cp.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
   cp.Transition={surfaceGPU,0,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST};
   l->ResourceBarrier(1,&cp);

   if(direct){
    D3D12_TEXTURE_COPY_LOCATION src{},dst{};
    src.pResource=link164;src.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    dst.pResource=surfaceGPU;dst.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    dst.PlacedFootprint.Footprint={DXGI_FORMAT_R8G8B8A8_UINT,15360,3780,1,61440};
    D3D12_RESOURCE_BARRIER b=cp;b.Transition={link164,0,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_COPY_SOURCE};
    l->ResourceBarrier(1,&b);l->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
    swap(b.Transition.StateBefore,b.Transition.StateAfter);l->ResourceBarrier(1,&b);
   }else l->CopyBufferRegion(surfaceGPU,0,surfaceUpload,0,bytes16);
   swap(cp.Transition.StateBefore,cp.Transition.StateAfter);l->ResourceBarrier(1,&cp);
   l->EndQuery(ticks,D3D12_QUERY_TYPE_TIMESTAMP,12);
   auto bind188=[&](){
   l->SetPipelineState(pso);l->SetComputeRootSignature(root);
   l->SetComputeRootShaderResourceView(0,tl.DestAccelerationStructureData);
   l->SetComputeRootShaderResourceView(1,vb->GetGPUVirtualAddress());
   l->SetComputeRootShaderResourceView(2,ib->GetGPUVirtualAddress());
   l->SetComputeRootShaderResourceView(5,surfaceGPU->GetGPUVirtualAddress());
   l->SetComputeRootShaderResourceView(6,surfaceGPU->GetGPUVirtualAddress());
   l->SetComputeRootUnorderedAccessView(3,va16);
   };
   if(dense192 && worldFrames){
    auto restore=cp;restore.Transition={grid,0,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,ua};
    l->ResourceBarrier(1,&restore);
   }
   bind188();
   if(tiled199){
#include "tiles199.h"
   }else{
   action188=1; // full build
   // Compare to the last full build so gradual rotation also triggers a rebuild.
   bool jump189=false;
   if(dynamic189 && worldFrames){
    for(int j:{0,4,12}){
     float delta=0,mag=0;
     for(int k=j;k<j+3;k++){
      float v=camera.endpoints[k]-basis189[k];
      delta+=v*v;mag+=basis189[k]*basis189[k];
     }
     if(!(delta<=.0625f*mag))jump189=true;
    }
    if(direct189 && age188<30 && !jump189)action188=3;
   }
   // A changed projection guarantees a rebuild. Save its depths in the build
   // dispatch instead of blocking for a comparison whose result is known.
   bool seed198=reuse198 && (!worldFrames || memcmp(view188,camera.endpoints,64));
   if(seed198)memcpy(view188,camera.endpoints,64);
   if(compare188 && !seed198){
    camera.m=65537;
    l->SetComputeRoot32BitConstants(4,52,&camera,0);l->Dispatch(1,1,1);
    l->ResourceBarrier(1,&barrier);
    camera.m=65536|(reuse198?262144u:0u);
    l->SetComputeRoot32BitConstants(4,52,&camera,0);l->Dispatch(480,270,1);
    camera.m=0;
    D3D12_RESOURCE_BARRIER flagCopy=cp;
    flagCopy.Transition={grid,0,ua,D3D12_RESOURCE_STATE_COPY_SOURCE};
    l->ResourceBarrier(1,&flagCopy);
    l->CopyBufferRegion(changes188,0,grid,flags188,256);
    swap(flagCopy.Transition.StateBefore,flagCopy.Transition.StateAfter);
    l->ResourceBarrier(1,&flagCopy);
    if(submit())return 2;
    OK(alloc->Reset());OK(l->Reset(alloc,nullptr));bind188();
    UINT* masks=nullptr;OK(changes188->Map(0,nullptr,(void**)&masks));
    UINT diff=0,flips189=0;
    for(int j=0;j<64;j++){diff|=masks[j]&3;flips189+=masks[j]>>2;}
    // Large changes made traversal slower than rebuilding in the moving-object replay.
    // Bound cumulative changes too, so many small updates cannot drift indefinitely.
    if(dynamic189 && worldFrames){
     changed189+=flips189;
     jump189 |= flips189>nv16/1000 || changed189>nv16/250;
    }
    changes188->Unmap(0,nullptr);
    if(worldFrames){
     if(!diff && !memcmp(view188,camera.endpoints,64))action188=2;
     else if(refit188 && (dynamic189 || !(diff&2)) && !jump189 && age188<30)action188=3;
    }
    memcpy(view188,camera.endpoints,64);
   }
   l->EndQuery(ticks,D3D12_QUERY_TYPE_TIMESTAMP,13);
   if(action188!=2){
   if(action188==1){changed189=0;memcpy(basis189,camera.endpoints,64);}
   if(dynamic189)camera.m|=131072;
   camera.m|=64;
   if(dense192){
    camera.m=65537;
    l->SetComputeRoot32BitConstants(4,52,&camera,0);l->Dispatch(1,1,1);
    l->ResourceBarrier(1,&barrier);
    camera.m=64|262144|2048|(seed198?65536u:0u)|(adaptive193?524288u:0u);
   }else if(!worldFrames)camera.m|=2048;
   l->SetComputeRoot32BitConstants(4,52,&camera,0);
   camera.m&=~(64u|65536u|2048u|131072u|262144u|524288u);
   l->Dispatch(480,270,1);
   D3D12_RESOURCE_BARRIER tr{};tr.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
   if(dense192){
    tr.Transition={grid,0,ua,D3D12_RESOURCE_STATE_COPY_SOURCE};
    l->ResourceBarrier(1,&tr);
    l->CopyBufferRegion(changes188,0,grid,flags188,4);
    if(submit())return 2;
    OK(alloc->Reset());OK(l->Reset(alloc,nullptr));bind188();
    UINT* total=nullptr;OK(changes188->Map(0,nullptr,(void**)&total));
    UINT cells=*total;changes188->Unmap(0,nullptr);
    if(cells>nv16)return 7;
    geom.Triangles.IndexCount=cells*6;
    geom.Triangles.VertexCount=cells*4;
   }
   tr.Transition={grid,0,dense192?D3D12_RESOURCE_STATE_COPY_SOURCE:ua,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE};
   l->ResourceBarrier(1,&tr);
   l->EndQuery(ticks,D3D12_QUERY_TYPE_TIMESTAMP,14);
   auto desc188=world;
   if(action188==3){
    desc188.Inputs.Flags|=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PERFORM_UPDATE;
    desc188.SourceAccelerationStructureData=world.DestAccelerationStructureData;
    ++age188;
   }else age188=0;
   l->BuildRaytracingAccelerationStructure(&desc188,0,nullptr);
   l->ResourceBarrier(1,&barrier);
   if(!dense192){swap(tr.Transition.StateBefore,tr.Transition.StateAfter);l->ResourceBarrier(1,&tr);}
   }else{
    if(dense192){
     auto ready198=cp;ready198.Transition={grid,0,ua,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE};
     l->ResourceBarrier(1,&ready198);
    }
    l->EndQuery(ticks,D3D12_QUERY_TYPE_TIMESTAMP,14);
   }
   l->EndQuery(ticks,D3D12_QUERY_TYPE_TIMESTAMP,15);
   }
   D3D12_RAYTRACING_INSTANCE_DESC e{};e.InstanceMask=255;
   for(int a=0;a<3;a++)e.Transform[a][a]=1;
   e.AccelerationStructure=world.DestAccelerationStructureData;
   OK(instances->Map(0,nullptr,&ptr));for(UINT j=0;j<blocks199;++j){
    e.InstanceID=j*cap199;e.AccelerationStructure=world.DestAccelerationStructureData+j*stride199;
    memcpy((char*)ptr+(33+j)*64,&e,64);
   }instances->Unmap(0,nullptr);
   ++worldFrames;
  }
  else for(UINT j=12;j<=15;j++)l->EndQuery(ticks,D3D12_QUERY_TYPE_TIMESTAMP,j);
  if((active16 || tl.Inputs.NumDescs==sceneCount199) && !(action188==2 && tl.Inputs.NumDescs==sceneCount199)){
   if(tl.Inputs.NumDescs!=(active16?sceneCount199:33))camera.pad=0;
   tl.Inputs.NumDescs=active16?sceneCount199:33;
   l->BuildRaytracingAccelerationStructure(&tl,0,nullptr);l->ResourceBarrier(1,&barrier);
  }
