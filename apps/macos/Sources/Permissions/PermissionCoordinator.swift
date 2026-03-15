import AVFoundation
import CoreGraphics
import Foundation

enum ScreenCapturePermissionState {
    case authorized
    case needsUserApproval
}

@MainActor
final class PermissionCoordinator {
    func requestMicrophoneAccess() async -> Bool {
        let currentStatus = AVCaptureDevice.authorizationStatus(for: .audio)
        switch currentStatus {
        case .authorized:
            return true
        case .denied, .restricted:
            return false
        case .notDetermined:
            return await withCheckedContinuation { continuation in
                AVCaptureDevice.requestAccess(for: .audio) { granted in
                    continuation.resume(returning: granted)
                }
            }
        @unknown default:
            return false
        }
    }

    func requestScreenCaptureAccess() -> ScreenCapturePermissionState {
        if CGPreflightScreenCaptureAccess() {
            return .authorized
        }

        _ = CGRequestScreenCaptureAccess()
        return CGPreflightScreenCaptureAccess() ? .authorized : .needsUserApproval
    }
}
