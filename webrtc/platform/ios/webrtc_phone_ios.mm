// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "webrtc/platform/webrtc_platform_phone.h"

#include "webrtc/platform/webrtc_platform_call_audio.h"

#include <AVFoundation/AVFoundation.h>
#include <ReplayKit/ReplayKit.h>
#include <TargetConditionals.h>

namespace Webrtc::Platform {

std::vector<DeviceInfo> PhoneCameras() {
	auto result = std::vector<DeviceInfo>();
	const auto add = [&](
			AVCaptureDevicePosition position,
			const char *id,
			const QString &name) {
#if TARGET_OS_SIMULATOR
		result.push_back({
			.id = QString::fromLatin1(id),
			.name = name,
			.type = DeviceType::Camera,
		});
#else // TARGET_OS_SIMULATOR
		AVCaptureDevice *device = [AVCaptureDevice
			defaultDeviceWithDeviceType:AVCaptureDeviceTypeBuiltInWideAngleCamera
			mediaType:AVMediaTypeVideo
			position:position];
		if (device) {
			result.push_back({
				.id = QString::fromLatin1(id),
				.name = QString::fromNSString([device localizedName]),
				.type = DeviceType::Camera,
			});
		}
#endif // TARGET_OS_SIMULATOR
	};
	@autoreleasepool {
		add(AVCaptureDevicePositionFront, kPhoneFrontCameraId, u"Front Camera"_q);
		add(AVCaptureDevicePositionBack, kPhoneBackCameraId, u"Back Camera"_q);
	}
	return result;
}

bool PhoneScreenCaptureSupported() {
#if TARGET_OS_SIMULATOR
	static auto checked = false;
	if (qgetenv("TELE_SIMULATOR_SCREEN") == "once") {
		return !std::exchange(checked, true);
	}
	return true;
#endif // TARGET_OS_SIMULATOR
	return [[RPScreenRecorder sharedRecorder] isAvailable];
}

} // namespace Webrtc::Platform
