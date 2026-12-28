// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "spellcheck/platform/ios/spellcheck_ios.h"

#include "base/platform/ios/base_utilities_ios.h"

#include <mutex>

namespace Platform::Spellchecker {
namespace {

struct Dictionary {
	QString name;
	QString tag;
	QChar::Script script = QChar::Script_Common;
};

std::mutex Mutex;
std::vector<Dictionary> Active;

[[nodiscard]] UITextChecker *Checker() {
	static UITextChecker *result = [[UITextChecker alloc] init];
	return result;
}

[[nodiscard]] const std::vector<Dictionary> &Available() {
	static const auto result = [] {
		auto list = std::vector<Dictionary>();
		@autoreleasepool {
			for (NSString *language in [UITextChecker availableLanguages]) {
				const auto tag = NS2QString(language);
				const auto locale = QLocale(tag);
				const auto name = locale.name();
				if (locale.language() == QLocale::C
					|| ranges::contains(list, name, &Dictionary::name)) {
					continue;
				}
				list.push_back({
					.name = name,
					.tag = tag,
					.script = ::Spellchecker::LocaleToScriptCode(name),
				});
			}
		}
		return list;
	}();
	return result;
}

[[nodiscard]] std::vector<QString> Names(
		const std::vector<Dictionary> &list) {
	return list | ranges::views::transform(
		&Dictionary::name
	) | ranges::to_vector;
}

} // namespace

bool IsSystemSpellchecker() {
	return true;
}

bool CheckSpelling(const QString &wordToCheck) {
	@autoreleasepool {

	const auto script = ::Spellchecker::WordScript(wordToCheck);
	NSString *word = Q2NSString(wordToCheck);
	const auto range = NSMakeRange(0, word.length);
	const auto lock = std::lock_guard(Mutex);
	auto checked = false;
	for (const auto &dictionary : Active) {
		if (dictionary.script != script) {
			continue;
		}
		checked = true;
		const auto wrong = [Checker()
			rangeOfMisspelledWordInString:word
			range:range
			startingAt:0
			wrap:NO
			language:Q2NSString(dictionary.tag)];
		if (wrong.location == NSNotFound) {
			return true;
		}
	}
	return !checked;

	}
}

bool IsWordInDictionary(const QString &wordToCheck) {
	@autoreleasepool {

	return [UITextChecker hasLearnedWord:Q2NSString(wordToCheck)];

	}
}

void Init() {
}

std::vector<QString> ActiveLanguages() {
	const auto lock = std::lock_guard(Mutex);
	return Names(Active);
}

void FillSuggestionList(
		const QString &wrongWord,
		std::vector<QString> *optionalSuggestions) {
	@autoreleasepool {

	const auto script = ::Spellchecker::WordScript(wrongWord);
	NSString *word = Q2NSString(wrongWord);
	const auto range = NSMakeRange(0, word.length);
	const auto lock = std::lock_guard(Mutex);
	for (const auto &dictionary : Active) {
		if (dictionary.script != script) {
			continue;
		}
		NSArray<NSString*> *guesses = [Checker()
			guessesForWordRange:range
			inString:word
			language:Q2NSString(dictionary.tag)];
		for (NSString *guess in guesses) {
			auto suggestion = NS2QString(guess);
			if (ranges::contains(*optionalSuggestions, suggestion)) {
				continue;
			}
			optionalSuggestions->push_back(std::move(suggestion));
			if (optionalSuggestions->size() >= kMaxSuggestions) {
				return;
			}
		}
	}

	}
}

void AddWord(const QString &word) {
	@autoreleasepool {

	[UITextChecker learnWord:Q2NSString(word)];

	}
}

void RemoveWord(const QString &word) {
	@autoreleasepool {

	[UITextChecker unlearnWord:Q2NSString(word)];

	}
}

void IgnoreWord(const QString &word) {
	@autoreleasepool {

	const auto lock = std::lock_guard(Mutex);
	[Checker() ignoreWord:Q2NSString(word)];

	}
}

void CheckSpellingText(
		const QString &text,
		MisspelledWords *misspelledWords) {
	*misspelledWords = ::Spellchecker::RangesFromText(
		text,
		::Spellchecker::CheckSkipAndSpell);
}

void UpdateLanguages(std::vector<int> languages) {
	::Spellchecker::UpdateSystemDictionaries(Names(Available()));

	auto active = std::vector<Dictionary>();
	for (const auto id : languages) {
		const auto name = ::Spellchecker::LocaleFromLangId(id).name();
		const auto i = ranges::find(Available(), name, &Dictionary::name);
		if (i != end(Available())) {
			active.push_back(*i);
		}
	}
	auto names = Names(active);
	{
		const auto lock = std::lock_guard(Mutex);
		Active = std::move(active);
	}
	::Spellchecker::UpdateSupportedScripts(std::move(names));
}

} // namespace Platform::Spellchecker
