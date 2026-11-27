/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/core/IXrApi.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace KODI::WINDOWING::OPENXR
{

struct XrFrameTiming
{
  XrTime predictedDisplayTime{0};
  XrDuration predictedDisplayPeriod{0};
  //! Host counter when xrWaitFrame returned.
  int64_t hostTimeAtWait{0};
};

/*!
 * \brief Runs one xrWaitFrame / xrBeginFrame / xrEndFrame cycle.
 *
 * A frame that was begun is always ended, with no layers when the runtime
 * asked not to render.
 */
class CXrFrameLoop
{
public:
  //! Called only when the runtime wants rendering. Appends the layers to submit.
  using LayerBuilder = std::function<void(
      const XrFrameState& frameState, std::vector<const XrCompositionLayerBaseHeader*>& layers)>;

  XrResult RunFrame(IXrApi& api,
                    XrSession session,
                    XrEnvironmentBlendMode blendMode,
                    const LayerBuilder& buildLayers);

  //! Timing of the most recent xrWaitFrame.
  const XrFrameTiming& GetTiming() const { return m_timing; }

private:
  XrFrameTiming m_timing;
};

} // namespace KODI::WINDOWING::OPENXR
