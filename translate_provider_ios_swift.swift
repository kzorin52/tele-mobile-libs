// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
import NaturalLanguage
import SwiftUI
@preconcurrency import Translation
import UIKit

typealias TranslateProviderIosSwiftCallback = @convention(c) (
	UnsafeMutableRawPointer?,
	UnsafePointer<CChar>?
) -> Void

private struct Pair: Hashable, Sendable {
	let source: String
	let target: String
}

private struct Job: @unchecked Sendable {
	let text: String
	let target: String
	let context: UnsafeMutableRawPointer?
	let callback: TranslateProviderIosSwiftCallback

	func done(_ translated: String?) {
		if let translated {
			translated.withCString { callback(context, $0) }
		} else {
			callback(context, nil)
		}
	}
}

@MainActor
private final class Host: ObservableObject {
	@Published var configuration: TranslationSession.Configuration?
}

private struct HostView: View {
	@ObservedObject var host: Host

	var body: some View {
		Color.clear.translationTask(host.configuration) { session in
			await Translator.shared.run(session)
		}
	}
}

@MainActor
private final class Translator {
	static let shared = Translator()

	private let host = Host()
	private var controller: UIHostingController<HostView>?
	private var jobs: [Pair: [Job]] = [:]
	private var order: [Pair] = []
	private var refused: Set<Pair> = []
	private var active: Pair?

	func add(_ job: Job) async {
		guard let source = NLLanguageRecognizer.dominantLanguage(for: job.text)
		else {
			job.done(nil)
			return
		}
		let pair = Pair(source: source.rawValue, target: job.target)
		if pair.source == pair.target {
			job.done(job.text)
			return
		} else if refused.contains(pair) {
			job.done(nil)
			return
		}
		let status = await LanguageAvailability().status(
			from: Locale.Language(identifier: pair.source),
			to: Locale.Language(identifier: pair.target))
		if status == .unsupported || !attach() {
			job.done(nil)
			return
		}
		if jobs[pair] == nil {
			order.append(pair)
		}
		jobs[pair, default: []].append(job)
		startNext()
	}

	func run(_ session: TranslationSession) async {
		guard let pair = active else {
			return
		}
		do {
			try await session.prepareTranslation()
			while let batch = jobs[pair], !batch.isEmpty {
				jobs[pair] = []
				await translate(batch, with: session)
			}
		} catch {
			refused.insert(pair)
		}
		for job in jobs.removeValue(forKey: pair) ?? [] {
			job.done(nil)
		}
		order.removeAll { $0 == pair }
		active = nil
		startNext()
	}

	private func translate(
			_ batch: [Job],
			with session: TranslationSession) async {
		nonisolated(unsafe) let requests = batch.enumerated().map { index, job in
			TranslationSession.Request(
				sourceText: job.text,
				clientIdentifier: String(index))
		}
		var results = [String?](repeating: nil, count: batch.count)
		if let responses = try? await session.translations(from: requests) {
			for response in responses {
				if let index = response.clientIdentifier.flatMap({ Int($0) }) {
					results[index] = response.targetText
				}
			}
		}
		for (job, result) in zip(batch, results) {
			job.done(result)
		}
	}

	private func startNext() {
		guard active == nil, let pair = order.first else {
			return
		}
		active = pair
		let next = TranslationSession.Configuration(
			source: Locale.Language(identifier: pair.source),
			target: Locale.Language(identifier: pair.target))
		if let now = host.configuration,
			now.source == next.source,
			now.target == next.target {
			host.configuration?.invalidate()
		} else {
			host.configuration = next
		}
	}

	private func attach() -> Bool {
		if controller?.view.window != nil {
			return true
		}
		let windows = UIApplication.shared.connectedScenes.compactMap {
			($0 as? UIWindowScene)?.keyWindow
		}
		guard let root = windows.first?.rootViewController else {
			return false
		}
		let hosting = controller ?? UIHostingController(
			rootView: HostView(host: host))
		controller = hosting
		hosting.view.backgroundColor = .clear
		hosting.view.isUserInteractionEnabled = false
		hosting.view.accessibilityElementsHidden = true
		hosting.view.frame = CGRect(x: 0, y: 0, width: 1, height: 1)
		root.addChild(hosting)
		root.view.addSubview(hosting.view)
		hosting.didMove(toParent: root)
		return true
	}
}

@_cdecl("TranslateProviderIosSwiftTranslate")
func TranslateProviderIosSwiftTranslate(
	_ sourceTextUtf8: UnsafePointer<CChar>,
	_ targetLanguageCodeUtf8: UnsafePointer<CChar>,
	_ context: UnsafeMutableRawPointer?,
	_ callback: @escaping TranslateProviderIosSwiftCallback
) {
	let job = Job(
		text: String(cString: sourceTextUtf8),
		target: String(cString: targetLanguageCodeUtf8),
		context: context,
		callback: callback)
	Task { @MainActor in
		await Translator.shared.add(job)
	}
}
