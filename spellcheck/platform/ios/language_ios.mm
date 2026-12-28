// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "spellcheck/platform/ios/language_ios.h"

#include "base/platform/ios/base_utilities_ios.h"

#include <QtCore/QLocale>

#import <NaturalLanguage/NLLanguageRecognizer.h>

namespace Platform::Language {

LanguageId Recognize(QStringView text) {
	@autoreleasepool {

	const auto language = [NLLanguageRecognizer
		dominantLanguageForString:Q2NSString(text)];
	return (language && ![language isEqualToString:NLLanguageUndetermined])
		? LanguageId{ QLocale(NS2QString(language)).language() }
		: LanguageId();

	}
}

} // namespace Platform::Language
