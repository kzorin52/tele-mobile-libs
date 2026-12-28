// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "webview/platform/ios/webview_ios.h"

#import <UIKit/UIKit.h>
#import <WebKit/WebKit.h>

@interface WebviewTouchObserver
	: UIGestureRecognizer<UIGestureRecognizerDelegate> {
}

- (id) initWithHandler:(Fn<void()>)handler;

@end // @interface WebviewTouchObserver

@implementation WebviewTouchObserver {
	Fn<void()> _handler;
}

- (id) initWithHandler:(Fn<void()>)handler {
	if (self = [super initWithTarget:nil action:nil]) {
		_handler = std::move(handler);
		self.delegate = self;
		self.cancelsTouchesInView = NO;
		self.delaysTouchesBegan = NO;
		self.delaysTouchesEnded = NO;
	}
	return self;
}

- (BOOL) gestureRecognizer:(UIGestureRecognizer *)gestureRecognizer shouldReceiveTouch:(UITouch *)touch {
	if (const auto onstack = _handler) {
		onstack();
	}
	return NO;
}

@end // @implementation WebviewTouchObserver

@interface WebviewActivityObserver : NSObject<WKScriptMessageHandler> {
}

- (id) initWithHandler:(std::function<void()>)handler;

@end // @interface WebviewActivityObserver

@implementation WebviewActivityObserver {
	std::function<void()> _handler;
}

- (id) initWithHandler:(std::function<void()>)handler {
	if (self = [super init]) {
		_handler = std::move(handler);
	}
	return self;
}

- (void) userContentController:(WKUserContentController *)userContentController didReceiveScriptMessage:(WKScriptMessage *)message {
	_handler();
}

@end // @implementation WebviewActivityObserver

namespace Webview {

void PrepareConfiguration(WKWebViewConfiguration *configuration) {
	configuration.allowsInlineMediaPlayback = YES;
	configuration.allowsPictureInPictureMediaPlayback = NO;
	configuration.dataDetectorTypes = WKDataDetectorTypeNone;
}

void PrepareView(WKWebView *view) {
	view.scrollView.contentInsetAdjustmentBehavior
		= UIScrollViewContentInsetAdjustmentNever;
	view.allowsLinkPreview = NO;
}

NSArray<nw_proxy_config_t> *ProxyConfigurations(const ProxySettings &proxy) {
	if (proxy.type == ProxyType::None) {
		return @[];
	}
	const auto port = std::to_string(proxy.port);
	const auto endpoint = nw_endpoint_create_host(
		proxy.host.c_str(),
		port.c_str());
	const auto config = (proxy.type == ProxyType::Socks5)
		? nw_proxy_config_create_socksv5(endpoint)
		: nw_proxy_config_create_http_connect(endpoint, nil);
	if (!proxy.user.empty() || !proxy.password.empty()) {
		nw_proxy_config_set_username_and_password(
			config,
			proxy.user.c_str(),
			proxy.password.c_str());
	}
	NSArray<nw_proxy_config_t> *result = @[config];
	nw_release(config);
	nw_release(endpoint);
	return result;
}

void SetTransparentBackground(WKWebView *view) {
	view.opaque = NO;
	view.backgroundColor = [UIColor clearColor];
	view.scrollView.backgroundColor = [UIColor clearColor];
	view.underPageBackgroundColor = [UIColor clearColor];
}

void WatchInteraction(WKWebView *view, Fn<void()> handler) {
	for (UIGestureRecognizer *recognizer in view.gestureRecognizers) {
		if ([recognizer isKindOfClass:[WebviewTouchObserver class]]) {
			[view removeGestureRecognizer:recognizer];
			break;
		}
	}
	if (handler) {
		const auto observer = [[WebviewTouchObserver alloc]
			initWithHandler:std::move(handler)];
		[view addGestureRecognizer:observer];
		[observer release];
	}
}

void WatchActivity(
		WKUserContentController *manager,
		std::function<void()> handler) {
	if (!handler) {
		return;
	}
	WKContentWorld *world = [WKContentWorld worldWithName:@"activity"];
	const auto observer = [[WebviewActivityObserver alloc]
		initWithHandler:std::move(handler)];
	[manager
		addScriptMessageHandler:observer
		contentWorld:world
		name:@"activity"];
	[observer release];
	const auto script = [[WKUserScript alloc]
		initWithSource:@R"((function() {
	let last = 0;
	const report = (e) => {
		const now = Date.now();
		if (e.isTrusted && now - last >= 1000) {
			last = now;
			window.webkit.messageHandlers.activity.postMessage(0);
		}
	};
	for (const type of ['touchmove', 'touchend', 'keydown']) {
		window.addEventListener(type, report, {
			capture: true,
			passive: true
		});
	}
})();)"
		injectionTime:WKUserScriptInjectionTimeAtDocumentStart
		forMainFrameOnly:NO
		inContentWorld:world];
	[manager addUserScript:script];
	[script release];
}

} // namespace Webview
