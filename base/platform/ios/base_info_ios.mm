// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "base/platform/ios/base_info_ios.h"

#include "base/platform/ios/base_utilities_ios.h"

#include <QtCore/QDate>
#include <QtCore/QJsonObject>
#include <QtCore/QOperatingSystemVersion>

#include <Metal/Metal.h>
#include <sys/utsname.h>

namespace Platform {
namespace {

struct DeviceName {
	const char *identifier = nullptr;
	const char *name = nullptr;
};

constexpr DeviceName kDeviceNames[] = {
	{ "iPhone11,2", "iPhone XS" },
	{ "iPhone11,4", "iPhone XS Max" },
	{ "iPhone11,6", "iPhone XS Max" },
	{ "iPhone11,8", "iPhone XR" },
	{ "iPhone12,1", "iPhone 11" },
	{ "iPhone12,3", "iPhone 11 Pro" },
	{ "iPhone12,5", "iPhone 11 Pro Max" },
	{ "iPhone12,8", "iPhone SE (2nd generation)" },
	{ "iPhone13,1", "iPhone 12 mini" },
	{ "iPhone13,2", "iPhone 12" },
	{ "iPhone13,3", "iPhone 12 Pro" },
	{ "iPhone13,4", "iPhone 12 Pro Max" },
	{ "iPhone14,2", "iPhone 13 Pro" },
	{ "iPhone14,3", "iPhone 13 Pro Max" },
	{ "iPhone14,4", "iPhone 13 mini" },
	{ "iPhone14,5", "iPhone 13" },
	{ "iPhone14,6", "iPhone SE (3rd generation)" },
	{ "iPhone14,7", "iPhone 14" },
	{ "iPhone14,8", "iPhone 14 Plus" },
	{ "iPhone15,2", "iPhone 14 Pro" },
	{ "iPhone15,3", "iPhone 14 Pro Max" },
	{ "iPhone15,4", "iPhone 15" },
	{ "iPhone15,5", "iPhone 15 Plus" },
	{ "iPhone16,1", "iPhone 15 Pro" },
	{ "iPhone16,2", "iPhone 15 Pro Max" },
	{ "iPhone17,1", "iPhone 16 Pro" },
	{ "iPhone17,2", "iPhone 16 Pro Max" },
	{ "iPhone17,3", "iPhone 16" },
	{ "iPhone17,4", "iPhone 16 Plus" },
	{ "iPhone17,5", "iPhone 16e" },
	{ "iPhone18,1", "iPhone 17 Pro" },
	{ "iPhone18,2", "iPhone 17 Pro Max" },
	{ "iPhone18,3", "iPhone 17" },
	{ "iPhone18,4", "iPhone Air" },
	{ "iPhone18,5", "iPhone 17e" },
};

[[nodiscard]] QByteArray DeviceIdentifier() {
	const auto simulated = qgetenv("SIMULATOR_MODEL_IDENTIFIER");
	if (!simulated.isEmpty()) {
		return simulated;
	}
	auto info = utsname();
	return (uname(&info) == 0) ? QByteArray(info.machine) : QByteArray();
}

} // namespace

QString DeviceModelPretty() {
	static const auto result = [] {
		const auto identifier = DeviceIdentifier();
		for (const auto &device : kDeviceNames) {
			if (identifier == device.identifier) {
				return QString::fromLatin1(device.name);
			}
		}
		return identifier.startsWith("iPad") ? u"iPad"_q : u"iPhone"_q;
	}();
	return result;
}

QString SystemVersionPretty() {
	const auto current = QOperatingSystemVersion::current();
	const auto patch = current.microVersion();
	return u"iOS %1.%2"_q.arg(
		current.majorVersion()
	).arg(
		current.minorVersion()
	) + ((patch > 0) ? u".%1"_q.arg(patch) : QString());
}

QString SystemCountry() {
	@autoreleasepool {

	return NS2QString([[NSLocale currentLocale]
		objectForKey:NSLocaleCountryCode]);

	}
}

QString SystemLanguage() {
	@autoreleasepool {

	NSLocale *locale = [NSLocale currentLocale];
	for (NSLocaleKey key in @[
			NSLocaleCollatorIdentifier,
			NSLocaleIdentifier,
			NSLocaleLanguageCode]) {
		if (NSString *value = [locale objectForKey:key]) {
			return NS2QString(value);
		}
	}
	return QString();

	}
}

QDate WhenSystemBecomesOutdated() {
	return QDate();
}

int AutoUpdateVersion() {
	return 1;
}

QString AutoUpdateKey() {
	return u"ios"_q;
}

bool MetalSupported() {
	static const auto result = [] {
		const auto device = MTLCreateSystemDefaultDevice();
		[device release];
		return (device != nil);
	}();
	return result;
}

void Start(QJsonObject settings) {
}

void Finish() {
}

} // namespace Platform
