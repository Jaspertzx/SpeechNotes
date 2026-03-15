import Foundation

struct BridgeTranscriptEvent: Identifiable {
    let id = UUID()
    let text: String
    let startMs: Double
    let endMs: Double
    let isFinal: Bool
    let bufferedAudioMs: Double
    let inferenceMs: Double
}

enum BridgeState: String {
    case idle
    case loadingModel
    case running
    case stopping
    case stopped
    case failed
}

final class TranscriberBridge {
    enum BridgeError: LocalizedError {
        case configurationFailed

        var errorDescription: String? {
            switch self {
            case .configurationFailed:
                return "Failed to create the native transcription bridge."
            }
        }
    }

    private final class CallbackBox {
        let onTranscript: @MainActor (BridgeTranscriptEvent) -> Void
        let onState: @MainActor (BridgeState, String) -> Void

        init(
            onTranscript: @escaping @MainActor (BridgeTranscriptEvent) -> Void,
            onState: @escaping @MainActor (BridgeState, String) -> Void
        ) {
            self.onTranscript = onTranscript
            self.onState = onState
        }
    }

    private var handle: OpaquePointer?
    private var callbackUserData: UnsafeMutableRawPointer?

    deinit {
        destroyHandle()
    }

    func configure(
        modelPath: String,
        language: String,
        useGPU: Bool,
        enableVAD: Bool,
        onTranscript: @escaping @MainActor (BridgeTranscriptEvent) -> Void,
        onState: @escaping @MainActor (BridgeState, String) -> Void
    ) throws {
        destroyHandle()

        let box = CallbackBox(onTranscript: onTranscript, onState: onState)
        let userData = UnsafeMutableRawPointer(Unmanaged.passRetained(box).toOpaque())

        var callbacks = sn_callbacks(
            user_data: userData,
            on_transcript: { userData, text, startMs, endMs, isFinal, bufferedAudioMs, inferenceMs in
                guard let userData else {
                    return
                }

                let box = Unmanaged<CallbackBox>.fromOpaque(userData).takeUnretainedValue()
                let transcriptText = text.map { String(cString: $0) } ?? ""
                let event = BridgeTranscriptEvent(
                    text: transcriptText,
                    startMs: startMs,
                    endMs: endMs,
                    isFinal: isFinal,
                    bufferedAudioMs: bufferedAudioMs,
                    inferenceMs: inferenceMs
                )

                Task { @MainActor in
                    box.onTranscript(event)
                }
            },
            on_state: { userData, state, message in
                guard let userData else {
                    return
                }

                let box = Unmanaged<CallbackBox>.fromOpaque(userData).takeUnretainedValue()
                let description = message.map { String(cString: $0) } ?? ""
                let mappedState: BridgeState
                switch state {
                case SN_TRANSCRIBER_STATE_LOADING_MODEL:
                    mappedState = .loadingModel
                case SN_TRANSCRIBER_STATE_RUNNING:
                    mappedState = .running
                case SN_TRANSCRIBER_STATE_STOPPING:
                    mappedState = .stopping
                case SN_TRANSCRIBER_STATE_STOPPED:
                    mappedState = .stopped
                case SN_TRANSCRIBER_STATE_FAILED:
                    mappedState = .failed
                default:
                    mappedState = .idle
                }

                Task { @MainActor in
                    box.onState(mappedState, description)
                }
            }
        )

        let createdHandle: OpaquePointer
        do {
            createdHandle = try modelPath.withCString { modelPathCString in
                try language.withCString { languageCString in
                    var config = sn_transcriber_config(
                        model_path: modelPathCString,
                        language: languageCString,
                        step_ms: 1500,
                        window_ms: 6000,
                        overlap_ms: 250,
                        max_buffer_ms: 30_000,
                        max_tokens: 32,
                        audio_context: 0,
                        threads: 0,
                        translate: false,
                        use_gpu: useGPU,
                        flash_attention: true,
                        enable_vad: enableVAD,
                        vad_threshold: 0.008
                    )

                    guard let handle = sn_transcriber_create(&config, &callbacks) else {
                        throw BridgeError.configurationFailed
                    }
                    return handle
                }
            }
        } catch {
            Unmanaged<CallbackBox>.fromOpaque(userData).release()
            throw error
        }

        handle = createdHandle
        callbackUserData = userData
    }

    func start() -> Bool {
        guard let handle else {
            return false
        }

        return sn_transcriber_start(handle)
    }

    func submit(samples: [Float], sampleRate: Double, channels: Int) {
        guard let handle, !samples.isEmpty else {
            return
        }

        samples.withUnsafeBufferPointer { buffer in
            _ = sn_transcriber_submit_audio(
                handle,
                buffer.baseAddress,
                samples.count / max(channels, 1),
                Int32(sampleRate.rounded()),
                Int32(channels)
            )
        }
    }

    func stop() {
        guard let handle else {
            return
        }

        sn_transcriber_stop(handle)
    }

    func lastError() -> String {
        guard let handle, let message = sn_transcriber_last_error(handle) else {
            return ""
        }

        return String(cString: message)
    }

    private func destroyHandle() {
        if let handle {
            sn_transcriber_destroy(handle)
            self.handle = nil
        }

        if let callbackUserData {
            Unmanaged<CallbackBox>.fromOpaque(callbackUserData).release()
            self.callbackUserData = nil
        }
    }
}
