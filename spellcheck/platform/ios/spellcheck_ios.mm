// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "spellcheck/platform/ios/spellcheck_ios.h"

namespace Platform::Spellchecker {

bool IsSystemSpellchecker() {
	return true;
}

bool CheckSpelling(const QString &wordToCheck) {
	return true;
}

bool IsWordInDictionary(const QString &wordToCheck) {
	return false;
}

void Init() {
}

std::vector<QString> ActiveLanguages() {
	return {};
}

void FillSuggestionList(
	const QString &wrongWord,
	std::vector<QString> *optionalSuggestions) {
}

void AddWord(const QString &word) {
}

void RemoveWord(const QString &word) {
}

void IgnoreWord(const QString &word) {
}

void CheckSpellingText(
	const QString &text,
	MisspelledWords *misspelledWords) {
}

void UpdateLanguages(std::vector<int> languages) {
}

} // namespace Platform::Spellchecker
