import AppKit
import ServiceManagement

/// Starting the cat when the user logs in. The system keeps the switch itself
/// (System Settings → General → Login Items), so nothing is stored here.
@available(macOS 13.0, *)
@MainActor
enum LoginItem {
    static var isOn: Bool { SMAppService.mainApp.status == .enabled }

    static func toggle() {
        let service = SMAppService.mainApp
        do {
            if isOn {
                try service.unregister()
                return
            }
            if service.status != .requiresApproval { try service.register() }
        } catch {
            // Registering throws as well when the user has switched the cat off in System Settings.
            if service.status != .requiresApproval {
                NSApp.activate(ignoringOtherApps: true)
                let alert = NSAlert(error: error)
                alert.messageText = Strings.launchAtLoginError
                alert.informativeText = error.localizedDescription
                alert.runModal()
                return
            }
        }
        if service.status == .requiresApproval { SMAppService.openSystemSettingsLoginItems() }
    }
}
