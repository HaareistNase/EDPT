inline bool layeredType(UINT i){
 return (i>=10&&i<=13)||i==15||i==18||i==20||i==21||i==25||i==27||i>=30;
}
struct CapturedMaterial {
 ComPtr<ID3D11ShaderResourceView> maps[11];
 ComPtr<ID3D11ShaderResourceView> metal,color,detail;
 ComPtr<ID3D11ShaderResourceView> mod; UINT type=0; ComPtr<ID3D11ShaderResourceView> paints;
 ComPtr<ID3D11Buffer> constants;
};
struct CapturedBindings {
 std::map<UINT,CapturedMaterial> draws;
 ComPtr<ID3D11Buffer> uv,ids;

 void load(ID3D11Device* d,std::string id,UINT n){
  std::string base="../Path22/extra/"+id+"/",root="../Path26/extra/"+id+"/",shared="../Path23/extra/"+id+"/",old="../Path21/capture/"+id+"/";
  std::ifstream file(root+"materials.txt");
  if(!file)return;
  std::vector<float> data(n*2);
  if(!std::ifstream(root+"stream.uv",std::ios::binary).read((char*)data.data(),n*8))throw std::runtime_error("UV");
  D3D11_BUFFER_DESC b{};b.ByteWidth=n*8;b.BindFlags=D3D11_BIND_VERTEX_BUFFER;
  D3D11_SUBRESOURCE_DATA sub{data.data()};GPU(d->CreateBuffer(&b,&sub,&uv));
  std::vector<UINT> idData(n*4);
  if(!std::ifstream(root+"stream.ids",std::ios::binary).read((char*)idData.data(),n*16))throw std::runtime_error("IDs");
  b.ByteWidth=n*16;sub.pSysMem=idData.data();GPU(d->CreateBuffer(&b,&sub,&ids));
  std::map<std::string,ComPtr<ID3D11ShaderResourceView>> cache,palettes;
  std::map<UINT,UINT> mips[2];
  for(int j=0;j<2;j++){
   std::ifstream levels((j?root:old)+"levels.txt");
   UINT number,depth;while(levels>>number>>depth)mips[j][number]=depth;
  }
  UINT eid;
  while(file>>eid){
   auto& material=draws[eid];UINT pal,mod;
   if(!(file>>material.type>>mod>>pal)||material.type>=std::size(layouts))throw std::runtime_error("variant");
   bool extra=material.type>=2;
   auto tables=material.type>=13?shared:base;
   auto table=[&](std::string path,UINT stride){

    if(!palettes[path]){
  std::ifstream tintFile(path,std::ios::binary|std::ios::ate);
  UINT length=UINT(tintFile.tellg());if(!tintFile||length%stride)throw std::runtime_error("tint");
  std::vector<char> palette(length);tintFile.seekg(0);tintFile.read(palette.data(),length);
  D3D11_BUFFER_DESC tb{};tb.ByteWidth=length;tb.BindFlags=D3D11_BIND_SHADER_RESOURCE;
  tb.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;tb.StructureByteStride=stride;
  ComPtr<ID3D11Buffer> t;sub.pSysMem=palette.data();GPU(d->CreateBuffer(&tb,&sub,&t));
  GPU(d->CreateShaderResourceView(t.Get(),nullptr,&palettes[path]));
  }
    return palettes[path];
   };
   if(layouts[material.type].palette)material.paints=table(extra?tables+std::to_string(pal)+".bin":old+"palette.bin",96);
   if(mod)material.mod=table(tables+std::to_string(mod)+".bin",160);
   bool layered=layeredType(material.type);
   for(int slot=0;slot<(layered?11:3);slot++){
    UINT key,w,h;std::string fmt;
    if(!(file>>key>>w>>h>>fmt))throw std::runtime_error("texture manifest");

    if(!key||(!layered&&slot==1&&material.type!=1&&material.type!=4))continue;
    auto path=(layered?shared:extra?tables:old)+std::to_string(key)+".bin";
    bool plain=(slot==1&&material.type==4)||(layered&&!(material.type==11&&slot>=9)&&material.type!=13&&!(material.type==27&&slot>=2)&&!(material.type==25&&slot>=5)&&!(material.type==30&&slot>=6));
    // Exercise live 2D views as well as the historical array-only replay.
    if(!layered && (slot==0 || slot==2) && std::getenv("COBRA_TEST_2D"))plain=true;
    auto& view=cache[path+(plain?"-2D":"-Array")];
    if(!view&&fmt=="R32G32B32A32_FLOAT"){
     D3D11_TEXTURE3D_DESC vol{};vol.Width=w;vol.Height=h;vol.Depth=36;
     vol.MipLevels=1;vol.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;vol.BindFlags=D3D11_BIND_SHADER_RESOURCE;
     std::vector<char> bytes(w*h*36*16);
     if(!std::ifstream(path,std::ios::binary).read(bytes.data(),bytes.size()))throw std::runtime_error("volume");
     D3D11_SUBRESOURCE_DATA init{bytes.data(),w*16,w*h*16};
     ComPtr<ID3D11Texture3D> tex;GPU(d->CreateTexture3D(&vol,&init,&tex));
     GPU(d->CreateShaderResourceView(tex.Get(),nullptr,&view));
    }
    if(!view){
     D3D11_TEXTURE2D_DESC t{};t.Width=w;t.Height=h;t.ArraySize=t.MipLevels=t.SampleDesc.Count=1;
     t.Format=fmt=="BC1_UNORM"?DXGI_FORMAT_BC1_UNORM:fmt=="BC3_SRGB"?DXGI_FORMAT_BC3_UNORM_SRGB:fmt=="BC7_SRGB"?DXGI_FORMAT_BC7_UNORM_SRGB:fmt=="BC1_SRGB"?DXGI_FORMAT_BC1_UNORM_SRGB:
      fmt=="BC7_UNORM"?DXGI_FORMAT_BC7_UNORM:fmt=="B8G8R8A8_UNORM"?DXGI_FORMAT_B8G8R8A8_UNORM:fmt=="BC5_UNORM"?DXGI_FORMAT_BC5_UNORM:fmt=="BC4_UNORM"?DXGI_FORMAT_BC4_UNORM:fmt=="R8G8B8A8_UNORM"?DXGI_FORMAT_R8G8B8A8_UNORM:DXGI_FORMAT_UNKNOWN;
     t.BindFlags=D3D11_BIND_SHADER_RESOURCE;
     bool rgba=fmt=="B8G8R8A8_UNORM"||t.Format==DXGI_FORMAT_R8G8B8A8_UNORM;
     t.MipLevels=mips[extra].at(key);
     std::vector<D3D11_SUBRESOURCE_DATA> pixels;
     std::vector<std::vector<char>> bytes(t.MipLevels);
     std::ifstream source(path,std::ios::binary);
     for(auto& mip:bytes){
      UINT pitch=rgba?w*4:((w+3)/4)*(fmt=="BC3_SRGB"||fmt=="BC7_UNORM"||fmt=="BC7_SRGB"||fmt=="BC5_UNORM"?16:8);
      mip.resize(pitch*(rgba?h:(h+3)/4));
      if(!source.read(mip.data(),mip.size()))throw std::runtime_error("texture");
      pixels.push_back({mip.data(),pitch,0});
      w=std::max(1u,w/2);h=std::max(1u,h/2);
     }
     ComPtr<ID3D11Texture2D> tex;
     GPU(d->CreateTexture2D(&t,pixels.data(),&tex));
     D3D11_SHADER_RESOURCE_VIEW_DESC s{};s.Format=t.Format;s.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
     s.Texture2DArray.MipLevels=t.MipLevels;s.Texture2DArray.ArraySize=1;
     if(plain){s.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;s.Texture2D.MipLevels=t.MipLevels;}
     GPU(d->CreateShaderResourceView(tex.Get(),&s,&view));
    }
    if(layered)material.maps[slot]=view;
    else (slot==0?material.metal:slot==1?material.detail:material.color)=view;
   }
   float cb[256]{};
   if(layered){for(float& v:cb)if(!(file>>v))throw std::runtime_error("layer constants");}
   else
   for(int j=0;j<4;j++)if(!(file>>cb[layouts[material.type].gain*4+j]))throw std::runtime_error("gains");
   if(material.type==4)for(int j=0;j<8;j++)if(!(file>>cb[j<4?j:j+4]))throw std::runtime_error("detail constants");
   b.ByteWidth=sizeof(cb);b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;sub.pSysMem=cb;
   GPU(d->CreateBuffer(&b,&sub,&material.constants));
  }
 }
};

