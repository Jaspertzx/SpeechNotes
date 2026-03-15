import Foundation

typealias AudioFrameHandler = (_ samples: [Float], _ sampleRate: Double, _ channels: Int) -> Void
typealias AudioErrorHandler = (_ error: Error) -> Void

protocol AudioInput: AnyObject {
    var sourceName: String { get }
    var isRunning: Bool { get }

    func start(frameHandler: @escaping AudioFrameHandler, errorHandler: @escaping AudioErrorHandler) async throws
    func stop()
}

enum AudioCaptureError: LocalizedError {
    case microphoneUnavailable
    case unsupportedFormat
    case screenRecordingDenied
    case screenRecordingNeedsRelaunch
    case noDisplayAvailable

    var errorDescription: String? {
        switch self {
        case .microphoneUnavailable:
            return "No microphone input device is available."
        case .unsupportedFormat:
            return "The audio source is producing an unsupported PCM format."
        case .screenRecordingDenied:
            return "System audio capture needs Screen Recording permission. If macOS did not show a prompt, enable SpeechNotes in System Settings > Privacy & Security > Screen & System Audio Recording."
        case .screenRecordingNeedsRelaunch:
            return "Screen Recording access was just requested. After allowing it, quit and reopen SpeechNotes, then start System Audio again."
        case .noDisplayAvailable:
            return "No display is available for ScreenCaptureKit audio capture."
        }
    }
}
