// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "webrtc/webrtc_create_adm.h"

#ifdef DESKTOP_APP_MOBILE
#include "webrtc/webrtc_device_common.h"
#include "webrtc/platform/webrtc_platform_call_audio.h"
#else // DESKTOP_APP_MOBILE
#include "webrtc/details/webrtc_openal_adm.h"
#endif // DESKTOP_APP_MOBILE

#include <api/make_ref_counted.h>
#include <modules/audio_device/include/audio_device_factory.h>

#ifdef DESKTOP_APP_MOBILE
#undef WEBRTC_LINUX
#undef WEBRTC_MAC
#endif // DESKTOP_APP_MOBILE

#ifdef WEBRTC_WIN
#include "webrtc/platform/win/webrtc_loopback_adm_win.h"
#elif defined WEBRTC_LINUX // WEBRTC_WIN
#include "webrtc/platform/linux/webrtc_loopback_adm_linux.h"
#elif defined WEBRTC_MAC // WEBRTC_LINUX
#include "webrtc/platform/mac/webrtc_loopback_adm_mac.h"
#endif // WEBRTC_WIN || WEBRTC_LINUX || WEBRTC_MAC

namespace Webrtc {

AudioDeviceModulePtr CreateAudioDeviceModule(
		webrtc::TaskQueueFactory *factory,
		Fn<void(Fn<void(DeviceResolvedId)>)> saveSetDeviceIdCallback,
		bool recording) {
#ifdef DESKTOP_APP_MOBILE
	saveSetDeviceIdCallback([](DeviceResolvedId) {});
	auto result = Platform::CreateCallAudioDeviceModule(recording);
	return (result && result->Init() == 0) ? result : nullptr;
#else // DESKTOP_APP_MOBILE
	auto result = webrtc::make_ref_counted<details::AudioDeviceOpenAL>(
		factory);
	if (!result || result->Init() != 0) {
		return nullptr;
	}
	saveSetDeviceIdCallback(result->setDeviceIdCallback());
	return result;
#endif // DESKTOP_APP_MOBILE
}

auto AudioDeviceModuleCreator(
	Fn<void(Fn<void(DeviceResolvedId)>)> saveSetDeviceIdCallback,
	bool recording)
-> std::function<AudioDeviceModulePtr(webrtc::TaskQueueFactory*)> {
	return [=](webrtc::TaskQueueFactory *factory) {
		return CreateAudioDeviceModule(
			factory,
			saveSetDeviceIdCallback,
			recording);
	};
}

AudioDeviceModulePtr CreateLoopbackAudioDeviceModule(
		webrtc::TaskQueueFactory* factory) {
#ifdef WEBRTC_WIN
	auto result = webrtc::make_ref_counted<details::AudioDeviceLoopbackWin>(
		factory);
	if (result->Init() == 0) {
		return result;
	}
#elif defined WEBRTC_LINUX // WEBRTC_WIN
	auto result = webrtc::make_ref_counted<details::AudioDeviceLoopbackLinux>(
		factory);
	if (result->Init() == 0) {
		return result;
	}
#elif defined WEBRTC_MAC // WEBRTC_LINUX
	auto result = webrtc::make_ref_counted<details::AudioDeviceLoopbackMac>(
		factory);
	if (result->Init() == 0) {
		return result;
	}
#endif // WEBRTC_WIN || WEBRTC_LINUX || WEBRTC_MAC
	return nullptr;
}

auto LoopbackAudioDeviceModuleCreator()
-> std::function<AudioDeviceModulePtr(webrtc::TaskQueueFactory*)> {
#ifdef DESKTOP_APP_MOBILE
	return nullptr;
#else // DESKTOP_APP_MOBILE
	return CreateLoopbackAudioDeviceModule;
#endif // DESKTOP_APP_MOBILE
}

bool LoopbackAudioCaptureSupported() {
#ifdef WEBRTC_WIN
	return true;
#elif defined WEBRTC_LINUX // WEBRTC_WIN
	return details::AudioDeviceLoopbackLinux::IsSupported();
#elif defined WEBRTC_MAC // WEBRTC_LINUX
	return details::AudioDeviceLoopbackMac::IsSupported();
#else // WEBRTC_WIN || WEBRTC_LINUX || WEBRTC_MAC
	return false;
#endif // WEBRTC_WIN || WEBRTC_LINUX || WEBRTC_MAC
}

} // namespace Webrtc
