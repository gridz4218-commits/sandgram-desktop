// Sandgram Test: runs the Windows version of Sandgram on a Mac through Wine.
// By woyd (@alacud). License: GPL-3.0-or-later.
import AppKit
import CryptoKit
import SwiftUI

let wineLink = "https://github.com/Gcenx/macOS_Wine_builds/releases/download/11.0_1/wine-stable-11.0_1-macos-x64.tar.xz"
let wineSum = "b50dc50ec7f41d58b115a6b685d4d1315ba3c797bd3aa0f49213f2703cb82388"
let releases = "https://api.github.com/repos/sandgram-official/sandgram-desktop/releases?per_page=30"

// Wine has no WcsCreateIccProfile, the client crashes without it. This is
// mac/mscms.c built by mingw-w64 and packed by gzip: there are no profiles.
let colors = "H4sIAAAAAAACA+1Xz2vUQBR+u91KXe0aKIoHoVNRyEIb7K6HIj2ExnUjrrvBKoXiITEZbSA/lknEHoVKzzn6R/ToYfVU0Gvvnj178ORN1pfMbLvbBj0oWGw++PLmvfkyyXuTTCYPNxOYAoAKcjgEGACHCr/Ha2Rt/kMN3p0/WBiUOgcLj7fciPRZ+IJZPrGtIAhj8owS9jIgbkDu9taJHzpUmZ2t3hBjGC0AZ/fcxLjfQLl+oVyuQxmdKo/pEh5SwtL3Eoh2md93iulMjOjzZD4zwLxMlBIel0ajS8d80TQA9lJrAnjjN3MLYBX+HCvmxCVPQInpdixqOsrtMDkBzMRUmGPFlsiKCN1k+dK5U5U+162KHDLdTI5ue2w8VeiqOTrKdXuiVpnuYo7O5TpP1DLT1U7o9qHAqYC+81V+30hf/st1nNblfX3nk/xxLDqXG/3RO4wO0tdRHJNkePMLdiXJpfk32fhDgdH1jvsF/i3amnaHyO3ukzpZbi69coNmoyjKWQJ+a65IfFFO7SJyRuV2DSmp3Kbf36sqt13kNbUo3f+AUqUElbUcC5wFzg4Mg895RVBGfwWpG3wNWJSO1otNjHnIXeRbI3uScKs3BX5k+5HieB5oXhhRLfRCZrDwuetRaNN43L/HQl+3Agd7en0ajHdtwIYdaYxaMb1v26PzC/x9yOZR+6nJ/1Ny94nmr/3b0+s07lhR3GIsZHzv/6D1qNvqNBvZ41DgVOIngrRW3AAQAAA="

struct Failure: Error { let text: String }

struct Version: Identifiable, Hashable {
    let id: String
    let link: URL
    let sum: String
}

/// Shows how much of a file is loaded.
final class Loader: NSObject, URLSessionDownloadDelegate {
    private var go: CheckedContinuation<URL, Error>?
    private let step: (Double) -> Void
    init(_ step: @escaping (Double) -> Void) { self.step = step }

    func load(_ url: URL) async throws -> URL {
        let session = URLSession(configuration: .ephemeral, delegate: self, delegateQueue: nil)
        defer { session.finishTasksAndInvalidate() }
        return try await withCheckedThrowingContinuation {
            go = $0
            session.downloadTask(with: url).resume()
        }
    }
    func urlSession(_ s: URLSession, downloadTask: URLSessionDownloadTask, didWriteData: Int64, totalBytesWritten done: Int64, totalBytesExpectedToWrite all: Int64) {
        if all > 0 { step(Double(done) / Double(all)) }
    }
    func urlSession(_ s: URLSession, downloadTask task: URLSessionDownloadTask, didFinishDownloadingTo place: URL) {
        let code = (task.response as? HTTPURLResponse)?.statusCode ?? 0
        let copy = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        do {
            guard code == 200 else { throw Failure(text: "Не скачалось: \(task.originalRequest?.url?.lastPathComponent ?? ""), код \(code)") }
            try FileManager.default.moveItem(at: place, to: copy)
            go?.resume(returning: copy)
        } catch {
            go?.resume(throwing: error)
        }
        go = nil
    }
    func urlSession(_ s: URLSession, task: URLSessionTask, didCompleteWithError error: Error?) {
        if let error { go?.resume(throwing: error); go = nil }
    }
}

