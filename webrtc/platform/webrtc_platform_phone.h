// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "webrtc/webrtc_device_common.h"

namespace Webrtc::Platform {

[[nodiscard]] std::vector<DeviceInfo> PhoneCameras();
[[nodiscard]] bool PhoneScreenCaptureSupported();

} // namespace Webrtc::Platform
