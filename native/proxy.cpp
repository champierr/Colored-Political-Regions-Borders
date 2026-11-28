// A local D3DX proxy, not an injector. All unmodified exports forward to the
// original Microsoft DLL beside this file. No network, services or persistence.
#include "effect_proxy.hpp"
#include <cstdio>
#include <cstring>

static HMODULE selfModule=nullptr;
static HMODULE original=nullptr;
static INIT_ONCE init=INIT_ONCE_STATIC_INIT;
static std::wstring sibling(const wchar_t* name) {
  wchar_t path[32768];DWORD n=GetModuleFileNameW(selfModule,path,32768);
  if(!n||n>=32768)return L"";
  std::wstring full(path,n);auto at=full.find_last_of(L"\\/");
  if(at==std::wstring::npos)return L"";
  return full.substr(0,at+1)+name;
}
namespace cprb {
void log(const char* message) {
  auto path=sibling(L"CPRB-runtime.log");if(path.empty())return;
  HANDLE f=CreateFileW(path.c_str(),FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,
                       nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
  if(f==INVALID_HANDLE_VALUE)return;
  DWORD done;WriteFile(f,message,DWORD(std::strlen(message)),&done,nullptr);
  WriteFile(f,"\r\n",2,&done,nullptr);CloseHandle(f);
}
}
static BOOL CALLBACK initialize(PINIT_ONCE,PVOID,PVOID*) {
  auto path=sibling(L"cprb_original_d3dx9_42.dll");
  if(!path.empty())original=LoadLibraryExW(path.c_str(),nullptr,LOAD_WITH_ALTERED_SEARCH_PATH);
  if(!original)cprb::log("Original D3DX DLL could not be loaded. Restore the DLL backup.");
  return TRUE;
}
static FARPROC function(const char* name) {
  InitOnceExecuteOnce(&init,initialize,nullptr,nullptr);
  return original?GetProcAddress(original,name):nullptr;
}
static HRESULT wrap(HRESULT hr,ID3DXEffect** out) {
  if(FAILED(hr)||!out||!*out)return hr;
  float version=0;
  auto h=(*out)->GetParameterByName(nullptr,"cprbprotocol");
  if(!h||FAILED((*out)->GetFloat(h,&version))||version!=2.f)return hr;
  try {*out=new cprb::EffectProxy(*out);}
  catch(const std::exception& e){cprb::log(e.what());}
  catch(...){cprb::log("Unable to create dynamic effect; ordinary terrain remains enabled.");}
  return hr;
}
extern "C" HRESULT WINAPI CPRB_CreateEffectFromFileA(IDirect3DDevice9* dev,LPCSTR file,
 const D3DXMACRO* defines,ID3DXInclude* include,DWORD flags,ID3DXEffectPool* pool,
 ID3DXEffect** out,ID3DXBuffer** errors) {
  auto f=reinterpret_cast<decltype(&D3DXCreateEffectFromFileA)>(function("D3DXCreateEffectFromFileA"));
  return f?wrap(f(dev,file,defines,include,flags,pool,out,errors),out):E_FAIL;
}
extern "C" HRESULT WINAPI CPRB_CreateEffectFromFileW(IDirect3DDevice9* dev,LPCWSTR file,
 const D3DXMACRO* defines,ID3DXInclude* include,DWORD flags,ID3DXEffectPool* pool,
 ID3DXEffect** out,ID3DXBuffer** errors) {
  auto f=reinterpret_cast<decltype(&D3DXCreateEffectFromFileW)>(function("D3DXCreateEffectFromFileW"));
  return f?wrap(f(dev,file,defines,include,flags,pool,out,errors),out):E_FAIL;
}
extern "C" HRESULT WINAPI CPRB_CreateEffect(IDirect3DDevice9* dev,LPCVOID data,UINT len,
 const D3DXMACRO* defines,ID3DXInclude* include,DWORD flags,ID3DXEffectPool* pool,
 ID3DXEffect** out,ID3DXBuffer** errors) {
  auto f=reinterpret_cast<decltype(&D3DXCreateEffect)>(function("D3DXCreateEffect"));
  return f?wrap(f(dev,data,len,defines,include,flags,pool,out,errors),out):E_FAIL;
}
BOOL WINAPI DllMain(HINSTANCE mod,DWORD reason,LPVOID) {
  if(reason==DLL_PROCESS_ATTACH){selfModule=mod;DisableThreadLibraryCalls(mod);}
  return TRUE;
}