@MainActor
final class Model: ObservableObject {
    @Published var versions: [Version] = []
    @Published var chosen = ""
    @Published var demo = UserDefaults.standard.bool(forKey: "demo") {
        didSet { UserDefaults.standard.set(demo, forKey: "demo") }
    }
    @Published var text = "Ищу версии…"
    @Published var part: Double?
    @Published var busy = false
    @Published var running = false

    private let files = FileManager.default
    private let home: URL
    private var apps: URL { home.appendingPathComponent("versions") }
    private var prefix: URL { home.appendingPathComponent("windows") }
    private var wine: URL {
        let place = home.appendingPathComponent("wine")
        let name = (try? files.contentsOfDirectory(atPath: place.path))?.first { $0.hasSuffix(".app") }
        return place.appendingPathComponent((name ?? "Wine.app") + "/Contents/Resources/wine/bin/wine")
    }
    private var log: URL { home.appendingPathComponent("log.txt") }

    init() {
        home = files.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
            .appendingPathComponent("Sandgram Test")
        try? files.createDirectory(at: apps, withIntermediateDirectories: true)
    }

    func refresh() async {
        await find()
        if !versions.contains(where: { $0.id == chosen }) { chosen = versions.first?.id ?? "" }
    }

    private func find() async {
        struct Asset: Decodable { let name: String; let browser_download_url: URL; let digest: String? }
        struct Release: Decodable { let tag_name: String; let draft: Bool; let assets: [Asset] }
        do {
            let (data, answer) = try await URLSession.shared.data(from: URL(string: releases)!)
            if (answer as? HTTPURLResponse)?.statusCode != 200 {
                versions = try await spare()
            } else {
            versions = try JSONDecoder().decode([Release].self, from: data).compactMap { release in
                guard !release.draft,
                    let file = release.assets.first(where: { $0.name.hasPrefix("Sandgram-Windows") && $0.name.hasSuffix(".zip") }),
                    let sum = file.digest, sum.hasPrefix("sha256:") else { return nil }
                return Version(id: release.tag_name, link: file.browser_download_url, sum: String(sum.dropFirst(7)))
            }
            }
            text = "Готово к запуску"
        } catch {
            text = "Нет связи с GitHub. Можно запустить то, что уже скачано"
        }
        // What is already here works without the internet.
        for name in ((try? files.contentsOfDirectory(atPath: apps.path)) ?? []).sorted()
        where !versions.contains(where: { $0.id == name }) && program(name) != nil {
            versions.append(Version(id: name, link: URL(string: "about:blank")!, sum: ""))
        }
    }

    /// The same list without the limit of requests, but without the sums.
    private func spare() async throws -> [Version] {
        let page = "https://github.com/sandgram-official/sandgram-desktop/releases"
        let (data, _) = try await URLSession.shared.data(from: URL(string: page + ".atom")!)
        var names: [String] = []
        for match in String(decoding: data, as: UTF8.self).matches(of: #/releases/tag/(v[0-9.]+)"/#) {
            let name = String(match.1)
            if !names.contains(name) { names.append(name) }
        }
        if names.isEmpty { throw Failure(text: "") }
        return names.map { Version(id: $0, link: URL(string: "\(page)/download/\($0)/Sandgram-Windows-\($0).zip")!, sum: "") }
    }

