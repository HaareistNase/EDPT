// Called only on a focused Ctrl+F11 rising edge. No background collection.
static void bugReport(IDXGISwapChain* chain,const DXGI_SWAP_CHAIN_DESC& sc,Router* r,bool native,bool map) noexcept {
 SYSTEMTIME t{};GetSystemTime(&t);
 wchar_t name[112]{},path[1024]{};
 swprintf_s(name,L"EDPT-bug-%04u%02u%02u-%02u%02u%02u-%03u.log",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);
 FILE* f=nullptr;
 DWORD n=GetModuleFileNameW(nullptr,path,1024);
 if(n&&n<900){
  if(auto end=wcsrchr(path,L'\\')){
   wcscpy_s(end+1,1024-(end+1-path),name);
   _wfopen_s(&f,path,L"wbx");
  }
 }
 if(!f){
  DWORD len=GetTempPathW(1024,path);if(!len||len>=900)return;
  wcscat_s(path,name);if(_wfopen_s(&f,path,L"wbx"))return;
 }
 fprintf(f,"EDPT 0.63 early FG | manual snapshot UTC %04u-%02u-%02u %02u:%02u:%02u\n",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
 fprintf(f,"output=%ux%u format=%u windowed=%u buffers=%u samples=%u flags=%08x\n",
  sc.BufferDesc.Width,sc.BufferDesc.Height,unsigned(sc.BufferDesc.Format),unsigned(sc.Windowed),sc.BufferCount,sc.SampleDesc.Count,sc.Flags);
 fprintf(f,"route=%s manualDX11=%d navigationMap=%d failedDX12=%d session=%d aa=%d reduced=%d ambient=%d status=%d\n",
  native?"DX11":"DX12",choice.manualDX11,map,failedDX12,r!=nullptr,aaEnabled,lightModes.reduced,lightModes.ambient,showStatus);
#ifndef PRESENTER_TEST
 {
  feed::reportReflexScene(f);
  auto& mgr=edpe::LatencyManager::instance();
  auto t=mgr.queryTelemetry();
  fprintf(f,"Reflex requested=%d backend=%d available=%d active=%d mode=%d vendorSleep=%d timingsValid=%d pipelineMs=%.3f queueMs=%.3f gpuMs=%.3f\n",
    hud.nvReflex,int(t.activeBackend),t.available,t.active,int(t.activeMode),mgr.lastDecision().runVendorSleep,
    t.hasDriverTimingBreakdown,t.totalPipelineLatencyMs,t.driverQueueMs,t.gpuRenderMs);
 }
#endif
 fprintf(f,"docked=%d services=%d nativeServices=%d cockpitAO=%d aoPass=%d\n",
  dockedActive(),stationServicesActive(),output&&output->nativeServices,cockpitAO,r&&r->r.cockpitApplied);
 fprintf(f,"lastGPUError=%08lx line=%d\n",static_cast<unsigned long>(lastFailure),failureLine);
 ComPtr<ID3D11Device> device;
 if(SUCCEEDED(chain->GetDevice(IID_PPV_ARGS(&device)))&&device){
  fprintf(f,"featureLevel=%x device11=%08lx\n",unsigned(device->GetFeatureLevel()),static_cast<unsigned long>(device->GetDeviceRemovedReason()));
  ComPtr<IDXGIDevice> dx;ComPtr<IDXGIAdapter> adapter;DXGI_ADAPTER_DESC desc{};
  if(SUCCEEDED(device.As(&dx))&&SUCCEEDED(dx->GetAdapter(&adapter))&&SUCCEEDED(adapter->GetDesc(&desc))){
   fprintf(f,"gpu=%04x:%04x dedicatedMiB=%llu\n",desc.VendorId,desc.DeviceId,static_cast<unsigned long long>(desc.DedicatedVideoMemory>>20));
   ComPtr<IDXGIAdapter3> a3;DXGI_QUERY_VIDEO_MEMORY_INFO info{};
   if(SUCCEEDED(adapter.As(&a3))&&SUCCEEDED(a3->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&info)))
    fprintf(f,"localUsedMiB=%llu budgetMiB=%llu\n",info.CurrentUsage>>20,info.Budget>>20);
  }
 }
 if(r&&!r->compareNative){
  auto& rt=r->r;
  fprintf(f,"atmos062 scatter=%u terrainBatch=%u terrainReady=%d planetReady=%d\n",r->scatterCount,unsigned(rt.planet.batch),rt.planet.terrainReady,rt.planet.ready);
  fprintf(f,"NVIDIA request=%u rr=%d fg=%d running=%d input=%ux%u reset=%d status=%s fgStatus=%s\n",
   nvidiaMode(),nvidiaRR(),nvidiaFG(),rt.renderer.nv.running,rt.renderer.nv.ngx.w,rt.renderer.nv.ngx.h,rt.renderer.nv.reset,rt.renderer.nv.ngx.status,rt.fg.status);
  fprintf(f,"environment=%d headlight=%d\n",rt.hasEnvironment,rt.hasHeadlight);
  auto file=r->rejection.file_name();
  if(auto p=strrchr(file,'\\'))file=p+1;
  if(auto p=strrchr(file,'/'))file=p+1;
  fprintf(f,"device12=%08lx state=%u post=%u/11 reject=%s:%u aaApplied=%d\n",
   static_cast<unsigned long>(rt.renderer.device->GetDeviceRemovedReason()),unsigned(r->state),r->post.step,file,r->rejection.line(),rt.filtered);
  fprintf(f,"vertices=%u capacity=%u lights=%u tubes=%u materials=%d ground=%d panels=%u\n",
   rt.stream.count,rt.stream.capacity,rt.grid.count,rt.grid.tubes,rt.materials,rt.planet.terrainReady,rt.panels.next);
  fprintf(f,"shipView=%d sideFocus=%d hudAfterDXR=%d laterHDR=%u\n",rt.panels.shipView,rt.panels.sideFocus,r->nativeHud,unsigned(r->lateDraws));
  fprintf(f,"active=%d effects=%d flare=%d panel=%d\n",rt.active,rt.panels.effects,r->flare,r->panel);
  if(r->state==Router::rejected&&rt.stream.reason)
   fprintf(f,"lastRejectedDraw=%s requestedVertices=%llu\n",rt.stream.reason,rt.stream.request);
 }
 fclose(f);
}
