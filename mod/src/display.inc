#include "display_vs.h"
#include "display_ps.h"
#include "display_srgb.h"

static ComPtr<ID3D11Buffer> roomBuffer;
struct RoomView { float position[4], rotation[4], bounds[4], yaw[4]; };
static ComPtr<ID3D11SamplerState> displaySampler;
static ComPtr<ID3D11Texture2D> eyeSource;
static ComPtr<ID3D11ShaderResourceView> eyeInput;
static ComPtr<ID3D11VertexShader> displayVS;
static ComPtr<ID3D11PixelShader> displayPS;
static std::vector<ComPtr<ID3D11RenderTargetView>> eyeTargets[2];
static bool prepareDisplay() {
  D3D11_BUFFER_DESC cb{};
  cb.ByteWidth=sizeof(RoomView);cb.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
  cb.Usage=D3D11_USAGE_DEFAULT;
  roomBuffer.Reset();
  if(FAILED(gpu->CreateBuffer(&cb,nullptr,&roomBuffer)))return false;
  const bool bgra=format==DXGI_FORMAT_B8G8R8A8_UNORM || format==DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
  const bool srgb=format==DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || format==DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
  D3D11_TEXTURE2D_DESC desc{};
  desc.Width=width; desc.Height=height; desc.ArraySize=desc.MipLevels=desc.SampleDesc.Count=1;
  desc.Format=bgra?DXGI_FORMAT_B8G8R8A8_UNORM:DXGI_FORMAT_R8G8B8A8_UNORM;
  desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
  D3D11_SAMPLER_DESC sampler{};
  sampler.Filter=D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
  sampler.AddressU=sampler.AddressV=sampler.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
  sampler.ComparisonFunc=D3D11_COMPARISON_NEVER;
  if(FAILED(gpu->CreateSamplerState(&sampler,&displaySampler)))return false;
  if(FAILED(gpu->CreateTexture2D(&desc,nullptr,&eyeSource)) ||
     FAILED(gpu->CreateShaderResourceView(eyeSource.Get(),nullptr,&eyeInput)) ||
     FAILED(gpu->CreateVertexShader(displayVertex,sizeof(displayVertex),nullptr,&displayVS)) ||
     FAILED(gpu->CreatePixelShader(srgb?encodedDisplay:plainDisplay,
       srgb?sizeof(encodedDisplay):sizeof(plainDisplay),nullptr,&displayPS))) return false;
  for(int side=0;side<2;++side){
    eyeTargets[side].resize(images[side].size());
    for(size_t i=0;i<images[side].size();++i){
      D3D11_RENDER_TARGET_VIEW_DESC view{};
      view.Format=format;view.ViewDimension=D3D11_RTV_DIMENSION_TEXTURE2D;
      if(FAILED(gpu->CreateRenderTargetView(images[side][i].texture,&view,&eyeTargets[side][i])))return false;
    }
  }
  return true;
}
static bool displayReady;
static void drawDisplay(int side,unsigned index,bool room) {
  const auto &e=eyes[side];auto p=e.pose.position;auto q=e.pose.orientation;
  static const float sharp=std::clamp(int(GetPrivateProfileIntW(
      L"Display",L"SharpenPercent",40,L".\\AC2 VR\\camera.ini")),0,100)*.01f;
  RoomView params={{p.x-origin.x,p.y-origin.y,p.z-origin.z,room?1.f:0.f},
      {q.x,q.y,q.z,q.w},{tanf(e.fov.angleLeft),tanf(e.fov.angleRight),
      tanf(e.fov.angleUp),tanf(e.fov.angleDown)},{cosf(originYaw),sinf(originYaw),sharp,0}};
  ctx->UpdateSubresource(roomBuffer.Get(),0,nullptr,&params,0,0);
  ctx->PSSetConstantBuffers(0,1,roomBuffer.GetAddressOf());
  D3D11_VIEWPORT viewport{0,0,float(outputWidth[side]),float(outputHeight[side]),0,1};
  ctx->RSSetViewports(1,&viewport);
  ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  ctx->VSSetShader(displayVS.Get(),nullptr,0);
  ctx->PSSetShader(displayPS.Get(),nullptr,0);
  ctx->PSSetSamplers(0,1,displaySampler.GetAddressOf());
  ctx->PSSetShaderResources(0,1,eyeInput.GetAddressOf());
  ctx->OMSetRenderTargets(1,eyeTargets[side][index].GetAddressOf(),nullptr);
  ctx->Draw(3,0);
  ctx->OMSetRenderTargets(0,nullptr,nullptr);
  ID3D11ShaderResourceView *empty=nullptr;
  ctx->PSSetShaderResources(0,1,&empty);
}
