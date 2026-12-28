// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include <QtGui/QImage>
#include <UIKit/UIKit.h>

namespace Platform {

inline NSString *Q2NSString(QStringView str) {
	return [NSString
		stringWithCharacters:reinterpret_cast<const unichar*>(str.utf16())
		length:str.size()];
}

inline NSString *Q2NSString(const QString &str) {
	return Q2NSString(QStringView(str));
}

inline QString NS2QString(NSString *str) {
	return QString::fromNSString(str);
}

inline UIImage *Q2UIImage(const QImage &image) {
	CGImageRef cgImage = image.toCGImage();
	if (!cgImage) {
		return nil;
	}
	UIImage *result = [UIImage
		imageWithCGImage:cgImage
		scale:image.devicePixelRatio()
		orientation:UIImageOrientationUp];
	CGImageRelease(cgImage);
	return result;
}

} // namespace Platform
