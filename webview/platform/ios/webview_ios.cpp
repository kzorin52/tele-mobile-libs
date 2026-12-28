// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "webview/webview_interface.h"

#include "base/random.h"

namespace Webview {

Available Availability() {
	return {
		.error = Available::Error::NotSupported,
		.details = "Web pages don't open inside the app on iPhone.",
	};
}

bool HiddenSupported() {
	return false;
}

bool KnownVulnerable() {
	return false;
}

bool SupportsEmbedAfterCreate() {
	return false;
}

bool SeparateStorageIdSupported() {
	return false;
}

std::unique_ptr<Interface> CreateInstance(Config config) {
	return nullptr;
}

std::string GenerateStorageToken() {
	constexpr auto kSize = 16;
	auto result = std::string(kSize, ' ');
	base::RandomFill(result.data(), result.size());
	return result;
}

void ClearStorageDataByToken(const std::string &token) {
}

bool DeferTemporaryStorageRemoval(const QString &path) {
	return false;
}

void ClearStaleTemporaryStorage() {
}

} // namespace Webview