    private func program(_ name: String) -> URL? {
        let folder = apps.appendingPathComponent(name)
        let list = files.enumerator(at: folder, includingPropertiesForKeys: nil)
        while let url = list?.nextObject() as? URL {
            if url.lastPathComponent == "Sandgram.exe" { return url }
        }
        return nil
    }

    private func check(_ file: URL, _ sum: String) async throws {
        let own = try await Task.detached {
            let input = try FileHandle(forReadingFrom: file)
            defer { try? input.close() }
            var hash = SHA256()
            while let data = try input.read(upToCount: 4 << 20), !data.isEmpty { hash.update(data: data) }
            return hash.finalize().map { String(format: "%02x", $0) }.joined()
        }.value
        guard sum.isEmpty || own == sum else { throw Failure(text: "Файл скачался с ошибкой, попробуй ещё раз") }
    }

    @discardableResult
    private func run(_ tool: String, _ arguments: [String], _ more: [String: String] = [:], folder: URL? = nil) async throws -> Int32 {
        if !files.fileExists(atPath: log.path) { files.createFile(atPath: log.path, contents: nil) }
        let output = try FileHandle(forWritingTo: log)
        try output.seekToEnd()
        let process = Process()
        process.executableURL = URL(fileURLWithPath: tool)
        process.arguments = arguments
        process.environment = ProcessInfo.processInfo.environment.merging(more) { $1 }
        process.currentDirectoryURL = folder
        process.standardOutput = output
        process.standardError = output
        return try await withCheckedThrowingContinuation { go in
            process.terminationHandler = { go.resume(returning: $0.terminationStatus) }
            do { try process.run() } catch {
                process.terminationHandler = nil
                go.resume(throwing: error)
            }
        }
    }

    private var windows: [String: String] {
        ["WINEPREFIX": prefix.path, "WINEDEBUG": "-all,err+all", "WINEDLLOVERRIDES": "mscoree,mshtml=;winemenubuilder.exe=d"]
    }

    private func load(_ url: URL, _ name: String) async throws -> URL {
        text = name; part = 0
        defer { part = nil }
        return try await Loader { value in Task { @MainActor in if self.part != nil { self.part = value } } }.load(url)
    }

    func start() async {
        guard !busy, !running else { return }
        busy = true
        defer { busy = false; running = false; part = nil }
        do {
            try? files.removeItem(at: log)
            guard let version = versions.first(where: { $0.id == chosen }) else { throw Failure(text: "Нет версии для запуска") }
            #if arch(arm64)
            guard files.fileExists(atPath: "/Library/Apple/usr/libexec/oah/libRosettaRuntime") else {
                throw Failure(text: "Нужна Rosetta. Вставь в Терминал: softwareupdate --install-rosetta")
            }
            #endif
            if !files.isExecutableFile(atPath: wine.path) {
                let file = try await load(URL(string: wineLink)!, "Скачиваю Wine, это один раз…")
                defer { try? files.removeItem(at: file) }
                text = "Проверяю и распаковываю Wine…"
                try await check(file, wineSum)
                let place = home.appendingPathComponent("wine")
                try? files.removeItem(at: place)
                try files.createDirectory(at: place, withIntermediateDirectories: true)
                guard try await run("/usr/bin/tar", ["-xJf", file.path, "-C", place.path]) == 0,
                    files.isExecutableFile(atPath: wine.path) else {
                    try? files.removeItem(at: place)
                    throw Failure(text: "Wine не распаковался")
                }
            }
            if program(version.id) == nil {
                let file = try await load(version.link, "Скачиваю Sandgram \(version.id)…")
                defer { try? files.removeItem(at: file) }
                try await check(file, version.sum)
                try await unpack(file, version.id)
            }
            let ready = prefix.appendingPathComponent("sandgram-ready")
            if !files.fileExists(atPath: ready.path) {
                text = "Готовлю Windows-окружение, до минуты…"
                try? files.removeItem(at: prefix)
                try files.createDirectory(at: prefix, withIntermediateDirectories: true)
                guard try await run(wine.path, ["wineboot", "-i"], windows) == 0 else { throw Failure(text: "Wine не запустился") }
                files.createFile(atPath: ready.path, contents: nil)
            }
            try await fix()
            guard let exe = program(version.id) else { throw Failure(text: "В архиве нет Sandgram.exe") }
            text = "Работает Sandgram \(version.id)"
            busy = false; running = true
            var more = windows
            var arguments = [exe.path]
            if demo {
                more["SANDGRAM_DEMO"] = "1"
                arguments += ["-workdir", "C:\\sandgram-demo\\"]
            }
            let began = Date()
            let code = try await run(wine.path, arguments, more, folder: exe.deletingLastPathComponent())
            // A restart of the client starts a new process.
            try await run(wine.deletingLastPathComponent().appendingPathComponent("wineserver").path, ["-w"], windows)
            text = (code != 0 && Date().timeIntervalSince(began) < 15) ? "Sandgram закрылся с ошибкой \(code)" : "Sandgram закрыт"
        } catch {
            text = (error as? Failure)?.text ?? error.localizedDescription
        }
    }

