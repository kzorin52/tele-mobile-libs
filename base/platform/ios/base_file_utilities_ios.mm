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
namespace {

using namespace ::Platform;

[[nodiscard]] UIWindow *ActiveWindow() {
	UIWindow *result = nil;
	for (UIScene *scene in [UIApplication sharedApplication].connectedScenes) {
		if (![scene isKindOfClass:[UIWindowScene class]]) {
			continue;
		}
		UIWindow *window = ((UIWindowScene*)scene).keyWindow;
		if (!window) {
			continue;
		} else if (scene.activationState
			== UISceneActivationStateForegroundActive) {
			return window;
		}
		result = window;
	}
	return result;
}

void ShareFile(NSURL *file) {
	UIViewController *parent = ActiveWindow().rootViewController;
	while (parent.presentedViewController
		&& !parent.presentedViewController.isBeingDismissed) {
		parent = parent.presentedViewController;
	}
	if (!parent) {
		return;
	}
	UIActivityViewController *sheet = [[[UIActivityViewController alloc]
		initWithActivityItems:@[ file ]
		applicationActivities:nil] autorelease];
	UIView *view = parent.view;
	const auto bounds = view.bounds;
	sheet.popoverPresentationController.sourceView = view;
	sheet.popoverPresentationController.sourceRect = CGRectMake(
		CGRectGetMidX(bounds),
		CGRectGetMidY(bounds),
		1,
		1);
	[parent presentViewController:sheet animated:YES completion:nil];
}

} // namespace

void ShowInFolder(const QString &filepath) {
	@autoreleasepool {

	NSString *path = [Q2NSString(filepath) stringByStandardizingPath];
	NSURL *file = [NSURL fileURLWithPath:path];
	NSString *documents = [[NSSearchPathForDirectoriesInDomains(
		NSDocumentDirectory,
		NSUserDomainMask,
		YES) firstObject] stringByStandardizingPath];
	if (![path hasPrefix:[documents stringByAppendingString:@"/"]]) {
		ShareFile(file);
		return;
	}
	NSURLComponents *components = [[[NSURLComponents alloc] init] autorelease];
	components.scheme = @"shareddocuments";
	components.host = @"";
	components.path = [path stringByDeletingLastPathComponent];
	[[UIApplication sharedApplication]
		openURL:components.URL
		options:@{}
		completionHandler:^(BOOL success) {
			if (!success) {
				ShareFile(file);
			}
		}];

	}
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
