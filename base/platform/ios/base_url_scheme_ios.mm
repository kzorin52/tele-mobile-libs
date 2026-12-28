// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "base/platform/base_platform_url_scheme.h"

#include "base/platform/ios/base_utilities_ios.h"

namespace base::Platform {

bool CheckUrlScheme(const UrlSchemeDescriptor &descriptor) {
	@autoreleasepool {

	NSString *protocol = ::Platform::Q2NSString(descriptor.protocol);
	NSArray *types = [[NSBundle mainBundle]
		objectForInfoDictionaryKey:@"CFBundleURLTypes"];
	for (NSDictionary *type in types) {
		if ([type[@"CFBundleURLSchemes"] containsObject:protocol]) {
			return true;
		}
	}
	return false;

	}
}

void RegisterUrlScheme(const UrlSchemeDescriptor &descriptor) {
}

void UnregisterUrlScheme(const UrlSchemeDescriptor &descriptor) {
}

} // namespace base::Platform
