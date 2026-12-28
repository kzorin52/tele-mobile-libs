// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "webrtc/platform/ios/webrtc_environment_ios.h"

namespace Webrtc::Platform {

QString EnvironmentIos::defaultId(DeviceType type) {
	return DefaultId(type);
}

QString EnvironmentIos::DefaultId(DeviceType type) {
	return (type == DeviceType::Camera) ? QString() : kDefaultDeviceId;
}

DeviceInfo EnvironmentIos::device(DeviceType type, const QString &id) {
	if (type == DeviceType::Camera || id != kDefaultDeviceId) {
		return {};
	}
	return { .id = id, .name = u"Default"_q, .type = type };
}

std::vector<DeviceInfo> EnvironmentIos::devices(DeviceType type) {
	auto result = std::vector<DeviceInfo>();
	if (auto info = device(type, DefaultId(type))) {
		result.push_back(std::move(info));
	}
	return result;
}

bool EnvironmentIos::refreshFullListOnChange(DeviceType type) {
	return false;
}

bool EnvironmentIos::desktopCaptureAllowed() const {
	return false;
}

std::optional<QString> EnvironmentIos::uniqueDesktopCaptureSource() const {
	return {};
}

void EnvironmentIos::defaultIdRequested(DeviceType type) {
}

void EnvironmentIos::devicesRequested(DeviceType type) {
}

std::unique_ptr<Environment> CreateEnvironment(
		not_null<EnvironmentDelegate*> delegate) {
	return std::make_unique<EnvironmentIos>();
}

} // namespace Webrtc::Platform
