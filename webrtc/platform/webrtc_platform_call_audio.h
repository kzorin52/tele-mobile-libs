// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

namespace webrtc {
class AudioDeviceModule;
template <class T>
class scoped_refptr;
} // namespace webrtc

namespace Webrtc::Platform {

inline constexpr auto kPhoneScreenId = "phone_screen";
inline constexpr auto kPhoneFrontCameraId = "front";
inline constexpr auto kPhoneBackCameraId = "back";

[[nodiscard]] auto CreateCallAudioDeviceModule(bool recording)
	-> webrtc::scoped_refptr<webrtc::AudioDeviceModule>;
void SetCallAudioReady(bool ready);

} // namespace Webrtc::Platform
