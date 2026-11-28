#pragma once
#include <windows.h>
#include <d3d9.h>
#include <d3dx9.h>
#include <string>
#include "map_data.hpp"

namespace cprb {
void log(const char* message);
class EffectProxy final : public ID3DXEffect {
  ID3DXEffect* real_;
  LONG refs_=1;
  IDirect3DDevice9* device_=nullptr;
  IDirect3DTexture9* texture_=nullptr;
  IDirect3DBaseTexture9* savedTexture_=nullptr;
  DWORD savedSampler_[6]{};
  bool bound_=false, valid_=false, dirty_=false;
  float lastEpoch_=0;
  std::string lastError_;
  UINT width_=0,height_=0;
  D3DXHANDLE epoch_,size_;
  std::vector<D3DXHANDLE> handles_;
  MapData map_;

  void prepare();
  void bind();
  void restore();
  void invalidate(const char*);
public:
  explicit EffectProxy(ID3DXEffect* real);
  ~EffectProxy();
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** out) override;
  ULONG STDMETHODCALLTYPE AddRef() override {return InterlockedIncrement(&refs_);}
  ULONG STDMETHODCALLTYPE Release() override {ULONG r=InterlockedDecrement(&refs_);if(!r)delete this;return r;}
#define FWD(NAME,ARGS,CALL) HRESULT STDMETHODCALLTYPE NAME ARGS override {return real_->NAME CALL;}
#define RET(TYPE,NAME,ARGS,CALL) TYPE STDMETHODCALLTYPE NAME ARGS override {return real_->NAME CALL;}
  FWD(GetDesc,(D3DXEFFECT_DESC* a),(a))
  FWD(GetParameterDesc,(D3DXHANDLE a,D3DXPARAMETER_DESC* b),(a,b))
  FWD(GetTechniqueDesc,(D3DXHANDLE a,D3DXTECHNIQUE_DESC* b),(a,b))
  FWD(GetPassDesc,(D3DXHANDLE a,D3DXPASS_DESC* b),(a,b))
  FWD(GetFunctionDesc,(D3DXHANDLE a,D3DXFUNCTION_DESC* b),(a,b))
  RET(D3DXHANDLE,GetParameter,(D3DXHANDLE a,UINT b),(a,b))
  RET(D3DXHANDLE,GetParameterByName,(D3DXHANDLE a,LPCSTR b),(a,b))
  RET(D3DXHANDLE,GetParameterBySemantic,(D3DXHANDLE a,LPCSTR b),(a,b))
  RET(D3DXHANDLE,GetParameterElement,(D3DXHANDLE a,UINT b),(a,b))
  RET(D3DXHANDLE,GetTechnique,(UINT a),(a))
  RET(D3DXHANDLE,GetTechniqueByName,(LPCSTR a),(a))
  RET(D3DXHANDLE,GetPass,(D3DXHANDLE a,UINT b),(a,b))
  RET(D3DXHANDLE,GetPassByName,(D3DXHANDLE a,LPCSTR b),(a,b))
  RET(D3DXHANDLE,GetFunction,(UINT a),(a))
  RET(D3DXHANDLE,GetFunctionByName,(LPCSTR a),(a))
  RET(D3DXHANDLE,GetAnnotation,(D3DXHANDLE a,UINT b),(a,b))
  RET(D3DXHANDLE,GetAnnotationByName,(D3DXHANDLE a,LPCSTR b),(a,b))
  HRESULT STDMETHODCALLTYPE SetValue(D3DXHANDLE h,LPCVOID p,UINT n) override {return real_->SetValue(h,p,n);}
  FWD(GetValue,(D3DXHANDLE a,LPVOID b,UINT c),(a,b,c))
  FWD(SetBool,(D3DXHANDLE a,BOOL b),(a,b))
  FWD(GetBool,(D3DXHANDLE a,BOOL* b),(a,b))
  FWD(SetBoolArray,(D3DXHANDLE a,const BOOL* b,UINT c),(a,b,c))
  FWD(GetBoolArray,(D3DXHANDLE a,BOOL* b,UINT c),(a,b,c))
  FWD(SetInt,(D3DXHANDLE a,INT b),(a,b))
  FWD(GetInt,(D3DXHANDLE a,INT* b),(a,b))
  FWD(SetIntArray,(D3DXHANDLE a,const INT* b,UINT c),(a,b,c))
  FWD(GetIntArray,(D3DXHANDLE a,INT* b,UINT c),(a,b,c))
  HRESULT STDMETHODCALLTYPE SetFloat(D3DXHANDLE h,FLOAT v) override {return real_->SetFloat(h,v);}
  FWD(GetFloat,(D3DXHANDLE a,FLOAT* b),(a,b))
  HRESULT STDMETHODCALLTYPE SetFloatArray(D3DXHANDLE h,const FLOAT* v,UINT n) override {return real_->SetFloatArray(h,v,n);}
  FWD(GetFloatArray,(D3DXHANDLE a,FLOAT* b,UINT c),(a,b,c))
  HRESULT STDMETHODCALLTYPE SetVector(D3DXHANDLE h,const D3DXVECTOR4* v) override {return real_->SetVector(h,v);}
  FWD(GetVector,(D3DXHANDLE a,D3DXVECTOR4* b),(a,b))
  HRESULT STDMETHODCALLTYPE SetVectorArray(D3DXHANDLE h,const D3DXVECTOR4* v,UINT n) override {return real_->SetVectorArray(h,v,n);}
  FWD(GetVectorArray,(D3DXHANDLE a,D3DXVECTOR4* b,UINT c),(a,b,c))
  FWD(SetMatrix,(D3DXHANDLE a,const D3DXMATRIX* b),(a,b))
  FWD(GetMatrix,(D3DXHANDLE a,D3DXMATRIX* b),(a,b))
  FWD(SetMatrixArray,(D3DXHANDLE a,const D3DXMATRIX* b,UINT c),(a,b,c))
  FWD(GetMatrixArray,(D3DXHANDLE a,D3DXMATRIX* b,UINT c),(a,b,c))
  FWD(SetMatrixPointerArray,(D3DXHANDLE a,const D3DXMATRIX** b,UINT c),(a,b,c))
  FWD(GetMatrixPointerArray,(D3DXHANDLE a,D3DXMATRIX** b,UINT c),(a,b,c))
  FWD(SetMatrixTranspose,(D3DXHANDLE a,const D3DXMATRIX* b),(a,b))
  FWD(GetMatrixTranspose,(D3DXHANDLE a,D3DXMATRIX* b),(a,b))
  FWD(SetMatrixTransposeArray,(D3DXHANDLE a,const D3DXMATRIX* b,UINT c),(a,b,c))
  FWD(GetMatrixTransposeArray,(D3DXHANDLE a,D3DXMATRIX* b,UINT c),(a,b,c))
  FWD(SetMatrixTransposePointerArray,(D3DXHANDLE a,const D3DXMATRIX** b,UINT c),(a,b,c))
  FWD(GetMatrixTransposePointerArray,(D3DXHANDLE a,D3DXMATRIX** b,UINT c),(a,b,c))
  FWD(SetString,(D3DXHANDLE a,LPCSTR b),(a,b))
  FWD(GetString,(D3DXHANDLE a,LPCSTR* b),(a,b))
  FWD(SetTexture,(D3DXHANDLE a,LPDIRECT3DBASETEXTURE9 b),(a,b))
  FWD(GetTexture,(D3DXHANDLE a,LPDIRECT3DBASETEXTURE9* b),(a,b))
  FWD(GetPixelShader,(D3DXHANDLE a,LPDIRECT3DPIXELSHADER9* b),(a,b))
  FWD(GetVertexShader,(D3DXHANDLE a,LPDIRECT3DVERTEXSHADER9* b),(a,b))
  FWD(SetArrayRange,(D3DXHANDLE a,UINT b,UINT c),(a,b,c))
  FWD(GetPool,(LPD3DXEFFECTPOOL* a),(a))
  FWD(SetTechnique,(D3DXHANDLE a),(a))
  RET(D3DXHANDLE,GetCurrentTechnique,(),())
  FWD(ValidateTechnique,(D3DXHANDLE a),(a))
  FWD(FindNextValidTechnique,(D3DXHANDLE a,D3DXHANDLE* b),(a,b))
  RET(BOOL,IsParameterUsed,(D3DXHANDLE a,D3DXHANDLE b),(a,b))
  HRESULT STDMETHODCALLTYPE Begin(UINT* p,DWORD f) override {prepare();return real_->Begin(p,f);}
  HRESULT STDMETHODCALLTYPE BeginPass(UINT p) override {HRESULT h=real_->BeginPass(p);if(SUCCEEDED(h))bind();return h;}
  HRESULT STDMETHODCALLTYPE CommitChanges() override {prepare();HRESULT h=real_->CommitChanges();if(bound_)bind();return h;}
  HRESULT STDMETHODCALLTYPE EndPass() override {restore();return real_->EndPass();}
  HRESULT STDMETHODCALLTYPE End() override {restore();return real_->End();}
  FWD(GetDevice,(LPDIRECT3DDEVICE9* a),(a))
  HRESULT STDMETHODCALLTYPE OnLostDevice() override {restore();if(texture_){texture_->Release();texture_=nullptr;}dirty_=true;return real_->OnLostDevice();}
  FWD(OnResetDevice,(),())
  FWD(SetStateManager,(LPD3DXEFFECTSTATEMANAGER a),(a))
  FWD(GetStateManager,(LPD3DXEFFECTSTATEMANAGER* a),(a))
  FWD(BeginParameterBlock,(),())
  RET(D3DXHANDLE,EndParameterBlock,(),())
  FWD(ApplyParameterBlock,(D3DXHANDLE a),(a))
  FWD(DeleteParameterBlock,(D3DXHANDLE a),(a))
  FWD(CloneEffect,(LPDIRECT3DDEVICE9 a,LPD3DXEFFECT* b),(a,b))
  HRESULT STDMETHODCALLTYPE SetRawValue(D3DXHANDLE h,LPCVOID p,UINT offset,UINT n) override {return real_->SetRawValue(h,p,offset,n);}
#undef FWD
#undef RET
};
}
