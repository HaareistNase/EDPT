 {
  auto& renderer=run->renderer;
  D3D12_COMPUTE_PIPELINE_STATE_DESC ps{renderer.root.Get(),{hit67,sizeof(hit67)}};
  renderer.pipeline.Reset();GPU(d->CreateComputePipelineState(&ps,IID_PPV_ARGS(&renderer.pipeline)));
  renderer.baselinePS=renderer.pipeline;
  // Two overlapping planes with different materials, partial coverage and holes.
  UINT side=frameWidth==3840?1024:128;
  run->stream.count=side*side*12;
  std::vector<std::array<float,4>> input(run->stream.count);
  UINT index=0;
  for(UINT plane=0;plane<2;plane++)for(UINT y=0;y<side;y++)for(UINT x=0;x<side;x++){
   float z=1.f+plane,step=1.f/side;
   auto put=[&](UINT i,UINT j){input[index++]={(x+i)*step,(y+j)*step,z,1};};
   put(0,0);put(1,0);put(0,1);put(1,1);put(0,1);put(1,0);
  }
  D3D11_BOX region{0,0,0,4096,UINT(input.size()/4096),1};
  c->UpdateSubresource(run->stream.geometry.texture.Get(),0,&region,input.data(),4096*16,0);
  auto topScratch=renderer.top.ScratchAccelerationStructureData;
  std::vector<UINT> reference(N);
  for(unsigned phase=0;phase<2;phase++){
   if(phase){
    for(UINT k=0;k<4096;k++)input[k][2]=3;
    region.bottom=1;c->UpdateSubresource(run->stream.geometry.texture.Get(),0,&region,input.data(),4096*16,0);
   }
   for(UINT mode=0;mode<3;mode++){
    const UINT slots=mode?3:2;
    const UINT loops=phase?4:(side==1024?28:10);
    renderer.top.ScratchAccelerationStructureData=mode==2?topScratch:renderer.bottom.ScratchAccelerationStructureData;
    times.start(q.Get(),loops);
    for(UINT j=0;j<loops;j++){
     Runtime::RecordJob job{*run,48,0,1};
     if(mode==2&&j!=0)job.start();
     GPU(c->Signal(t.first.Get(),run->done+1));c->Flush();
     if(mode==2){
      job.join();
      // Only the first submission in each phase changes geometry.
      if(j)job.replaceWithReuse();
     }
     else{
      times.current=UINT((run->done/2)%slots);
      run->retire(times.current);
      auto& cmd=run->commands[times.current];
      GPU(cmd.alloc->Reset());GPU(cmd.list->Reset(cmd.alloc.Get(),nullptr));
      times.begin(run->stream.count,0,48,1);
      renderer.reference66(cmd.list.Get(),run->stream,48);
      GPU(cmd.list->Close());
     }
     GPU(q->Wait(t.second.Get(),run->done+1));
     ID3D12CommandList* batch=run->commands[times.current].list.Get();
     q->ExecuteCommandLists(1,&batch);
     GPU(q->Signal(t.second.Get(),run->done+2));run->done+=2;
     times.slot[times.current].ready=run->done;
     GPU(c->Wait(t.first.Get(),run->done));
     run->copyHDR(scene.Get());
    }
    c->CopyResource(read.Get(),scene.Get());c->Flush();run->drain();
    if(times.used!=loops||times.pending())return 100;
    GPU(c->Map(read.Get(),0,D3D11_MAP_READ,0,&m));
    size_t errors=0,changed=0;
    for(UINT y=0;y<frameHeight;y++){
     auto row=(UINT*)((BYTE*)m.pData+y*m.RowPitch);
     auto ref=reference.data()+frameWidth*y;
     if(!mode){
      if(phase)for(UINT x=0;x<frameWidth;x++)changed+=ref[x]!=row[x];
      memcpy(ref,row,4*frameWidth);
     }else errors+=memcmp(row,ref,4*frameWidth)!=0;
    }
    c->Unmap(read.Get(),0);
    if(errors||(!mode&&phase&&!changed)||reference.front()==reference.back())return 101;
    if(!phase){
     std::vector<double> total,as;
     for(UINT i=3;i<loops;i++){
      auto* tick=times.rows[i].t;
      total.push_back((tick[3]-tick[0])*1000./times.hz);
      as.push_back((tick[2]-tick[1])*1000./times.hz);
     }
     std::sort(total.begin(),total.end());std::sort(as.begin(),as.end());
     printf("DXR mode %u slots %u triangles %u median build interval %.4f GPU total %.4f ms\n",mode,slots,run->stream.count/3,as[as.size()/2],total[total.size()/2]);
    }
   }
  }
  if(frameWidth==3840||frameWidth==1366){
   auto& ab=run->probe;
   if(!ab.arm(c.Get(),false))return 102;
   times.start(q.Get());
   for(int iter=0;ab.target&&iter<1200;iter++){
    if(auto row=ab.active){
     Runtime::RecordJob job{*run,48,0,row->at};
     row->bits=48;row->vertices=run->stream.count;
     job.start();row->asyncRecord=job.threaded;
     GPU(c->Signal(t.first.Get(),run->done+1));c->Flush();
     job.join();
     if(!job.threaded)return 103;
     GPU(q->Wait(t.second.Get(),run->done+1));
     ID3D12CommandList* batch=run->commands[times.current].list.Get();
     q->ExecuteCommandLists(1,&batch);
     GPU(q->Signal(t.second.Get(),run->done+2));run->done+=2;
     times.slot[times.current].ready=run->done;
     GPU(c->Wait(t.first.Get(),run->done));run->copyHDR(scene.Get());
    }
    ab.boundary(true);c->Flush();if(!ab.active)Sleep(1);
   }
   run->drain();
   if(ab.target||ab.count!=600||times.used!=600||times.pending())return 104;
   int totals[2]={},pairs=0;
   for(UINT i=0;i<600;i++){
    auto& r=ab.rows[i];
    if(!r.valid||r.block!=1+i/50||r.warm!=(i%50<5)||r.path!=((i/50%4==0||i/50%4==3)?70u:72u))return 105;
    if(i%50==0){if(r.different!=0)return 106;++pairs;}
    if(!r.warm)++totals[r.path==72?1:0];
    if(std::count_if(times.rows,times.rows+600,[&](auto& g){return g.qpc==r.at;})!=1)return 107;
   }
   if(totals[0]!=270||totals[1]!=270||pairs!=12)return 108;
   printf("PASS ABBA 600 frames, 270+270 measured, 12 identical HDR pairs at %ux%u\n",frameWidth,frameHeight);
  }
  puts("PASS AS list replacement, DXR primitive IDs vs Path66, overlapping and changed geometry, sync fallback and worker");
 }
