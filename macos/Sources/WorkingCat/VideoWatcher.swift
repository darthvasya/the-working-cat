import AppKit
import IOKit.pwr_mgt

/// Whether the user is watching a video right now: the app in front keeps the
/// screen awake, as players and browsers do while a video plays. Music alone
/// keeps only the computer awake. Needs no permission.
@MainActor
enum VideoWatcher {
    static var isWatching: Bool {
        guard let app = NSWorkspace.shared.frontmostApplication else { return false }
        var copy: Unmanaged<CFDictionary>?
        guard IOPMCopyAssertionsByProcess(&copy) == kIOReturnSuccess,
              let processes = copy?.takeRetainedValue() as? [NSNumber: [[String: Any]]] else { return false }
        let front = app.processIdentifier
        return processes.contains { owner, assertions in
            assertions.contains { assertion in
                guard let type = assertion["AssertType"] as? String,
                      type == "PreventUserIdleDisplaySleep" || type == "NoDisplaySleepAssertion",
                      (assertion["AssertLevel"] as? NSNumber)?.intValue != 0 else { return false }
                // A system service can hold the screen on behalf of the player.
                let onBehalf = (assertion["AssertionOnBehalfOfPID"] as? NSNumber)?.int32Value
                return owner.int32Value == front || onBehalf == front
            }
        }
    }
}
