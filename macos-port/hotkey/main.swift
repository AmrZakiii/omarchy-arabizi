import AppKit
import ApplicationServices
import Carbon
import Darwin
import Foundation

// MARK: - Pasteboard Snapshot

// Snapshots eager pasteboard data only; lazy/file-promise types (e.g.
// NSPasteboardItemDataProvider / NSFilePromiseProvider) cannot be preserved.
private struct PasteboardSnapshot {
    let items: [[(NSPasteboard.PasteboardType, Data)]]
    let changeCount: Int

    static func capture() -> PasteboardSnapshot {
        let pb = NSPasteboard.general
        let count = pb.changeCount
        var savedItems: [[(NSPasteboard.PasteboardType, Data)]] = []
        if let items = pb.pasteboardItems {
            for item in items {
                var entries: [(NSPasteboard.PasteboardType, Data)] = []
                for type in item.types {
                    if let data = item.data(forType: type) {
                        entries.append((type, data))
                    }
                }
                if !entries.isEmpty {
                    savedItems.append(entries)
                }
            }
        }
        return PasteboardSnapshot(items: savedItems, changeCount: count)
    }

    func restore() {
        let pb = NSPasteboard.general
        pb.clearContents()
        guard !items.isEmpty else { return }
        var restoredItems: [NSPasteboardItem] = []
        restoredItems.reserveCapacity(items.count)
        for entries in items {
            let item = NSPasteboardItem()
            for (type, data) in entries {
                item.setData(data, forType: type)
            }
            restoredItems.append(item)
        }
        pb.writeObjects(restoredItems)
    }
}

// MARK: - Synthetic Key Events

private func waitForModifiersReleased(timeout: TimeInterval = 2.0) -> Bool {
    let watchedModifiers: CGEventFlags = [.maskControl, .maskAlternate, .maskCommand]
    let deadline = Date().addingTimeInterval(timeout)
    while true {
        let flags = CGEventSource.flagsState(.combinedSessionState)
        if flags.intersection(watchedModifiers).isEmpty {
            return true
        }
        if Date() >= deadline {
            return false
        }
        Thread.sleep(forTimeInterval: 0.01)
    }
}

private func postCommandKey(keyCode: CGKeyCode) {
    guard let source = CGEventSource(stateID: .privateState),
          let keyDown = CGEvent(keyboardEventSource: source, virtualKey: keyCode, keyDown: true),
          let keyUp = CGEvent(keyboardEventSource: source, virtualKey: keyCode, keyDown: false) else {
        return
    }
    keyDown.flags = .maskCommand
    keyUp.flags = .maskCommand
    keyDown.post(tap: .cghidEventTap)
    usleep(10_000)
    keyUp.post(tap: .cghidEventTap)
}

// MARK: - CLI Runner

private func runArabiziCLI(input: String, timeout: TimeInterval = 3.0) -> String? {
    let binaryURL = FileManager.default.homeDirectoryForCurrentUser
        .appendingPathComponent(".local/bin/arabizi")

    guard FileManager.default.isExecutableFile(atPath: binaryURL.path) else {
        return nil
    }

    let process = Process()
    process.executableURL = binaryURL
    process.arguments = []

    let stdinPipe = Pipe()
    let stdoutPipe = Pipe()
    let stderrPipe = Pipe()
    process.standardInput = stdinPipe
    process.standardOutput = stdoutPipe
    process.standardError = stderrPipe

    let doneSemaphore = DispatchSemaphore(value: 0)
    process.terminationHandler = { _ in
        doneSemaphore.signal()
    }

    do {
        try process.run()
    } catch {
        return nil
    }

    let ioGroup = DispatchGroup()
    let ioQueue = DispatchQueue(label: "com.arabizi-mac.hotkey.cli-io", attributes: .concurrent)

    let inputData = Data(input.utf8)
    ioQueue.async(group: ioGroup) {
        let handle = stdinPipe.fileHandleForWriting
        if !inputData.isEmpty {
            try? handle.write(contentsOf: inputData)
        }
        try? handle.close()
    }

    var stdoutData = Data()
    ioQueue.async(group: ioGroup) {
        let handle = stdoutPipe.fileHandleForReading
        stdoutData = (try? handle.readToEnd()) ?? Data()
        try? handle.close()
    }

    ioQueue.async(group: ioGroup) {
        let handle = stderrPipe.fileHandleForReading
        _ = try? handle.readToEnd()
        try? handle.close()
    }

    let waitResult = doneSemaphore.wait(timeout: .now() + timeout)
    if waitResult == .timedOut {
        process.terminate()
        if doneSemaphore.wait(timeout: .now() + 0.2) == .timedOut {
            kill(process.processIdentifier, SIGKILL)
            _ = doneSemaphore.wait(timeout: .now() + 0.2)
        }
        try? stdinPipe.fileHandleForWriting.close()
        try? stdoutPipe.fileHandleForReading.close()
        try? stderrPipe.fileHandleForReading.close()
        return nil
    }

    _ = ioGroup.wait(timeout: .now() + 0.5)

    guard process.terminationReason == .exit, process.terminationStatus == 0 else {
        return nil
    }
    return String(data: stdoutData, encoding: .utf8)
}

