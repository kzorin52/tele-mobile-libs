// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "webview/webview_interface.h"

#import <Foundation/Foundation.h>
#import <Network/Network.h>
#import <Network/NSURLSession+Network.h>

@class WKUserContentController;
@class WKWebView;
@class WKWebViewConfiguration;

namespace Webview {

void PrepareConfiguration(WKWebViewConfiguration *configuration);
void PrepareView(WKWebView *view);
[[nodiscard]] NSArray<nw_proxy_config_t> *ProxyConfigurations(
	const ProxySettings &proxy);
void SetTransparentBackground(WKWebView *view);
void WatchInteraction(WKWebView *view, Fn<void()> handler);
void WatchActivity(
	WKUserContentController *manager,
	std::function<void()> handler);

} // namespace Webview
