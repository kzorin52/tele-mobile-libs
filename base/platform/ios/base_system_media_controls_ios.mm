// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "base/platform/base_platform_system_media_controls.h"

#include "base/integration.h"
#include "base/platform/ios/base_utilities_ios.h"

#include <MediaPlayer/MediaPlayer.h>

namespace base::Platform {
namespace {

using namespace ::Platform;

constexpr auto kSkipSeconds = 15;

using Command = SystemMediaControls::Command;
using Handler = MPRemoteCommandHandlerStatus(^)(MPRemoteCommandEvent*);

struct Subscription {
	MPRemoteCommand *command = nil;
	id target = nil;
};

} // namespace

struct SystemMediaControls::Private {
	Private();
	~Private();

	void subscribe();
	void unsubscribe();
	void subscribe(MPRemoteCommand *command, Handler handler);
	void subscribe(MPRemoteCommand *command, Command request);
	void applyEnabled();
	void applyRate();

	[[nodiscard]] float64 duration() const;

	NSMutableDictionary * const info;
	std::vector<Subscription> subscriptions;
	rpl::event_stream<Command> commandRequests;
	rpl::event_stream<float64> seekRequests;
	rpl::event_stream<> updatePositionRequests;
	float64 playbackRate = 1.;
	PlaybackStatus status = PlaybackStatus::Stopped;
	bool enabled = false;
	bool nextEnabled = false;
	bool previousEnabled = false;
	bool playPauseEnabled = false;
	bool stopEnabled = false;
	bool seekEnabled = false;
};

SystemMediaControls::Private::Private()
: info([[NSMutableDictionary alloc] init]) {
	applyEnabled();
}

SystemMediaControls::Private::~Private() {
	unsubscribe();
	[info release];
}

void SystemMediaControls::Private::subscribe(
		MPRemoteCommand *command,
		Handler handler) {
	subscriptions.push_back({
		.command = command,
		.target = [[command addTargetWithHandler:handler] retain],
	});
}

void SystemMediaControls::Private::subscribe(
		MPRemoteCommand *command,
		Command request) {
	subscribe(command, ^(MPRemoteCommandEvent *) {
		Integration::Instance().enterFromEventLoop([&] {
			commandRequests.fire_copy(request);
		});
		return MPRemoteCommandHandlerStatusSuccess;
	});
}

void SystemMediaControls::Private::subscribe() {
	MPRemoteCommandCenter *center = [MPRemoteCommandCenter
		sharedCommandCenter];
	center.skipForwardCommand.preferredIntervals = @[ @(kSkipSeconds) ];
	center.skipBackwardCommand.preferredIntervals = @[ @(kSkipSeconds) ];

	subscribe(center.pauseCommand, Command::Pause);
	subscribe(center.playCommand, Command::Play);
	subscribe(center.stopCommand, Command::Stop);
	subscribe(center.togglePlayPauseCommand, Command::PlayPause);
	subscribe(center.nextTrackCommand, Command::Next);
	subscribe(center.previousTrackCommand, Command::Previous);
	subscribe(center.skipForwardCommand, Command::SkipForward);
	subscribe(center.skipBackwardCommand, Command::SkipBackward);
	subscribe(
		center.changePlaybackPositionCommand,
		^(MPRemoteCommandEvent *event) {
			const auto position = static_cast<
				MPChangePlaybackPositionCommandEvent*>(event).positionTime;
			Integration::Instance().enterFromEventLoop([&] {
				seekRequests.fire_copy(position);
			});
			return MPRemoteCommandHandlerStatusSuccess;
		});
}

void SystemMediaControls::Private::unsubscribe() {
	for (const auto &entry : base::take(subscriptions)) {
		[entry.command removeTarget:entry.target];
		[entry.target release];
	}
}

void SystemMediaControls::Private::applyEnabled() {
	MPRemoteCommandCenter *center = [MPRemoteCommandCenter
		sharedCommandCenter];
	const auto playPause = enabled && playPauseEnabled;
	const auto seek = enabled && seekEnabled;
	const auto skip = seek && !nextEnabled && !previousEnabled;
	center.pauseCommand.enabled = playPause;
	center.playCommand.enabled = playPause;
	center.togglePlayPauseCommand.enabled = playPause;
	center.stopCommand.enabled = enabled && stopEnabled;
	center.nextTrackCommand.enabled = enabled && nextEnabled;
	center.previousTrackCommand.enabled = enabled && previousEnabled;
	center.changePlaybackPositionCommand.enabled = seek;
	center.skipForwardCommand.enabled = skip;
	center.skipBackwardCommand.enabled = skip;
}

void SystemMediaControls::Private::applyRate() {
	const auto rate = (status == PlaybackStatus::Playing)
		? playbackRate
		: 0.;
	info[MPNowPlayingInfoPropertyPlaybackRate] = @(rate);
}

float64 SystemMediaControls::Private::duration() const {
	return [info[MPMediaItemPropertyPlaybackDuration] doubleValue];
}

SystemMediaControls::SystemMediaControls()
: _private(std::make_unique<Private>()) {
}

SystemMediaControls::~SystemMediaControls() {
	setEnabled(false);
}

bool SystemMediaControls::init() {
	clearMetadata();
	updateDisplay();
	return true;
}

void SystemMediaControls::setApplicationName(const QString &name) {
}

void SystemMediaControls::setEnabled(bool enabled) {
	if (_private->enabled == enabled) {
		return;
	}
	_private->enabled = enabled;
	if (enabled) {
		_private->subscribe();
	} else {
		_private->unsubscribe();
	}
	_private->applyEnabled();
	updateDisplay();
}

void SystemMediaControls::setIsNextEnabled(bool value) {
	_private->nextEnabled = value;
	_private->applyEnabled();
}

void SystemMediaControls::setIsPreviousEnabled(bool value) {
	_private->previousEnabled = value;
	_private->applyEnabled();
}

void SystemMediaControls::setIsPlayPauseEnabled(bool value) {
	_private->playPauseEnabled = value;
	_private->applyEnabled();
}

void SystemMediaControls::setIsStopEnabled(bool value) {
	_private->stopEnabled = value;
	_private->applyEnabled();
}

void SystemMediaControls::setIsSeekEnabled(bool value) {
	_private->seekEnabled = value;
	_private->applyEnabled();
}

void SystemMediaControls::setPlaybackStatus(PlaybackStatus status) {
	_private->status = status;
	_private->applyRate();
	updateDisplay();
}

void SystemMediaControls::setLoopStatus(LoopStatus status) {
}

void SystemMediaControls::setShuffle(bool value) {
}

void SystemMediaControls::setTitle(const QString &title) {
	_private->info[MPMediaItemPropertyTitle] = Q2NSString(title);
}

void SystemMediaControls::setArtist(const QString &artist) {
	_private->info[MPMediaItemPropertyArtist] = Q2NSString(artist);
}

void SystemMediaControls::setThumbnail(const QImage &thumbnail) {
	UIImage *image = Q2UIImage(thumbnail);
	if (!image) {
		return;
	}
	_private->info[MPMediaItemPropertyArtwork]
		= [[[MPMediaItemArtwork alloc]
			initWithBoundsSize:image.size
			requestHandler:^UIImage *(CGSize) {
				return image;
			}] autorelease];
	updateDisplay();
}

void SystemMediaControls::setDuration(int duration) {
	_private->info[MPMediaItemPropertyPlaybackDuration]
		= @(duration / 1000.);
}

void SystemMediaControls::setPosition(int position) {
	_private->info[MPNowPlayingInfoPropertyElapsedPlaybackTime]
		= @(position / 1000.);
}

void SystemMediaControls::setPlaybackRate(float64 rate) {
	_private->playbackRate = rate;
	if (_private->status == PlaybackStatus::Playing) {
		_private->applyRate();
		updateDisplay();
	}
}

void SystemMediaControls::setPlaybackRateRange(
		float64 minimum,
		float64 maximum) {
}

void SystemMediaControls::setVolume(float64 volume) {
}

void SystemMediaControls::clearThumbnail() {
	[_private->info removeObjectForKey:MPMediaItemPropertyArtwork];
	updateDisplay();
}

void SystemMediaControls::clearMetadata() {
	NSMutableDictionary *info = _private->info;
	info[MPNowPlayingInfoPropertyElapsedPlaybackTime] = @0;
	info[MPMediaItemPropertyPlaybackDuration] = @0;
	info[MPNowPlayingInfoPropertyDefaultPlaybackRate] = @1;
	info[MPMediaItemPropertyTitle] = @"";
	info[MPMediaItemPropertyArtist] = @"";
	info[MPNowPlayingInfoPropertyMediaType]
		= @(MPNowPlayingInfoMediaTypeAudio);
	_private->applyRate();
}

void SystemMediaControls::updateDisplay() {
	_private->updatePositionRequests.fire({});
	[MPNowPlayingInfoCenter defaultCenter].nowPlayingInfo
		= _private->enabled ? _private->info : nil;
}

auto SystemMediaControls::commandRequests() const
-> rpl::producer<SystemMediaControls::Command> {
	return _private->commandRequests.events();
}

rpl::producer<float64> SystemMediaControls::seekRequests() const {
	return _private->seekRequests.events(
	) | rpl::filter([=] {
		return (_private->duration() > 0.);
	}) | rpl::map([=](float64 position) {
		return position / _private->duration();
	});
}

auto SystemMediaControls::playbackRateChangeRequests() const
-> rpl::producer<float64> {
	return rpl::never<float64>();
}

rpl::producer<float64> SystemMediaControls::volumeChangeRequests() const {
	return rpl::never<float64>();
}

rpl::producer<> SystemMediaControls::updatePositionRequests() const {
	return _private->updatePositionRequests.events();
}

bool SystemMediaControls::seekingSupported() const {
	return true;
}

bool SystemMediaControls::volumeSupported() const {
	return false;
}

bool SystemMediaControls::Supported() {
	return true;
}

} // namespace base::Platform
