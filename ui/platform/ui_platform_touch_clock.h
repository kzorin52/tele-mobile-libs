// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "base/basic_types.h"

namespace Ui::Platform {

struct FrameTime {
	float64 now = 0.;
	float64 interval = 0.;
};

#ifdef Q_OS_IOS
void StartFrameClock();
void StopFrameClock();
[[nodiscard]] FrameTime FrameClock();
void TrackTouchTimes();
[[nodiscard]] float64 ExactTouchTime(ulong timestamp);
[[nodiscard]] bool TouchLanding();
#endif // Q_OS_IOS

} // namespace Ui::Platform
