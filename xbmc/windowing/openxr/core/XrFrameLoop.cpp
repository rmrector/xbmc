/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/core/XrFrameLoop.h"

#include "utils/TimeUtils.h"

using namespace KODI::WINDOWING::OPENXR;

XrResult CXrFrameLoop::RunFrame(IXrApi& api,
                                XrSession session,
                                XrEnvironmentBlendMode blendMode,
                                const LayerBuilder& buildLayers)
{
  XrFrameWaitInfo waitInfo = XrStruct<XrFrameWaitInfo>(XR_TYPE_FRAME_WAIT_INFO);
  XrFrameState frameState = XrStruct<XrFrameState>(XR_TYPE_FRAME_STATE);
  XrResult result = api.WaitFrame(session, &waitInfo, &frameState);
  if (XR_FAILED(result))
    return result;

  m_timing.hostTimeAtWait = CurrentHostCounter();
  m_timing.predictedDisplayTime = frameState.predictedDisplayTime;
  m_timing.predictedDisplayPeriod = frameState.predictedDisplayPeriod;

  XrFrameBeginInfo beginInfo = XrStruct<XrFrameBeginInfo>(XR_TYPE_FRAME_BEGIN_INFO);
  result = api.BeginFrame(session, &beginInfo);
  if (XR_FAILED(result))
    return result;

  std::vector<const XrCompositionLayerBaseHeader*> layers;
  if (frameState.shouldRender && buildLayers)
    buildLayers(frameState, layers);

  XrFrameEndInfo endInfo = XrStruct<XrFrameEndInfo>(XR_TYPE_FRAME_END_INFO);
  endInfo.displayTime = frameState.predictedDisplayTime;
  endInfo.environmentBlendMode = blendMode;
  endInfo.layerCount = static_cast<uint32_t>(layers.size());
  endInfo.layers = layers.data();
  return api.EndFrame(session, &endInfo);
}