// MARK: - App Delegate

final class AppDelegate: NSObject, NSApplicationDelegate {
    private var statusItem: NSStatusItem?
    private var hotKeyRef: EventHotKeyRef?
    private var eventHandlerRef: EventHandlerRef?

    private let workerQueue = DispatchQueue(label: "com.arabizi-mac.hotkey.worker", qos: .userInitiated)
    private let stateLock = NSLock()
    private var isConverting = false

    private static let hotKeySignature: OSType = 0x4152425A // 'ARBZ'
    private static let hotKeyID: UInt32 = 1

    func applicationDidFinishLaunching(_ notification: Notification) {
        signal(SIGPIPE, SIG_IGN)
        promptForAccessibilityIfNeeded()
        setupStatusItem()
        registerGlobalHotKey()
    }

    func applicationWillTerminate(_ notification: Notification) {
        if let ref = hotKeyRef {
            UnregisterEventHotKey(ref)
            hotKeyRef = nil
        }
        if let handler = eventHandlerRef {
            RemoveEventHandler(handler)
            eventHandlerRef = nil
        }
    }

    private func promptForAccessibilityIfNeeded() {
        let key = kAXTrustedCheckOptionPrompt.takeUnretainedValue() as String
        let options = [key: true] as CFDictionary
        _ = AXIsProcessTrustedWithOptions(options)
    }

    private func setupStatusItem() {
        let item = NSStatusBar.system.statusItem(withLength: NSStatusItem.variableLength)
        item.button?.title = "ع"

        let menu = NSMenu()

        let convertItem = NSMenuItem(
            title: "Convert selection (⌃⌥⌘A)",
            action: #selector(convertSelectionFromMenu(_:)),
            keyEquivalent: ""
        )
        convertItem.target = self
        menu.addItem(convertItem)

        let accessibilityItem = NSMenuItem(
            title: "Accessibility settings…",
            action: #selector(openAccessibilitySettings(_:)),
            keyEquivalent: ""
        )
        accessibilityItem.target = self
        menu.addItem(accessibilityItem)

        menu.addItem(NSMenuItem.separator())

        let quitItem = NSMenuItem(
            title: "Quit",
            action: #selector(quitApp(_:)),
            keyEquivalent: ""
        )
        quitItem.target = self
        menu.addItem(quitItem)

        item.menu = menu
        statusItem = item
    }

    private func registerGlobalHotKey() {
        var eventSpec = EventTypeSpec(
            eventClass: OSType(kEventClassKeyboard),
            eventKind: UInt32(kEventHotKeyPressed)
        )

        let selfPtr = Unmanaged.passUnretained(self).toOpaque()
        let installStatus = InstallEventHandler(
            GetApplicationEventTarget(),
            { (_, eventRef, userData) -> OSStatus in
                guard let userData, let eventRef else {
                    return OSStatus(eventNotHandledErr)
                }
                var hkID = EventHotKeyID()
                let status = GetEventParameter(
                    eventRef,
                    EventParamName(kEventParamDirectObject),
                    EventParamType(typeEventHotKeyID),
                    nil,
                    MemoryLayout<EventHotKeyID>.size,
                    nil,
                    &hkID
                )
                guard status == noErr,
                      hkID.signature == AppDelegate.hotKeySignature,
                      hkID.id == AppDelegate.hotKeyID else {
                    return OSStatus(eventNotHandledErr)
                }
                let delegate = Unmanaged<AppDelegate>.fromOpaque(userData).takeUnretainedValue()
                delegate.triggerConversion(initialDelay: 0.0, waitForModifierRelease: true)
                return noErr
            },
            1,
            &eventSpec,
            selfPtr,
            &eventHandlerRef
        )

        guard installStatus == noErr else {
            handleHotKeyRegistrationFailure(step: "InstallEventHandler", status: installStatus)
            return
        }

        let hotKeyID = EventHotKeyID(signature: AppDelegate.hotKeySignature, id: AppDelegate.hotKeyID)
        let modifiers = UInt32(controlKey | optionKey | cmdKey)
        let registerStatus = RegisterEventHotKey(
            UInt32(kVK_ANSI_A),
            modifiers,
            hotKeyID,
            GetApplicationEventTarget(),
            0,
            &hotKeyRef
        )

        if registerStatus != noErr {
            if let handler = eventHandlerRef {
                RemoveEventHandler(handler)
                eventHandlerRef = nil
            }
            handleHotKeyRegistrationFailure(step: "RegisterEventHotKey", status: registerStatus)
        }
    }

