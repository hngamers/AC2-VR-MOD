// Development excerpt from xr.cpp. Requires the surrounding AC2 VR runtime.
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
  if (!draws) {
    menu.space = viewSpace;
    menu.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
    menu.subImage = pv[0].subImage;
    menu.pose.orientation.w = 1;
    menu.pose.position.z = -1.6f;
    menu.size = {1.8f, 1.8f * height / (2.f * width)};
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
  static DWORD last = 0;
  static unsigned count = 0;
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
