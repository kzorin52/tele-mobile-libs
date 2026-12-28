// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "base/platform/base_platform_file_utilities.h"

#include "base/platform/ios/base_utilities_ios.h"

#include <QtCore/QFile>

#include <stdio.h>
#include <unistd.h>

namespace base::Platform {

using namespace ::Platform;

void ShowInFolder(const QString &filepath) {
}

void RemoveQuarantine(const QString &path) {
}

QString BundledResourcesPath() {
	@autoreleasepool {

	return NS2QString([[NSBundle mainBundle] resourcePath]);

	}
}

QString FileNameFromUserString(QString name) {
	return name;
}

bool DeleteDirectory(QString path) {
	if (path.endsWith('/')) {
		path.chop(1);
	}

	@autoreleasepool {

	return [[NSFileManager defaultManager]
		removeItemAtPath:Q2NSString(path)
		error:nil];

	}
}

QString CurrentExecutablePath(int argc, char *argv[]) {
	@autoreleasepool {

	return NS2QString([[NSBundle mainBundle] bundlePath]);

	}
}

bool RenameWithOverwrite(const QString &from, const QString &to) {
	const auto fromPath = QFile::encodeName(from);
	const auto toPath = QFile::encodeName(to);
	return (rename(fromPath.constData(), toPath.constData()) == 0);
}

void FlushFileData(QFile &file) {
	file.flush();
	if (const auto descriptor = file.handle(); descriptor >= 0) {
		fsync(descriptor);
	}
}

} // namespace base::Platform