    private func handleHotKeyRegistrationFailure(step: String, status: OSStatus) {
        fputs("Arabizi Hotkey: \(step) failed with OSStatus \(status); global shortcut ⌃⌥⌘A could not be registered.\n", stderr)
        statusItem?.button?.title = "ع!"
        statusItem?.button?.toolTip = "Global shortcut ⌃⌥⌘A could not be registered (OSStatus \(status)). Use this menu to convert selections."
    }

    @objc private func convertSelectionFromMenu(_ sender: Any?) {
        // Give the menu a brief moment to dismiss before synthesizing ⌘C.
        triggerConversion(initialDelay: 0.05)
    }

    @objc private func openAccessibilitySettings(_ sender: Any?) {
        guard let url = URL(string: "x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility") else {
            return
        }
        NSWorkspace.shared.open(url)
    }

    @objc private func quitApp(_ sender: Any?) {
        NSApplication.shared.terminate(nil)
    }

    func triggerConversion(initialDelay: TimeInterval, waitForModifierRelease: Bool = false) {
        if !AXIsProcessTrusted() {
            promptForAccessibilityIfNeeded()
            beepOnMain()
            return
        }

        stateLock.lock()
        if isConverting {
            stateLock.unlock()
            return
        }
        isConverting = true
        stateLock.unlock()

        workerQueue.async { [weak self] in
            guard let self else { return }
            defer {
                self.stateLock.lock()
                self.isConverting = false
                self.stateLock.unlock()
            }

            if initialDelay > 0 {
                Thread.sleep(forTimeInterval: initialDelay)
            }

            self.performConversion(waitForModifierRelease: waitForModifierRelease)
        }
    }

    private func beepOnMain() {
        DispatchQueue.main.async {
            NSSound.beep()
        }
    }

    private func abortAfterCopy(snapshot: PasteboardSnapshot) {
        beepOnMain()
        Thread.sleep(forTimeInterval: 0.30)
        DispatchQueue.main.sync {
            // Restore if ⌘C (including a late copy) modified the pasteboard.
            if NSPasteboard.general.changeCount != snapshot.changeCount {
                snapshot.restore()
            }
        }
    }

    private func performConversion(waitForModifierRelease: Bool) {
        // 0. On the hotkey path, wait until ⌃, ⌥, and ⌘ are released so they don't leak into ⌘C.
        if waitForModifierRelease && !waitForModifiersReleased(timeout: 2.0) {
            beepOnMain()
            return
        }

        // 1. Snapshot the general pasteboard and its changeCount.
        let snapshot: PasteboardSnapshot = DispatchQueue.main.sync {
            PasteboardSnapshot.capture()
        }

        // 2. Post ⌘C (keycode 8) with only .maskCommand, then poll changeCount up to ~800 ms.
        postCommandKey(keyCode: CGKeyCode(kVK_ANSI_C))

        let deadline = Date().addingTimeInterval(0.80)
        var copiedChangeCount = snapshot.changeCount
        while Date() < deadline {
            Thread.sleep(forTimeInterval: 0.015)
            let current = DispatchQueue.main.sync { NSPasteboard.general.changeCount }
            if current != snapshot.changeCount {
                copiedChangeCount = current
                break
            }
        }

        // 3. If nothing new was copied or it isn't a string: beep, wait ~300 ms, and restore.
        guard copiedChangeCount != snapshot.changeCount else {
            abortAfterCopy(snapshot: snapshot)
            return
        }

        let copiedText: String? = DispatchQueue.main.sync {
            NSPasteboard.general.string(forType: .string)
        }

        guard let text = copiedText, !text.isEmpty else {
            abortAfterCopy(snapshot: snapshot)
            return
        }

        // 4. Run ~/.local/bin/arabizi with copied text on stdin (timeout ~3 s).
        guard let converted = runArabiziCLI(input: text, timeout: 3.0) else {
            abortAfterCopy(snapshot: snapshot)
            return
        }

        // 5. Put result on pasteboard, post ⌘V (keycode 9), wait ~700 ms, then restore if unchanged.
        let writtenChangeCount: Int = DispatchQueue.main.sync {
            let pb = NSPasteboard.general
            pb.clearContents()
            pb.setString(converted, forType: .string)
            return pb.changeCount
        }

        postCommandKey(keyCode: CGKeyCode(kVK_ANSI_V))
        Thread.sleep(forTimeInterval: 0.70)

        DispatchQueue.main.sync {
            if NSPasteboard.general.changeCount == writtenChangeCount {
                snapshot.restore()
            }
        }
    }
}

// MARK: - Main

let app = NSApplication.shared
app.setActivationPolicy(.accessory)
let delegate = AppDelegate()
app.delegate = delegate
app.run()
