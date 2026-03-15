import AVFoundation
import Foundation

final class MicrophoneCapture: AudioInput {
    let sourceName = "Microphone"

    private let engine = AVAudioEngine()
    private(set) var isRunning = false

    func start(frameHandler: @escaping AudioFrameHandler, errorHandler _: @escaping AudioErrorHandler) async throws {
        if isRunning {
            return
        }

        let inputNode = engine.inputNode
        let inputFormat = inputNode.inputFormat(forBus: 0)
        guard inputFormat.channelCount > 0 else {
            throw AudioCaptureError.microphoneUnavailable
        }

        guard let tapFormat = AVAudioFormat(
            commonFormat: .pcmFormatFloat32,
            sampleRate: inputFormat.sampleRate,
            channels: inputFormat.channelCount,
            interleaved: false
        ) else {
            throw AudioCaptureError.unsupportedFormat
        }

        inputNode.removeTap(onBus: 0)
        inputNode.installTap(onBus: 0, bufferSize: 1024, format: tapFormat) { buffer, _ in
            guard let samples = PCMBufferConverter.interleavedSamples(from: buffer) else {
                return
            }

            frameHandler(samples, tapFormat.sampleRate, Int(tapFormat.channelCount))
        }

        engine.prepare()
        try engine.start()
        isRunning = true
    }

    func stop() {
        guard isRunning else {
            return
        }

        engine.inputNode.removeTap(onBus: 0)
        engine.stop()
        isRunning = false
    }
}
