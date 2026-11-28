#include "effect_proxy.hpp"
#include <cstring>
#include <cstdio>

namespace cprb {
static const D3DSAMPLERSTATETYPE samplerStates[]={D3DSAMP_ADDRESSU,D3DSAMP_ADDRESSV,
  D3DSAMP_MINFILTER,D3DSAMP_MAGFILTER,D3DSAMP_MIPFILTER,D3DSAMP_SRGBTEXTURE};
static const DWORD samplerValues[]={D3DTADDRESS_CLAMP,D3DTADDRESS_CLAMP,D3DTEXF_POINT,
  D3DTEXF_POINT,D3DTEXF_NONE,0};
static bool integral(float x,float lo,float hi) {
  return std::isfinite(x)&&x>=lo&&x<=hi&&std::floor(x)==x;
}
EffectProxy::EffectProxy(ID3DXEffect* real):real_(real) {
  if(FAILED(real_->GetDevice(&device_))) throw std::runtime_error("Cannot get D3D device");
  epoch_=real_->GetParameterByName(nullptr,"cprbepoch");
  size_=real_->GetParameterByName(nullptr,"cprbsize");
  float count=0;real_->GetFloat(real_->GetParameterByName(nullptr,"cprbcount"),&count);
  if(!epoch_||!size_||!integral(count,1,16777215)) {
    device_->Release();device_=nullptr;throw std::runtime_error("Invalid CPRB effect layout");
  }
  try {
    handles_.reserve(size_t(count));
    for(size_t i=0;i<size_t(count);++i) {
      std::string name="cprbcenter"+std::to_string(i);
      D3DXHANDLE h=real_->GetParameterByName(nullptr,name.c_str());
      if(!h)throw std::runtime_error("Missing center parameter");
      handles_.push_back(h);
    }
  } catch(...) {device_->Release();device_=nullptr;throw;}
  log("Dynamic effect loaded. All center parameters found.");
}
EffectProxy::~EffectProxy() {
  restore();if(texture_)texture_->Release();if(device_)device_->Release();real_->Release();
}
HRESULT EffectProxy::QueryInterface(REFIID iid,void** out) {
  if(!out)return E_POINTER;
  static const GUID effectID={0xf6ceb4b3,0x4e4c,0x40dd,{0xb8,0x83,0x8d,0x8d,0xe5,0xea,0x0c,0xd5}};
  static const GUID unknownID={0,0,0,{0xc0,0,0,0,0,0,0,0x46}};
  if(IsEqualGUID(iid,effectID)||IsEqualGUID(iid,unknownID)) {*out=this;AddRef();return S_OK;}
  *out=nullptr;return E_NOINTERFACE;
}
void EffectProxy::invalidate(const char* message) {
  if(lastError_!=message) { log(message);lastError_=message; }
  valid_=false;
  D3DXVECTOR4 v(0,0,0,0);real_->SetVector(size_,&v);
}
void EffectProxy::prepare() {
  try {
    float epoch=0;
    if(FAILED(real_->GetFloat(epoch_,&epoch))||epoch<=0)return;
    if(epoch!=lastEpoch_) {
      // An invalid frame must not be retried for every draw call.
      lastEpoch_=epoch;
      float unit=0;
      auto unitHandle=real_->GetParameterByName(nullptr,"cprbunit");
      if(!unitHandle || FAILED(real_->GetFloat(unitHandle,&unit)) || !std::isfinite(unit) || unit<=0)
        throw std::runtime_error("Invalid shader unit; waiting for a complete frame");
      std::vector<Center> input;input.reserve(handles_.size());
      for(auto h:handles_) {
        D3DXVECTOR4 c;
        if(FAILED(real_->GetVector(h,&c)))
          throw std::runtime_error("Cannot read center parameter");
        // Warband may scale shader values independently of the script multiplier.
        // The old renderer already used cprbunit to undo this conversion.
        double owner=double(c.z)/unit,rgb=double(c.w)/unit;
        float x=c.x/unit,y=c.y/unit;
        if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(owner)||!std::isfinite(rgb)||
           owner<-.01||owner>16777215.01||rgb<-1.0||rgb>16777216.0||
           std::abs(owner-std::round(owner))>.01) {
          char message[256];
          std::snprintf(message,sizeof(message),"Invalid center %lu: raw=(%.9g,%.9g,%.9g,%.9g), unit=%.9g",
              static_cast<unsigned long>(input.size()),c.x,c.y,c.z,c.w,unit);
          throw std::runtime_error(message);
        }
        input.push_back({x*.25f,y*.25f,uint32_t(std::round(owner)),
            uint32_t(std::max(0.0,std::min(16777215.0,std::round(rgb))))});
      }
      dirty_=map_.update(input)||dirty_||!valid_;
      lastEpoch_=epoch;
    }
    if(!dirty_)return;
    auto data=map_.texels();
    if(data.empty()){invalidate("Empty map data");return;}
    D3DCAPS9 caps{};
    if(FAILED(device_->GetDeviceCaps(&caps)))throw std::runtime_error("Cannot read device capabilities");
    // Power-of-two dimensions also work on older D3D9 adapters.
    UINT width=1,height=1;
    while(size_t(width)*width<data.size()&&width<=caps.MaxTextureWidth/2)width*=2;
    while(size_t(width)*height<data.size()&&height<=caps.MaxTextureHeight/2)height*=2;
    if(size_t(width)*height<data.size()||width>caps.MaxTextureWidth||height>caps.MaxTextureHeight)
      throw std::runtime_error("All centers do not fit this GPU's texture dimensions; none discarded");
    if(!texture_||width!=width_||height!=height_) {
      IDirect3DTexture9* fresh=nullptr;
      HRESULT hr=device_->CreateTexture(width,height,1,D3DUSAGE_DYNAMIC,D3DFMT_A32B32G32R32F,
                                       D3DPOOL_DEFAULT,&fresh,nullptr);
      if(FAILED(hr))throw std::runtime_error("Cannot allocate float map texture (unsupported format or memory)");
      if(texture_)texture_->Release();
      texture_=fresh;width_=width;height_=height;
    }
    D3DLOCKED_RECT locked{};
    if(FAILED(texture_->LockRect(0,&locked,nullptr,D3DLOCK_DISCARD)))
      throw std::runtime_error("Cannot update map texture");
    size_t copied=0;
    for(UINT y=0;y<height_;++y) {
      auto dest=static_cast<unsigned char*>(locked.pBits)+y*locked.Pitch;
      size_t n=std::min(size_t(width_),data.size()-copied);
      if(n)std::memcpy(dest,data.data()+copied,n*sizeof(data[0]));
      if(n<width_)std::memset(dest+n*sizeof(data[0]),0,(width_-n)*sizeof(data[0]));
      copied+=n;
    }
    texture_->UnlockRect(0);
    D3DXVECTOR4 size(float(width_),float(height_),float(map_.nodes.size()),1.f);
    if(FAILED(real_->SetVector(size_,&size)))throw std::runtime_error("Cannot set texture dimensions");
    dirty_=false;valid_=true;lastError_.clear();
  }catch(const std::exception& e){dirty_=false;invalidate(e.what());}
  catch(...){dirty_=false;invalidate("Unexpected error preparing map data");}
}
void EffectProxy::bind() {
  if(!valid_||!texture_)return;
  D3DXTECHNIQUE_DESC desc{};
  if(FAILED(real_->GetTechniqueDesc(real_->GetCurrentTechnique(),&desc))||!desc.Name)return;
  const char* n=desc.Name;
  if(std::strncmp(n,"diffuse_map",11)&&std::strncmp(n,"map_mountain",12))return;
  if(!bound_) {
    if(FAILED(device_->GetTexture(15,&savedTexture_)))return;
    for(size_t i=0;i<6;++i) if(FAILED(device_->GetSamplerState(15,samplerStates[i],&savedSampler_[i]))) {
      if(savedTexture_){savedTexture_->Release();savedTexture_=nullptr;}return;
    }
    bound_=true;
  }
  device_->SetTexture(15,texture_);
  for(size_t i=0;i<6;++i)device_->SetSamplerState(15,samplerStates[i],samplerValues[i]);
}
void EffectProxy::restore() {
  if(!bound_)return;
  device_->SetTexture(15,savedTexture_);
  for(size_t i=0;i<6;++i)device_->SetSamplerState(15,samplerStates[i],savedSampler_[i]);
  if(savedTexture_)savedTexture_->Release();
  savedTexture_=nullptr;bound_=false;
}
}
