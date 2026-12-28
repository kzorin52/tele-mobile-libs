// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

using TranslateProviderIosSwiftCallback = void(*)(
	void *context,
	const char *translatedTextUtf8);

extern "C" {

void TranslateProviderIosSwiftTranslate(
	const char *sourceTextUtf8,
	const char *targetLanguageCodeUtf8,
	void *context,
	TranslateProviderIosSwiftCallback callback);

} // extern "C"
