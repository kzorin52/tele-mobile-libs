// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "webrtc/platform/mobile/webrtc_environment_mobile.h"

#include "webrtc/platform/webrtc_platform_call_audio.h"
#include "webrtc/platform/webrtc_platform_phone.h"

namespace Webrtc::Platform {
namespace {

[[nodiscard]] const std::vector<DeviceInfo> &Cameras() {
	static const auto result = PhoneCameras();
	return result;
}

} // namespace

QString EnvironmentMobile::defaultId(DeviceType type) {
	return DefaultId(type);
}

QString EnvironmentMobile::DefaultId(DeviceType type) {
	if (type != DeviceType::Camera) {
		return kDefaultDeviceId;
	}
	const auto &cameras = Cameras();
	return cameras.empty() ? QString() : cameras.front().id;
}

DeviceInfo EnvironmentMobile::device(DeviceType type, const QString &id) {
	const auto list = devices(type);
	const auto i = ranges::find(list, id, &DeviceInfo::id);
	return (i != end(list)) ? *i : DeviceInfo();
}

std::vector<DeviceInfo> EnvironmentMobile::devices(DeviceType type) {
	if (type == DeviceType::Camera) {
		return Cameras();
	}
	return { { .id = kDefaultDeviceId, .name = u"Default"_q, .type = type } };
}

bool EnvironmentMobile::refreshFullListOnChange(DeviceType type) {
	return false;
}

bool EnvironmentMobile::desktopCaptureAllowed() const {
	return PhoneScreenCaptureSupported();
}

std::optional<QString> EnvironmentMobile::uniqueDesktopCaptureSource() const {
	return QString::fromLatin1(kPhoneScreenId);
}

void EnvironmentMobile::defaultIdRequested(DeviceType type) {
}

void EnvironmentMobile::devicesRequested(DeviceType type) {
}

std::unique_ptr<Environment> CreateEnvironment(
		not_null<EnvironmentDelegate*> delegate) {
	return std::make_unique<EnvironmentMobile>();
}

} // namespace Webrtc::Platform
