// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "webrtc/webrtc_audio_input_tester.h"
#include "webrtc/webrtc_audio_output.h"
#include "webrtc/webrtc_create_adm.h"
#include "webrtc/webrtc_video_track.h"

namespace webrtc {

class VideoFrame {
};

template <typename VideoFrameT>
class VideoSinkInterface {
public:
	virtual ~VideoSinkInterface() = default;

};

} // namespace webrtc

namespace Webrtc {

class AudioInputTester::Impl {
};

AudioInputTester::AudioInputTester(rpl::producer<DeviceResolvedId> deviceId) {
}

AudioInputTester::~AudioInputTester() = default;

float AudioInputTester::getAndResetLevel() {
	return 0.f;
}

class AudioOutput::Impl {
};

AudioOutput::AudioOutput(
	rpl::producer<DeviceResolvedId> deviceId,
	Pull pull) {
}

AudioOutput::~AudioOutput() = default;

auto AudioDeviceModuleCreator(
	Fn<void(Fn<void(DeviceResolvedId)>)> saveSetDeviceIdCallback)
-> std::function<AudioDeviceModulePtr(webrtc::TaskQueueFactory*)> {
	return {};
}

auto LoopbackAudioDeviceModuleCreator()
-> std::function<AudioDeviceModulePtr(webrtc::TaskQueueFactory*)> {
	return {};
}

bool LoopbackAudioCaptureSupported() {
	return false;
}

class VideoTrack::Sink final : public SinkInterface {
};

VideoTrack::VideoTrack(VideoState state, bool requireARGB32)
: _sink(std::make_shared<Sink>())
, _state(state) {
}

VideoTrack::~VideoTrack() = default;

void VideoTrack::markFrameShown() {
}

QImage VideoTrack::frame(const FrameRequest &request) {
	return {};
}

FrameWithInfo VideoTrack::frameWithInfo(bool requireARGB32) const {
	return {};
}

QSize VideoTrack::frameSize() const {
	return {};
}

rpl::producer<> VideoTrack::renderNextFrame() const {
	return _state.changes() | rpl::to_empty;
}

std::shared_ptr<SinkInterface> VideoTrack::sink() {
	return _sink;
}

VideoState VideoTrack::state() const {
	return _state.current();
}

rpl::producer<VideoState> VideoTrack::stateValue() const {
	return _state.value();
}

rpl::producer<VideoState> VideoTrack::stateChanges() const {
	return _state.changes();
}

void VideoTrack::setState(VideoState state) {
	_state = state;
}

void PushFrame(
	const std::shared_ptr<SinkInterface> &sink,
	not_null<const AVFrame*> frame,
	int rotation) {
}

} // namespace Webrtc
