import CoreGraphics
import CoreMedia
import Foundation
import ScreenCaptureKit

@available(macOS 13.0, *)
final class SystemAudioCapture: NSObject, AudioInput {
    let sourceName = "System Audio"

    private let sampleQueue = DispatchQueue(label: "com.speechnotes.system-audio", qos: .userInitiated)
    private var stream: SCStream?
    private var frameHandler: AudioFrameHandler?
    private var errorHandler: AudioErrorHandler?
    private(set) var isRunning = false

    func start(frameHandler: @escaping AudioFrameHandler, errorHandler: @escaping AudioErrorHandler) async throws {
        if isRunning {
            return
        }

        guard CGPreflightScreenCaptureAccess() else {
            _ = CGRequestScreenCaptureAccess()
            throw AudioCaptureError.screenRecordingNeedsRelaunch
        }

        let content = try await SCShareableContent.current
        guard let display = content.displays.first else {
            throw AudioCaptureError.noDisplayAvailable
        }

        let filter = SCContentFilter(display: display, excludingApplications: [], exceptingWindows: [])
        let configuration = SCStreamConfiguration()
        configuration.width = 2
        configuration.height = 2
        configuration.minimumFrameInterval = CMTime(value: 1, timescale: 10)
        configuration.queueDepth = 3
        configuration.capturesAudio = true
        configuration.sampleRate = 48_000
        configuration.channelCount = 2
        configuration.excludesCurrentProcessAudio = false
        if #available(macOS 15.0, *) {
            configuration.captureMicrophone = false
        }

        let stream = SCStream(filter: filter, configuration: configuration, delegate: self)
        try stream.addStreamOutput(self, type: .audio, sampleHandlerQueue: sampleQueue)
        try await stream.startCapture()

        self.frameHandler = frameHandler
        self.errorHandler = errorHandler
        self.stream = stream
        isRunning = true
    }

    func stop() {
        guard isRunning else {
            return
        }

        isRunning = false
        let stream = self.stream
        self.stream = nil
        frameHandler = nil
        errorHandler = nil

        guard let stream else {
            return
        }

        Task {
            try? stream.removeStreamOutput(self, type: .audio)
            try? await stream.stopCapture()
        }
    }
}

@available(macOS 13.0, *)
extension SystemAudioCapture: SCStreamOutput, SCStreamDelegate {
    func stream(_: SCStream, didOutputSampleBuffer sampleBuffer: CMSampleBuffer, of outputType: SCStreamOutputType) {
        guard outputType == .audio else {
            return
        }

        guard let packet = PCMBufferConverter.interleavedSamples(from: sampleBuffer) else {
            return
        }

        frameHandler?(packet.samples, packet.sampleRate, packet.channels)
    }

    func stream(_: SCStream, didStopWithError error: Error) {
        errorHandler?(error)
    }
}
