#include "bridge.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <dxgi.h>
#include <mutex>
#include <string>
#include <vector>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;
#define XR_FUNCTIONS(F)                                                        \
  F(CreateActionSet)                                                           \
  F(CreateAction)                                                              \
  F(StringToPath)                                                              \
  F(SuggestInteractionProfileBindings)                                         \
  F(AttachSessionActionSets)                                                   \
  F(SyncActions)                                                               \
  F(GetActionStateVector2f)                                                    \
  F(GetActionStateBoolean) F(GetSystem) F(CreateSession)                       \
      F(CreateReferenceSpace) F(EnumerateViewConfigurationViews)               \
          F(EnumerateSwapchainFormats) F(CreateSwapchain)                      \
              F(EnumerateSwapchainImages) F(PollEvent) F(BeginSession)         \
                  F(EndSession) F(WaitFrame) F(BeginFrame) F(LocateViews)      \
                      F(AcquireSwapchainImage) F(WaitSwapchainImage)           \
                          F(ReleaseSwapchainImage) F(EndFrame)                 \
                              F(GetD3D11GraphicsRequirementsKHR)               \
                                  F(GetInstanceProperties)
#define DECLARE(n) static PFN_xr##n xr##n;
XR_FUNCTIONS(DECLARE)
static XrInstance instance;
static PFN_xrCreateActionSpace xrCreateActionSpace;
static PFN_xrLocateSpace locateGrip; static PFN_xrGetActionStateFloat scalarState;
static PFN_xrCreateHandTrackerEXT createTracker;
static PFN_xrLocateHandJointsEXT locateJoints;
static XrHandTrackerEXT trackers[2]{};
static bool reportsHandSource=false;
HandSample hands[2]{};
static std::mutex lifecycle;
static PFN_xrDestroyInstance destroyInstance;
static XrSession session;
static XrSpace space, viewSpace, floorSpace;
float floorEyeHeight=0;
static PFN_xrApplyHapticFeedback pulseHand;
static XrSwapchain chains[2];
static ComPtr<ID3D11Device> gpu;
static ComPtr<ID3D11DeviceContext> ctx;
static std::vector<XrSwapchainImageD3D11KHR> images[2];
static XrFrameState frame{XR_TYPE_FRAME_STATE};
static bool running, begun, valid, recentered;
static UINT width,height,outputWidth[2],outputHeight[2];
UINT eyeSourceWidth,eyeSourceHeight;
IDirect3DSurface9 *sceneOutput=nullptr;
static DXGI_FORMAT format;
static ComPtr<IDirect3DSurface9> packed, cpu;
XrView eyes[2] = {{XR_TYPE_VIEW}, {XR_TYPE_VIEW}};
XrVector3f origin{};
void recenterOnNextPose() { recentered = false; }
float originYaw;
bool simulationSession=false;
static bool check(XrResult result, const char *call) {
  if (XR_SUCCEEDED(result))
    return true;
  note("%s failed %d", call, result);
  return false;
}
#define TRY(call)                                                              \
  if (!check((call), #call))                                                   \
  return false
#include "display.inc"
#include <mmsystem.h>
#include "navigation.inc"
#include "blade_input.inc"
static ULONGLONG retryAt;
bool headsetRetryDue() { return retryAt && GetTickCount64() >= retryAt; }
bool startXR(UINT w, UINT h) {
  if (!instance) {
    wchar_t simDir[MAX_PATH]{};
    if (GetPrivateProfileStringW(L"test", L"run", L"", simDir, MAX_PATH,
                                 L".\\AC2 VR\\logs\\session.ini")) {
      simulationSession=true;
      wchar_t root[MAX_PATH];
      GetFullPathNameW(L"AC2 VR\\tools\\XR_SIM_XR_Tape", MAX_PATH, root,
                       nullptr);
      auto set = [&](const wchar_t *key, const wchar_t *base,
                     const wchar_t *suffix) {
        std::wstring path(base);
        path += suffix;
        SetEnvironmentVariableW(key, path.c_str());
      };
      set(L"XR_RUNTIME_JSON", root, L"\\runtime\\x86\\xrsim.json");
      set(L"XR_API_LAYER_PATH", root, L"\\tape\\x86");
      SetEnvironmentVariableW(L"XR_ENABLE_API_LAYERS",
                              L"XR_APILAYER_XRTAPE_recorder");
      set(L"XRSIM_DIR", simDir, L"\\sim");
      set(L"XRTAPE_DIR", simDir, L"\\tape");
      SetEnvironmentVariableW(L"XRTAPE_MAX_FRAMES", L"12000");
    }
    if(!simulationSession){
      wchar_t manifest[MAX_PATH]{};
      if(GetPrivateProfileStringW(L"Headset",L"RuntimeManifest",L"",manifest,MAX_PATH,L".\\AC2 VR\\camera.ini") &&
         GetFileAttributesW(manifest)!=INVALID_FILE_ATTRIBUTES)
        SetEnvironmentVariableW(L"XR_RUNTIME_JSON",manifest);
    }
    static HMODULE loader = LoadLibraryW(
        L"AC2 VR\\tools\\XR_SIM_XR_Tape\\runtime\\x86\\openxr_loader.dll");
    if (!loader) {
      note("loader error %lu", GetLastError());
      return false;
    }
    auto get = (PFN_xrGetInstanceProcAddr)GetProcAddress(
        loader, "xrGetInstanceProcAddr");
    PFN_xrCreateInstance create{};
    if (!get || XR_FAILED(get(XR_NULL_HANDLE, "xrCreateInstance",
                              (PFN_xrVoidFunction *)&create)))
      return false;
    XrInstanceCreateInfo ci{XR_TYPE_INSTANCE_CREATE_INFO};
    strcpy_s(ci.applicationInfo.applicationName, "Assassins Creed II VR");
    ci.applicationInfo.apiVersion = XR_MAKE_VERSION(1, 0, 0);
    const char *extensions[] = {XR_KHR_D3D11_ENABLE_EXTENSION_NAME,
                                XR_EXT_HAND_TRACKING_EXTENSION_NAME,
                                XR_EXT_HAND_TRACKING_DATA_SOURCE_EXTENSION_NAME};
    ci.enabledExtensionCount = 1;
    ci.enabledExtensionNames = extensions;
    PFN_xrEnumerateInstanceExtensionProperties enumerate{};
    if (XR_SUCCEEDED(get(XR_NULL_HANDLE,
                         "xrEnumerateInstanceExtensionProperties",
                         (PFN_xrVoidFunction *)&enumerate)) &&
        enumerate) {
      UINT count = 0;
      if (XR_SUCCEEDED(enumerate(nullptr, 0, &count, nullptr))) {
        std::vector<XrExtensionProperties> available(
            count, {XR_TYPE_EXTENSION_PROPERTIES});
        if (XR_SUCCEEDED(enumerate(nullptr, count, &count, available.data())))
        {
          auto supports=[&](const char* name){
            return std::any_of(available.begin(),available.end(),[&](const auto &e){return !strcmp(e.extensionName,name);});
          };
          if(supports(extensions[1])){
            reportsHandSource=supports(extensions[2]);
            ci.enabledExtensionCount=reportsHandSource?3:2;
          }
        }
      }
    }
    const XrResult created = create(&ci, &instance);
    if (created == XR_ERROR_RUNTIME_UNAVAILABLE) {
      if (!retryAt)
        note("OpenXR runtime unavailable (-51). Waiting for the 32-bit PC runtime.");
      retryAt = GetTickCount64() + 2000;
      return false;
    }
    retryAt = 0;
    TRY(created);
    TRY(get(instance, "xrCreateActionSpace",
            (PFN_xrVoidFunction *)&xrCreateActionSpace));
    TRY(get(instance,"xrGetActionStateFloat",(PFN_xrVoidFunction*)&scalarState));
    get(instance,"xrApplyHapticFeedback",(PFN_xrVoidFunction*)&pulseHand);
    TRY(get(instance, "xrLocateSpace", (PFN_xrVoidFunction *)&locateGrip));
    if (ci.enabledExtensionCount >= 2) {
      get(instance, "xrCreateHandTrackerEXT",
          (PFN_xrVoidFunction *)&createTracker);
      get(instance, "xrLocateHandJointsEXT",
          (PFN_xrVoidFunction *)&locateJoints);
    }
    TRY(get(instance, "xrDestroyInstance",
            (PFN_xrVoidFunction *)&destroyInstance));
#define RESOLVE(n) TRY(get(instance, "xr" #n, (PFN_xrVoidFunction *)&xr##n));
    XR_FUNCTIONS(RESOLVE)
    XrInstanceProperties props{XR_TYPE_INSTANCE_PROPERTIES};
    TRY(xrGetInstanceProperties(instance, &props));
    note("OpenXR runtime %s", props.runtimeName);
  }
  XrSystemGetInfo si{XR_TYPE_SYSTEM_GET_INFO};
  si.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
  XrSystemId system;
  auto systemResult = xrGetSystem(instance, &si, &system);
  if (systemResult == XR_ERROR_FORM_FACTOR_UNAVAILABLE) {
    if (!retryAt)
      note("Waiting for the headset to become available");
    retryAt = GetTickCount64() + 2000;
    return false;
  }
  retryAt = 0;
  TRY(systemResult);
  XrGraphicsRequirementsD3D11KHR req{XR_TYPE_GRAPHICS_REQUIREMENTS_D3D11_KHR};
  TRY(xrGetD3D11GraphicsRequirementsKHR(instance, system, &req));
  ComPtr<IDXGIFactory1> factory;
  if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))
    return false;
  ComPtr<IDXGIAdapter1> adapter;
  for (UINT i = 0;
       SUCCEEDED(factory->EnumAdapters1(i, adapter.ReleaseAndGetAddressOf()));
       i++) {
    DXGI_ADAPTER_DESC1 desc{};
    adapter->GetDesc1(&desc);
    if (!memcmp(&desc.AdapterLuid, &req.adapterLuid, sizeof(LUID)))
      break;
    adapter.Reset();
  }
  if (!adapter || FAILED(D3D11CreateDevice(
                      adapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr,
                      D3D11_CREATE_DEVICE_BGRA_SUPPORT, &req.minFeatureLevel, 1,
                      D3D11_SDK_VERSION, &gpu, nullptr, &ctx))) {
    note("XR graphics adapter unavailable");
    return false;
  }
  XrGraphicsBindingD3D11KHR bind{XR_TYPE_GRAPHICS_BINDING_D3D11_KHR};
  bind.device = gpu.Get();
  XrSessionCreateInfo sc{XR_TYPE_SESSION_CREATE_INFO};
  sc.next = &bind;
  sc.systemId = system;
  TRY(xrCreateSession(instance, &sc, &session));
  XrReferenceSpaceCreateInfo rc{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
  rc.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
  rc.poseInReferenceSpace.orientation.w = 1;
  TRY(xrCreateReferenceSpace(session, &rc, &space));
  rc.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_VIEW;
  TRY(xrCreateReferenceSpace(session, &rc, &viewSpace));
  rc.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_STAGE;
  if(XR_FAILED(xrCreateReferenceSpace(session,&rc,&floorSpace)))floorSpace=XR_NULL_HANDLE;
  UINT count = 0;
  TRY(xrEnumerateSwapchainFormats(session, 0, &count, nullptr));
  std::vector<int64_t> formats(count);
  TRY(xrEnumerateSwapchainFormats(session, count, &count, formats.data()));
  for (auto f : {DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, DXGI_FORMAT_B8G8R8A8_UNORM,
                 DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, DXGI_FORMAT_R8G8B8A8_UNORM})
    if (std::find(formats.begin(), formats.end(), f) != formats.end()) {
      format = f;
      break;
    }
  if (!format) {
    note("runtime lacks compatible four-channel swapchain");
    return false;
  }
  XrViewConfigurationView cfg[2] = {{XR_TYPE_VIEW_CONFIGURATION_VIEW},
                                    {XR_TYPE_VIEW_CONFIGURATION_VIEW}};
  TRY(xrEnumerateViewConfigurationViews(
      instance, system, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 2, &count,
      cfg));
  if (count != 2)
    return false;
  for(int i=0;i<2;i++){
    outputWidth[i]=std::min(cfg[i].recommendedImageRectWidth,cfg[i].maxImageRectWidth);
    outputHeight[i]=std::min(cfg[i].recommendedImageRectHeight,cfg[i].maxImageRectHeight);
  }
  int percent=std::clamp(int(GetPrivateProfileIntW(L"Display",L"ScenePercent",55,L".\\AC2 VR\\camera.ini")),35,100);
  width=std::max(w/2,((std::max(outputWidth[0],outputWidth[1])*percent/100+7)/8)*8);
  height=std::max(h,((std::max(outputHeight[0],outputHeight[1])*percent/100+7)/8)*8);
  eyeSourceWidth=width;eyeSourceHeight=height;
  for (int i = 0; i < 2; i++) {
    XrSwapchainCreateInfo cc{XR_TYPE_SWAPCHAIN_CREATE_INFO};
    cc.format = format;
    cc.width = outputWidth[i];
    cc.height = outputHeight[i];
    cc.sampleCount = cc.faceCount = cc.arraySize = cc.mipCount = 1;
    cc.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT |
                    XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;
    TRY(xrCreateSwapchain(session, &cc, &chains[i]));
    TRY(xrEnumerateSwapchainImages(chains[i], 0, &count, nullptr));
    images[i].assign(count, {XR_TYPE_SWAPCHAIN_IMAGE_D3D11_KHR});
    TRY(xrEnumerateSwapchainImages(
        chains[i], count, &count,
        (XrSwapchainImageBaseHeader *)images[i].data()));
  }
  displayReady=prepareDisplay();
  note("per-eye display detail=%d runtime recommendation=%ux%u",displayReady,cfg[0].recommendedImageRectWidth,cfg[0].recommendedImageRectHeight);
  if (!setupNavigation())
    note("navigation unavailable");
  if (createTracker && locateJoints)
    for (int i = 0; i < 2; i++) {
      XrHandTrackerCreateInfoEXT info{XR_TYPE_HAND_TRACKER_CREATE_INFO_EXT};
      info.hand = i == 0 ? XR_HAND_LEFT_EXT : XR_HAND_RIGHT_EXT;
      info.handJointSet = XR_HAND_JOINT_SET_DEFAULT_EXT;
      if (XR_FAILED(createTracker(session, &info, &trackers[i])))
        trackers[i] = XR_NULL_HANDLE;
    }
  note("XR source %ux%u per eye, submitted L %ux%u R %ux%u",width,height,outputWidth[0],outputHeight[0],outputWidth[1],outputHeight[1]);
  return true;
}
bool beginXR() {
  std::lock_guard<std::mutex> lock(lifecycle);
  if (!instance)
    return false;
  XrEventDataBuffer event{XR_TYPE_EVENT_DATA_BUFFER};
  while (xrPollEvent(instance, &event) == XR_SUCCESS) {
    if (event.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
      auto s = ((XrEventDataSessionStateChanged *)&event)->state;
      if (s == XR_SESSION_STATE_READY) {
        XrSessionBeginInfo b{XR_TYPE_SESSION_BEGIN_INFO};
        b.primaryViewConfigurationType =
            XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
        running = check(xrBeginSession(session, &b), "xrBeginSession");
      }
      if (s == XR_SESSION_STATE_STOPPING) {
        xrEndSession(session);
        running = false;
      }
      if (s == XR_SESSION_STATE_LOSS_PENDING || s == XR_SESSION_STATE_EXITING)
        running = false;
    }
    event = {XR_TYPE_EVENT_DATA_BUFFER};
  }
  if (!running) {
    clearGameButtons();setMovement({});
    return false;
  }
  updateNavigation();
  XrFrameWaitInfo wi{XR_TYPE_FRAME_WAIT_INFO};
  TRY(xrWaitFrame(session, &wi, &frame));
  XrFrameBeginInfo bi{XR_TYPE_FRAME_BEGIN_INFO};
  TRY(xrBeginFrame(session, &bi));
  begun = true;
  valid = false;
  if (!frame.shouldRender)
    return false;
  XrViewLocateInfo li{XR_TYPE_VIEW_LOCATE_INFO};
  li.displayTime = frame.predictedDisplayTime;
  li.space = space;
  li.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
  XrViewState state{XR_TYPE_VIEW_STATE};
  UINT n = 0;
  TRY(xrLocateViews(session, &li, &state, 2, &n, eyes));
  valid = n == 2 && (state.viewStateFlags & 3) == 3;
  static DWORD lastHandLog = 0;
  bool record = simulationSession && GetTickCount() - lastHandLog > 3000;
  for (int i = 0; i < 2; i++) {
    auto &h = hands[i];
    h.grip = {XR_TYPE_SPACE_LOCATION};
    if (grips[i] && XR_FAILED(locateGrip(grips[i], space,
                                         frame.predictedDisplayTime, &h.grip)))
      h.grip.locationFlags = 0;
    h.jointsActive = h.opticalJoints = false;
    if (trackers[i]) {
      XrHandJointsLocateInfoEXT info{XR_TYPE_HAND_JOINTS_LOCATE_INFO_EXT};
      info.baseSpace = space;
      info.time = frame.predictedDisplayTime;
      XrHandJointLocationsEXT locations{XR_TYPE_HAND_JOINT_LOCATIONS_EXT};
      XrHandTrackingDataSourceStateEXT source{XR_TYPE_HAND_TRACKING_DATA_SOURCE_STATE_EXT};
      if(reportsHandSource)locations.next=&source;
      locations.jointCount = XR_HAND_JOINT_COUNT_EXT;
      locations.jointLocations = h.joints;
      h.jointsActive =
          XR_SUCCEEDED(locateJoints(trackers[i], &info, &locations)) &&
          locations.isActive;
      h.opticalJoints=h.jointsActive && source.isActive &&
          source.dataSource==XR_HAND_TRACKING_DATA_SOURCE_UNOBSTRUCTED_EXT;
    }
    if (record)
      note("hand=%d gripValid=%d pos=%.3f %.3f %.3f jointsActive=%d", i,
           (h.grip.locationFlags & 3) == 3, h.grip.pose.position.x,
           h.grip.pose.position.y, h.grip.pose.position.z, h.jointsActive);
  }
  if (record)
    lastHandLog = GetTickCount();
  if (valid && !recentered) {
    const auto &q = eyes[0].pose.orientation;
    originYaw = atan2f(2.f * (q.w * q.y + q.x * q.z),
                       1.f - 2.f * (q.x * q.x + q.y * q.y));
    origin = {(eyes[0].pose.position.x + eyes[1].pose.position.x) * .5f,
              (eyes[0].pose.position.y + eyes[1].pose.position.y) * .5f,
              (eyes[0].pose.position.z + eyes[1].pose.position.z) * .5f};
    recentered = true;
  }
  floorEyeHeight=0;
  if(valid && floorSpace && codexOpen()){
    XrSpaceLocation head{XR_TYPE_SPACE_LOCATION};
    if(XR_SUCCEEDED(locateGrip(viewSpace,floorSpace,frame.predictedDisplayTime,&head)) &&
       (head.locationFlags&XR_SPACE_LOCATION_POSITION_VALID_BIT))floorEyeHeight=head.pose.position.y;
  }
  if(valid)applyCameraTurn(); // Use this frame's predicted headset pose.
  return valid;
}
static ComPtr<IDirect3DTexture9> shared9;
static ComPtr<ID3D11Texture2D> shared11;
static ComPtr<IDirect3DQuery9> fence9;
static ComPtr<ID3D11Query> fence11;
static bool triedShare, pending11;
void releaseCapture() {
  packed.Reset();
  cpu.Reset();
  shared9.Reset();
  shared11.Reset();
  fence9.Reset();
  fence11.Reset();
  triedShare = pending11 = false;
}
static void tryShare(IDirect3DDevice9 *dev) {
  triedShare = true;
  if (format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB ||
      format == DXGI_FORMAT_R8G8B8A8_UNORM)
    return;
  HANDLE handle = nullptr;
  HRESULT hr =
      dev->CreateTexture(width * 2, height, 1, D3DUSAGE_RENDERTARGET,
                         D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &shared9, &handle);
  if (SUCCEEDED(hr) && handle)
    hr = gpu->OpenSharedResource(handle, IID_PPV_ARGS(&shared11));
  else if(SUCCEEDED(hr))
    hr = E_HANDLE;
  if (SUCCEEDED(hr))
    hr = dev->CreateQuery(D3DQUERYTYPE_EVENT, &fence9);
  D3D11_QUERY_DESC q{D3D11_QUERY_EVENT, 0};
  if (SUCCEEDED(hr))
    hr = gpu->CreateQuery(&q, &fence11);
  if (SUCCEEDED(hr))
    hr = shared9->GetSurfaceLevel(0, &packed);
  if (FAILED(hr)) {
    shared11.Reset();
    shared9.Reset();
    note("transport CPU staging, shared GPU path unavailable %lx", hr);
  } else
    note("transport shared GPU texture");
}
static bool previousCopyDone() {
  if (!pending11)
    return true;
  ULONGLONG limit = GetTickCount64() + 500;
  HRESULT hr;
  do {
    hr = ctx->GetData(fence11.Get(), nullptr, 0, 0);
    if (hr == S_OK) {
      pending11 = false;
      return true;
    }
    if (FAILED(hr))
      return false;
    SwitchToThread();
  } while (GetTickCount64() < limit);
  return false;
}
static bool captureDone() {
  if (FAILED(fence9->Issue(D3DISSUE_END)))
    return false;
  ULONGLONG limit = GetTickCount64() + 500;
  HRESULT hr;
  do {
    hr = fence9->GetData(nullptr, 0, D3DGETDATA_FLUSH);
    if (hr == S_OK)
      return true;
    if (FAILED(hr))
      return false;
    SwitchToThread();
  } while (GetTickCount64() < limit);
  return false;
}
static bool transfer(IDirect3DDevice9 *dev, bool stereo) {
  ComPtr<IDirect3DSurface9> back;
  if (FAILED(dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)))
    return false;
  D3DSURFACE_DESC desc{};
  back->GetDesc(&desc);
  if (!triedShare)
    tryShare(dev);
  if (!previousCopyDone())
    return false;
  if (!packed && FAILED(dev->CreateRenderTarget(
                     width * 2, height, D3DFMT_A8R8G8B8, D3DMULTISAMPLE_NONE, 0,
                     FALSE, &packed, nullptr)))
    return false;
  if (!shared11 && !cpu &&
      FAILED(
          dev->CreateOffscreenPlainSurface(width * 2, height, D3DFMT_A8R8G8B8,
                                           D3DPOOL_SYSTEMMEM, &cpu, nullptr)))
    return false;
  RECT area{0, 0, (LONG)(stereo ? width * 2 : width), (LONG)height};
  if (FAILED(dev->StretchRect(sceneOutput?sceneOutput:back.Get(), nullptr, packed.Get(), &area,
                              D3DTEXF_LINEAR)))
    return false;
  if (stereo) {
    // A rectilinear desktop crop of the left eye, centred on its optical axis.
    const auto &fov = eyes[0].fov;
    float l = -tanf(fov.angleLeft), r = tanf(fov.angleRight);
    float u = tanf(fov.angleUp), b = -tanf(fov.angleDown);
    float aspect = float(desc.Width) / desc.Height;
    float x = std::min(std::min(l, r), std::min(u, b) * aspect);
    float y = x / aspect;
    RECT mirror{
        LONG((l - x) * width / (l + r)), LONG((u - y) * height / (u + b)),
        LONG((l + x) * width / (l + r)), LONG((u + y) * height / (u + b))};
    auto hr = dev->StretchRect(packed.Get(), &mirror, back.Get(), nullptr,
                               D3DTEXF_LINEAR);
    static HRESULT previous = E_PENDING;
    if (hr != previous) {
      note("desktop single eye mirror result=%lx crop=%ld,%ld,%ld,%ld", hr,
           mirror.left, mirror.top, mirror.right, mirror.bottom);
      previous = hr;
    }
  }
  if(!stereo && sceneOutput)dev->StretchRect(sceneOutput,nullptr,back.Get(),nullptr,D3DTEXF_LINEAR);
  D3DLOCKED_RECT bits{};
  if (shared11) {
    if (!captureDone())
      return false;
  } else if (FAILED(dev->GetRenderTargetData(packed.Get(), cpu.Get())) ||
             FAILED(cpu->LockRect(&bits, nullptr, D3DLOCK_READONLY)))
    return false;
  bool ok = true;
  for (int i = 0; i < 2 && ok; i++) {
    XrSwapchainImageAcquireInfo a{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
    UINT index;
    if (!(ok =
              check(xrAcquireSwapchainImage(chains[i], &a, &index), "acquire")))
      break;
    XrSwapchainImageWaitInfo wait{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
    wait.timeout = XR_INFINITE_DURATION;
    if (!(ok = check(xrWaitSwapchainImage(chains[i], &wait), "wait image")))
      break;
    auto target=displayReady?eyeSource.Get():images[i][index].texture;
    if (shared11) {
      UINT x = stereo ? i * width : 0;
      D3D11_BOX box{x, 0, 0, x + (displayReady?width:std::min(width,outputWidth[i])), displayReady?height:std::min(height,outputHeight[i]), 1};
      ctx->CopySubresourceRegion(target, 0, 0, 0, 0,
                                 shared11.Get(), 0, &box);
    } else {
      auto bytes = (BYTE *)bits.pBits + (stereo ? i * width * 4 : 0);
      UINT pitch = bits.Pitch;
      static std::vector<UINT> rgba;
      if (format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB ||
          format == DXGI_FORMAT_R8G8B8A8_UNORM) {
        rgba.resize(size_t(width) * height);
        for (UINT y = 0; y < height; ++y) {
          auto row = reinterpret_cast<const UINT *>(bytes + y * pitch);
          for (UINT x = 0; x < width; ++x) {
            UINT v = row[x];
            rgba[y * width + x] =
                (v & 0xff00ff00u) | ((v >> 16) & 255u) | ((v & 255u) << 16);
          }
        }
        bytes = reinterpret_cast<BYTE *>(rgba.data());
        pitch = width * 4;
      }
      D3D11_BOX upload{0,0,0,displayReady?width:std::min(width,outputWidth[i]),displayReady?height:std::min(height,outputHeight[i]),1};
      ctx->UpdateSubresource(target, 0, &upload, bytes, pitch,
                             0);
    }
    if(displayReady)drawDisplay(i,index,!stereo);
    XrSwapchainImageReleaseInfo rel{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
    ok = check(xrReleaseSwapchainImage(chains[i], &rel), "release");
  }
  if (shared11) {
    ctx->End(fence11.Get());
    ctx->Flush();
    pending11 = true;
  } else
    cpu->UnlockRect();
  return ok;
}
void finishXR(IDirect3DDevice9 *dev, unsigned draws) {
  std::lock_guard<std::mutex> lock(lifecycle);
  if (!begun)
    return;
  XrCompositionLayerProjectionView pv[2] = {
      {XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW},
      {XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}};
  for (int i = 0; i < 2; i++) {
    pv[i].pose = eyes[i].pose;
    pv[i].fov = eyes[i].fov;
    pv[i].subImage.swapchain = chains[i];
    pv[i].subImage.imageRect.extent = {int(displayReady?outputWidth[i]:std::min(width,outputWidth[i])),int(displayReady?outputHeight[i]:std::min(height,outputHeight[i]))};
  }
  XrCompositionLayerProjection layer{XR_TYPE_COMPOSITION_LAYER_PROJECTION};
  layer.space = space;
  layer.viewCount = 2;
  layer.views = pv;
  const XrCompositionLayerBaseHeader *header =
      (XrCompositionLayerBaseHeader *)&layer;
  XrCompositionLayerQuad menu{XR_TYPE_COMPOSITION_LAYER_QUAD};
  if (!draws && !displayReady) {
    menu.space = viewSpace;
    menu.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
    menu.subImage = pv[0].subImage;
    menu.pose.orientation.w = 1;
    menu.pose.position.z = -1.35f;
    menu.size = {2.1f, 2.1f * 9.f / 16.f};
    header = reinterpret_cast<const XrCompositionLayerBaseHeader *>(&menu);
  }
  XrFrameEndInfo end{XR_TYPE_FRAME_END_INFO};
  end.displayTime = frame.predictedDisplayTime;
  end.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
  if (valid && transfer(dev, draws > 0)) {
    end.layerCount = 1;
    end.layers = &header;
  }
  auto result = xrEndFrame(session, &end);
  if(draws && valid && end.layerCount && XR_SUCCEEDED(result)){
    static bool reported=false;
    if(!reported && chains[0]!=chains[1]){
      const auto &a=eyes[0].pose.position,&b=eyes[1].pose.position;
      float dx=a.x-b.x,dy=a.y-b.y,dz=a.z-b.z;
      note("OpenXR projection views=2 independentSwapchains=1 eyeDistanceMM=%.2f draws=%u",1000.f*sqrtf(dx*dx+dy*dy+dz*dz),draws);
      reported=true;
    }
  }
  static DWORD last = 0;
  static unsigned count = 0;
  // Count consecutive valid gameplay submissions only. Discard menu transitions.
  static double intervals[180]{};
  static unsigned used=0;
  static LARGE_INTEGER previous{},freq{};
  static const bool benchmark=simulationSession || GetPrivateProfileIntW(
      L"Display",L"Benchmark",0,L".\\AC2 VR\\camera.ini");
  if(benchmark && draws && end.layerCount && XR_SUCCEEDED(result) && valid){
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    if(!freq.QuadPart)QueryPerformanceFrequency(&freq);
    if(previous.QuadPart){
      intervals[used++]=1000.*(now.QuadPart-previous.QuadPart)/freq.QuadPart;
      if(used==180){
        std::sort(intervals,intervals+used);
        note("cadence n=180 medianMs=%.2f p95Ms=%.2f maxMs=%.2f periodMs=%.2f",
          (intervals[89]+intervals[90])*.5,intervals[170],intervals[179],
          frame.predictedDisplayPeriod/1e6);
        used=0;
      }
    }
    previous=now;
  }else {previous.QuadPart=0;used=0;}
  static bool liveStereoLogged=false;
  ++count;
  if (GetTickCount() - last >= 2000 && (simulationSession || !liveStereoLogged)) {
    if(draws && end.layerCount && XR_SUCCEEDED(result))liveStereoLogged=true;
    double hz = last ? 1000.0 * count / (GetTickCount() - last) : 0;
    note("frame result=%d layers=%u binocularDraws=%u xrFPS=%.1f "
         "shouldRender=%u validEyes=%d",
         result, end.layerCount, draws, hz, frame.shouldRender, int(valid));
    last = GetTickCount();
    count = 0;
  }
  begun = valid = false;
}
void closeXR() {
  std::lock_guard<std::mutex> lock(lifecycle);
  bladeFrame(false,0);clearGameButtons();setMovement({});
  if (instance && destroyInstance) {
    if (begun) {
      XrFrameEndInfo end{XR_TYPE_FRAME_END_INFO};
      end.displayTime = frame.predictedDisplayTime;
      end.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
      xrEndFrame(session, &end);
    }
    note("OpenXR instance shutdown result=%d", destroyInstance(instance));
    instance = XR_NULL_HANDLE;
    begun = running = valid = false;
  }
}
