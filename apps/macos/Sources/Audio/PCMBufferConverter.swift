import AVFoundation
import CoreMedia
import Foundation

enum PCMBufferConverter {
    static func interleavedSamples(from buffer: AVAudioPCMBuffer) -> [Float]? {
        let channelCount = Int(buffer.format.channelCount)
        let frameCount = Int(buffer.frameLength)
        guard channelCount > 0, frameCount > 0 else {
            return nil
        }

        guard let channelData = buffer.floatChannelData else {
            return nil
        }

        var samples = Array(repeating: Float.zero, count: frameCount * channelCount)
        for frame in 0..<frameCount {
            for channel in 0..<channelCount {
                samples[(frame * channelCount) + channel] = channelData[channel][frame]
            }
        }

        return samples
    }

    static func interleavedSamples(from sampleBuffer: CMSampleBuffer) -> (samples: [Float], sampleRate: Double, channels: Int)? {
        guard
            let formatDescription = CMSampleBufferGetFormatDescription(sampleBuffer),
            let asbdPointer = CMAudioFormatDescriptionGetStreamBasicDescription(formatDescription)
        else {
            return nil
        }

        let asbd = asbdPointer.pointee
        let channelCount = Int(asbd.mChannelsPerFrame)
        let frameCount = CMSampleBufferGetNumSamples(sampleBuffer)
        guard channelCount > 0, frameCount > 0 else {
            return nil
        }

        let bufferListSize = MemoryLayout<AudioBufferList>.size + max(0, channelCount - 1) * MemoryLayout<AudioBuffer>.size
        let bufferListPointer = UnsafeMutableRawPointer.allocate(byteCount: bufferListSize, alignment: MemoryLayout<AudioBufferList>.alignment)
        defer {
            bufferListPointer.deallocate()
        }

        let audioBufferList = bufferListPointer.bindMemory(to: AudioBufferList.self, capacity: 1)
        var blockBuffer: CMBlockBuffer?

        let status = CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(
            sampleBuffer,
            bufferListSizeNeededOut: nil,
            bufferListOut: audioBufferList,
            bufferListSize: bufferListSize,
            blockBufferAllocator: nil,
            blockBufferMemoryAllocator: nil,
            flags: UInt32(kCMSampleBufferFlag_AudioBufferList_Assure16ByteAlignment),
            blockBufferOut: &blockBuffer
        )

        guard status == noErr else {
            return nil
        }

        let buffers = UnsafeMutableAudioBufferListPointer(audioBufferList)
        let isFloat = (asbd.mFormatFlags & kAudioFormatFlagIsFloat) != 0
        let isNonInterleaved = (asbd.mFormatFlags & kAudioFormatFlagIsNonInterleaved) != 0
        let bytesPerSample = Int(asbd.mBitsPerChannel / 8)

        guard isFloat || bytesPerSample == MemoryLayout<Int16>.size else {
            return nil
        }

        var output = Array(repeating: Float.zero, count: frameCount * channelCount)

        if isNonInterleaved {
            for channel in 0..<channelCount {
                let buffer = buffers[channel]
                guard let data = buffer.mData else {
                    return nil
                }

                if isFloat {
                    let values = data.bindMemory(to: Float.self, capacity: frameCount)
                    for frame in 0..<frameCount {
                        output[(frame * channelCount) + channel] = values[frame]
                    }
                } else {
                    let values = data.bindMemory(to: Int16.self, capacity: frameCount)
                    for frame in 0..<frameCount {
                        output[(frame * channelCount) + channel] = Float(values[frame]) / Float(Int16.max)
                    }
                }
            }
        } else {
            guard let data = buffers.first?.mData else {
                return nil
            }

            if isFloat {
                let count = frameCount * channelCount
                let values = data.bindMemory(to: Float.self, capacity: count)
                output = Array(UnsafeBufferPointer(start: values, count: count))
            } else {
                let count = frameCount * channelCount
                let values = data.bindMemory(to: Int16.self, capacity: count)
                output = Array(UnsafeBufferPointer(start: values, count: count)).map {
                    Float($0) / Float(Int16.max)
                }
            }
        }

        return (output, asbd.mSampleRate, channelCount)
    }
}
