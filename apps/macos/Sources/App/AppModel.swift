import AppKit
import Foundation
import Observation

enum AudioSourceKind: String, CaseIterable, Identifiable {
    case microphone = "Microphone"
    case systemAudio = "System Audio"

    var id: String { rawValue }
}

@MainActor
@Observable
final class AppModel {
    var modelPath = ""
    var language = "en"
    var useGPU = true
    var enableVAD = true
    var source: AudioSourceKind = .microphone

    var transcriptText = ""
    var liveStatus = "Select a Whisper model to start."
    var errorMessage = ""
    var isRunning = false
    var bufferedAudioMs = 0.0
    var inferenceMs = 0.0
    var lastWindowLabel = "No audio yet"
    var recentEvents: [BridgeTranscriptEvent] = []

    private let permissionCoordinator = PermissionCoordinator()
    private let bridge = TranscriberBridge()
    private var audioInput: AudioInput?

    func chooseModel() {
        let panel = NSOpenPanel()
        panel.canChooseDirectories = false
        panel.canChooseFiles = true
        panel.allowsMultipleSelection = false
        panel.prompt = "Choose Model"

        if panel.runModal() == .OK {
            modelPath = panel.url?.path ?? modelPath
        }
    }

    func toggleCapture() {
        if isRunning {
            stopCapture()
            return
        }

        Task {
            await startCapture()
        }
    }

    private func startCapture() async {
        errorMessage = ""

        guard !modelPath.isEmpty else {
            errorMessage = "Select a local Whisper model file first."
            return
        }

        switch source {
        case .microphone:
            let granted = await permissionCoordinator.requestMicrophoneAccess()
            guard granted else {
                errorMessage = "Microphone access was denied."
                return
            }
        case .systemAudio:
            guard permissionCoordinator.requestScreenCaptureAccess() == .authorized else {
                errorMessage = AudioCaptureError.screenRecordingNeedsRelaunch.localizedDescription
                    + " If you already denied it earlier, macOS will not re-prompt automatically."
                return
            }
        }

        do {
            try bridge.configure(
                modelPath: modelPath,
                language: language,
                useGPU: useGPU,
                enableVAD: enableVAD,
                onTranscript: { [weak self] event in
                    self?.apply(event: event)
                },
                onState: { [weak self] state, message in
                    self?.apply(state: state, message: message)
                }
            )

            guard bridge.start() else {
                errorMessage = bridge.lastError()
                return
            }

            let input = try makeAudioInput()
            try await input.start(
                frameHandler: { [weak self] samples, sampleRate, channels in
                    self?.bridge.submit(samples: samples, sampleRate: sampleRate, channels: channels)
                },
                errorHandler: { [weak self] error in
                    Task { @MainActor in
                        self?.handleCaptureFailure(error)
                    }
                }
            )

            audioInput = input
            isRunning = true
            liveStatus = "\(input.sourceName) live"
        } catch {
            bridge.stop()
            errorMessage = error.localizedDescription
        }
    }

    func stopCapture() {
        audioInput?.stop()
        audioInput = nil
        bridge.stop()
        isRunning = false
        liveStatus = "Stopped"
    }

    private func makeAudioInput() throws -> AudioInput {
        switch source {
        case .microphone:
            return MicrophoneCapture()
        case .systemAudio:
            guard #available(macOS 13.0, *) else {
                throw AudioCaptureError.screenRecordingDenied
            }
            return SystemAudioCapture()
        }
    }

    private func handleCaptureFailure(_ error: Error) {
        errorMessage = error.localizedDescription
        stopCapture()
    }

    private func apply(event: BridgeTranscriptEvent) {
        transcriptText = event.text
        bufferedAudioMs = event.bufferedAudioMs
        inferenceMs = event.inferenceMs
        lastWindowLabel = String(format: "%.2fs - %.2fs", event.startMs / 1000.0, event.endMs / 1000.0)

        recentEvents.insert(event, at: 0)
        if recentEvents.count > 10 {
            recentEvents.removeLast(recentEvents.count - 10)
        }
    }

    private func apply(state: BridgeState, message: String) {
        liveStatus = message.isEmpty ? state.rawValue : message

        switch state {
        case .running:
            isRunning = true
        case .stopping, .stopped:
            isRunning = false
        case .failed:
            errorMessage = message
            stopCapture()
        case .idle, .loadingModel:
            break
        }
    }
}
