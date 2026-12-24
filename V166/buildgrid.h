  UINT transport=mapped103?*(UINT*)(mapped103+792+O*4):0;
  bool direct=transport==0x164 && link164;
  bool active16=(direct||transport==0x160) && assets.size()==33;
  if(active16){
   auto packet166=mapped103+796+O*4+bytes16+8+2097152;
   UINT size166;memcpy(&size166,packet166,4);if(size166<61216||size166>8388608)return 7;
   void* ptr;{OK(surfaceUpload->Map(0,nullptr,&ptr));
   memcpy((BYTE*)ptr+bytes16,packet166+4,size166);if(!direct)memcpy(ptr,mapped103+796+O*4,bytes16);surfaceUpload->Unmap(0,nullptr);}
   D3D12_RESOURCE_BARRIER cp{};cp.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
   cp.Transition={surfaceGPU,0,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST};
   l->ResourceBarrier(1,&cp);
   l->CopyBufferRegion(surfaceGPU,bytes16,surfaceUpload,bytes16,size166);
   if(direct){
    D3D12_TEXTURE_COPY_LOCATION src{},dst{};
    src.pResource=link164;src.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    dst.pResource=surfaceGPU;dst.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    dst.PlacedFootprint.Footprint={DXGI_FORMAT_R8G8B8A8_UNORM,15360,1440,1,61440};
    D3D12_RESOURCE_BARRIER b=cp;b.Transition={link164,0,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_COPY_SOURCE};
    l->ResourceBarrier(1,&b);l->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
    swap(b.Transition.StateBefore,b.Transition.StateAfter);l->ResourceBarrier(1,&b);
   }else l->CopyBufferRegion(surfaceGPU,0,surfaceUpload,0,bytes16);
   swap(cp.Transition.StateBefore,cp.Transition.StateAfter);l->ResourceBarrier(1,&cp);
   l->SetPipelineState(pso);l->SetComputeRootSignature(root);
   l->SetComputeRootShaderResourceView(0,tl.DestAccelerationStructureData);
   l->SetComputeRootShaderResourceView(1,vb->GetGPUVirtualAddress());
   l->SetComputeRootShaderResourceView(2,ib->GetGPUVirtualAddress());
   l->SetComputeRootShaderResourceView(5,surfaceGPU->GetGPUVirtualAddress());
   l->SetComputeRootUnorderedAccessView(3,va16);
   camera.m|=64;l->SetComputeRoot32BitConstants(4,52,&camera,0);camera.m&=~64u;
   l->Dispatch(320,180,1);
   D3D12_RESOURCE_BARRIER tr{};tr.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
   tr.Transition={grid,0,ua,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE};
   l->ResourceBarrier(1,&tr);
   l->BuildRaytracingAccelerationStructure(&world,0,nullptr);
   l->ResourceBarrier(1,&barrier);
   swap(tr.Transition.StateBefore,tr.Transition.StateAfter);l->ResourceBarrier(1,&tr);
   D3D12_RAYTRACING_INSTANCE_DESC e{};e.InstanceMask=255;
   for(int a=0;a<3;a++)e.Transform[a][a]=1;
   e.AccelerationStructure=world.DestAccelerationStructureData;
   OK(instances->Map(0,nullptr,&ptr));memcpy((char*)ptr+33*64,&e,64);instances->Unmap(0,nullptr);
   ++worldFrames;
  }
  if(active16 || tl.Inputs.NumDescs==34){
   if(tl.Inputs.NumDescs!=(active16?34:33))camera.pad=0;
   tl.Inputs.NumDescs=active16?34:33;
   l->BuildRaytracingAccelerationStructure(&tl,0,nullptr);l->ResourceBarrier(1,&barrier);
  }