    /// What the client does not find in Wine.
    private func fix() async throws {
        let done = prefix.appendingPathComponent("sandgram-fixed-3")
        if files.fileExists(atPath: done.path) { return }
        text = "Настраиваю Windows-окружение…"
        let packed = home.appendingPathComponent("mscms.dll.gz")
        try Data(base64Encoded: colors)!.write(to: packed)
        try await run("/usr/bin/gunzip", ["-f", packed.path])
        let own = home.appendingPathComponent("mscms.dll")
        let place = prefix.appendingPathComponent("drive_c/windows/system32/mscms.dll")
        try? files.removeItem(at: place)
        try files.moveItem(at: own, to: place)
        // On Windows 7 the client asks for nothing that Wine does not have.
        guard try await run(wine.path, ["reg", "add", "HKCU\\Software\\Wine\\DllOverrides", "/v", "mscms", "/d", "native", "/f"], windows) == 0,
            try await run(wine.path, ["reg", "add", "HKCU\\Software\\Wine", "/v", "Version", "/d", "win7", "/f"], windows) == 0,
            // Four times more points on a Retina screen are too heavy here.
            try await run(wine.path, ["reg", "add", "HKCU\\Software\\Wine\\Mac Driver", "/v", "RetinaMode", "/d", "n", "/f"], windows) == 0,
            try await run(wine.path, ["reg", "add", "HKCU\\Control Panel\\Desktop", "/v", "LogPixels", "/t", "REG_DWORD", "/d", "96", "/f"], windows) == 0
        else { throw Failure(text: "Windows-окружение не настроилось") }
        // Without Direct3D the window goes straight to the screen, it is three
        // to seven times less work in Wine.
        for name in ["d3d11", "d3d12", "d3d10core", "d3d9", "opengl32"] {
            try await run(wine.path, ["reg", "add", "HKCU\\Software\\Wine\\DllOverrides", "/v", name, "/d", "", "/f"], windows)
        }
        try await run(wine.path, ["reg", "add", "HKCU\\Software\\woyd\\Sandgram", "/v", "weak", "/d", "true", "/f"], windows)
        files.createFile(atPath: done.path, contents: nil)
    }

    private func unpack(_ file: URL, _ name: String) async throws {
        text = "Распаковываю…"
        let place = apps.appendingPathComponent(name)
        try? files.removeItem(at: place)
        guard try await run("/usr/bin/ditto", ["-xk", file.path, place.path]) == 0, program(name) != nil else {
            try? files.removeItem(at: place)
            throw Failure(text: "В архиве нет Sandgram.exe")
        }
    }

    /// Only the processes of this separate Windows folder are stopped.
    func stop() async {
        _ = try? await run(wine.deletingLastPathComponent().appendingPathComponent("wineserver").path, ["-k"], windows)
    }

