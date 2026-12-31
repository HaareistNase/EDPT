 void reference66(ID3D12GraphicsCommandList4* l,const Stream& s,UINT layers){
  times.stamp(l,0);
  if(!s.count||s.count%3||s.count>maxVertices)throw std::invalid_argument("invalid geometry");
  auto transition=[&](ID3D12Resource* res,D3D12_RESOURCE_STATES a,D3D12_RESOURCE_STATES b){
   D3D12_RESOURCE_BARRIER x{};x.Transition={res,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,a,b};l->ResourceBarrier(1,&x);
  };
  if(detailChain){
   transition(detailChain.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
   D3D12_TEXTURE_COPY_LOCATION from{},to{};
   from.pResource=detailSource.Get();to.pResource=detailChain.Get();
   for(UINT dim=1024;dim;dim>>=1,++to.SubresourceIndex){
    UINT x=2048-2*dim;D3D12_BOX box{x,0,0,x+dim,dim,1};
    l->CopyTextureRegion(&to,0,0,0,&from,&box);
   }
   transition(detailChain.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
  }
  D3D12_TEXTURE_COPY_LOCATION dst{},src{};dst.pResource=positions.Get();dst.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
  src.pResource=s.geometry.resource.Get();dst.PlacedFootprint=positionFootprint;
  D3D12_BOX box{0,0,0,Stream::width,(s.count+Stream::width-1)/Stream::width,1};
  l->CopyTextureRegion(&dst,0,0,0,&src,&box);
  transition(positions.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
  geo.Triangles.VertexCount=s.count;
  D3D12_RESOURCE_BARRIER fence{};fence.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;
  l->ResourceBarrier(1,&fence);
  times.stamp(l,1);
  l->BuildRaytracingAccelerationStructure(&bottom,0,nullptr);l->ResourceBarrier(1,&fence);
  auto sharedTop=top;sharedTop.ScratchAccelerationStructureData=bottom.ScratchAccelerationStructureData;
  l->BuildRaytracingAccelerationStructure(&sharedTop,0,nullptr);l->ResourceBarrier(1,&fence);
  times.stamp(l,2);
  l->SetComputeRootSignature(root.Get());
  l->SetPipelineState(pipeline.Get());
  l->SetDescriptorHeaps(1,heap.GetAddressOf());
  l->SetComputeRoot32BitConstant(3,layers,0);
  l->SetComputeRootShaderResourceView(0,tlas->GetGPUVirtualAddress());
  l->SetComputeRootDescriptorTable(1,heap->GetGPUDescriptorHandleForHeapStart());
  l->SetComputeRootShaderResourceView(2,positions->GetGPUVirtualAddress());
  transition(hdr.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
  l->Dispatch(dispatchWidth,dispatchHeight,1);
  times.stamp(l,3);
  transition(hdr.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COMMON);
  transition(positions.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
 }
