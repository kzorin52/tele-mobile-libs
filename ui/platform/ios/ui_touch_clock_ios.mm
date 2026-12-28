// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/platform/ui_platform_touch_clock.h"

#include <QtCore/QtGlobal>

#include <QuartzCore/QuartzCore.h>
#include <UIKit/UIKit.h>
#include <UIKit/UIGestureRecognizerSubclass.h>

#include <algorithm>
#include <cmath>

namespace {

constexpr auto kDefaultInterval = 1. / 60.;
constexpr auto kDeliveryLimit = 100.;

CFTimeInterval LastFrame = 0.;
CFTimeInterval LastInterval = kDefaultInterval;
CFTimeInterval LastLanding = 0.;
NSTimeInterval LastTouch = 0.;
auto FrameClockUsers = 0;

} // namespace

@interface TeleFrameClock : NSObject
- (void)tick:(CADisplayLink*)link;
@end // @interface TeleFrameClock

@implementation TeleFrameClock

- (void)tick:(CADisplayLink*)link {
	LastFrame = link.timestamp;
	LastInterval = link.targetTimestamp - link.timestamp;
}

@end // @implementation TeleFrameClock

@interface TeleTouchClock : UIGestureRecognizer
@end // @interface TeleTouchClock

@implementation TeleTouchClock

- (void)touchesBegan:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
	LastTouch = event.timestamp;
	LastLanding = CACurrentMediaTime();
}

- (void)touchesMoved:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
	LastTouch = event.timestamp;
}

- (void)touchesEnded:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
	LastTouch = event.timestamp;
	[self finishAfter:touches withEvent:event];
}

- (void)touchesCancelled:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
	[self finishAfter:touches withEvent:event];
}

- (void)finishAfter:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
	for (UITouch *touch in [event touchesForGestureRecognizer:self]) {
		if (![touches containsObject:touch]) {
			return;
		}
	}
	self.state = UIGestureRecognizerStateFailed;
}

- (BOOL)canPreventGestureRecognizer:(UIGestureRecognizer*)recognizer {
	return NO;
}

- (BOOL)canBePreventedByGestureRecognizer:(UIGestureRecognizer*)recognizer {
	return NO;
}

@end // @implementation TeleTouchClock

namespace Ui::Platform {
namespace {

[[nodiscard]] CADisplayLink *DisplayLink() {
	static const auto result = [] {
		const auto target = [[TeleFrameClock alloc] init];
		const auto link = [[CADisplayLink
			displayLinkWithTarget:target
			selector:@selector(tick:)] retain];
		const auto rate = float([UIScreen mainScreen].maximumFramesPerSecond);
		link.preferredFrameRateRange = CAFrameRateRangeMake(
			std::min(80.f, rate),
			rate,
			rate);
		link.paused = YES;
		[link
			addToRunLoop:[NSRunLoop mainRunLoop]
			forMode:NSRunLoopCommonModes];
		[target release];
		return link;
	}();
	return result;
}

[[nodiscard]] bool Tracked(UIWindow *window) {
	for (UIGestureRecognizer *recognizer in window.gestureRecognizers) {
		if ([recognizer isKindOfClass:[TeleTouchClock class]]) {
			return true;
		}
	}
	return false;
}

} // namespace

void StartFrameClock() {
	if (!FrameClockUsers++) {
		DisplayLink().paused = NO;
	}
}

void StopFrameClock() {
	if (!--FrameClockUsers) {
		DisplayLink().paused = YES;
	}
}

FrameTime FrameClock() {
	const auto passed = CACurrentMediaTime() - LastFrame;
	const auto frames = std::max(std::floor(passed / LastInterval), 0.);
	return {
		.now = (LastFrame + frames * LastInterval) * 1000.,
		.interval = LastInterval * 1000.,
	};
}

void TrackTouchTimes() {
	for (UIScene *scene in [UIApplication sharedApplication].connectedScenes) {
		if (![scene isKindOfClass:[UIWindowScene class]]) {
			continue;
		}
		for (UIWindow *window in static_cast<UIWindowScene*>(scene).windows) {
			if (!Tracked(window)) {
				const auto clock = [[TeleTouchClock alloc] init];
				clock.cancelsTouchesInView = NO;
				clock.delaysTouchesEnded = NO;
				[window addGestureRecognizer:clock];
				[clock release];
			}
		}
	}
}

float64 ExactTouchTime(ulong timestamp) {
	const auto exact = LastTouch * 1000.;
	const auto late = float64(timestamp) - exact;
	return (std::abs(late) < kDeliveryLimit) ? exact : float64(timestamp);
}

bool TouchLanding() {
	return (CACurrentMediaTime() - LastLanding) < (LastInterval / 2.);
}

} // namespace Ui::Platform