    func pick() async {
        let panel = NSOpenPanel()
        panel.message = "Выбери zip со сборкой Sandgram для Windows"
        panel.allowedContentTypes = [.zip]
        guard panel.runModal() == .OK, let file = panel.url else { return }
        busy = true
        defer { busy = false }
        do {
            let name = file.deletingPathExtension().lastPathComponent
            try await unpack(file, name)
            await refresh()
            chosen = name
        } catch {
            text = (error as? Failure)?.text ?? error.localizedDescription
        }
    }

    func reset() {
        let alert = NSAlert()
        alert.messageText = "Начать с чистого листа?"
        alert.informativeText = "Удалятся вход в аккаунт и настройки внутри этой программы. Скачанные версии останутся."
        alert.addButton(withTitle: "Удалить")
        alert.addButton(withTitle: "Отмена")
        guard alert.runModal() == .alertFirstButtonReturn else { return }
        try? files.removeItem(at: prefix)
        text = "Всё чисто, готово к запуску"
    }
}

struct Screen: View {
    @ObservedObject var model: Model

    var body: some View {
        VStack(alignment: .leading, spacing: 18) {
            HStack(spacing: 14) {
                Image(nsImage: NSApp.applicationIconImage).resizable().frame(width: 60, height: 60)
                VStack(alignment: .leading, spacing: 2) {
                    Text("Sandgram Test").font(.system(size: 22, weight: .semibold))
                    Text("Windows-версия на маке").foregroundStyle(.secondary)
                }
            }
            Picker("Версия", selection: $model.chosen) {
                ForEach(model.versions) { Text($0.id).tag($0.id) }
            }
            Picker("Режим", selection: $model.demo) {
                Text("Свой аккаунт").tag(false)
                Text("Демо-чаты").tag(true)
            }.pickerStyle(.segmented)
            VStack(alignment: .leading, spacing: 8) {
                Text(model.text).fixedSize(horizontal: false, vertical: true).textSelection(.enabled)
                if let part = model.part {
                    ProgressView(value: min(part, 1))
                } else if model.busy {
                    ProgressView().progressViewStyle(.linear)
                }
            }.frame(maxWidth: .infinity, minHeight: 44, alignment: .topLeading)
            HStack {
                Button("Открыть zip…") { Task { await model.pick() } }.disabled(model.busy || model.running)
                Button("Сбросить…") { model.reset() }.disabled(model.busy || model.running)
                Spacer()
                Button {
                    Task { model.running ? await model.stop() : await model.start() }
                } label: {
                    Text(model.running ? "Остановить" : "Запустить").frame(width: 110)
                }
                .keyboardShortcut(.defaultAction)
                .controlSize(.large)
                .disabled(model.busy || model.chosen.isEmpty)
            }
        }
        .tint(.white)
        .padding(24)
        .frame(width: 440)
        .background(Color.black)
        .preferredColorScheme(.dark)
    }
}

final class Delegate: NSObject, NSApplicationDelegate {
    var model: Model?
    func applicationShouldTerminateAfterLastWindowClosed(_ app: NSApplication) -> Bool { true }
    func applicationShouldTerminate(_ app: NSApplication) -> NSApplication.TerminateReply {
        guard let model, model.running else { return .terminateNow }
        Task { @MainActor in
            await model.stop()
            app.reply(toApplicationShouldTerminate: true)
        }
        return .terminateLater
    }
}

@main
struct Tester: App {
    @NSApplicationDelegateAdaptor(Delegate.self) var delegate
    @StateObject var model = Model()

    var body: some Scene {
        Window("Sandgram Test", id: "main") {
            Screen(model: model).task {
                delegate.model = model
                NSApp.activate(ignoringOtherApps: true)
                await model.refresh()
                // For the check of a build.
                if CommandLine.arguments.contains("--start") {
                    model.demo = CommandLine.arguments.contains("--demo")
                    await model.start()
                }
            }
        }.windowResizability(.contentSize)
    }
}
