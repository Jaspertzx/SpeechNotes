import SwiftUI

struct MainView: View {
    @Bindable var model: AppModel

    var body: some View {
        ZStack {
            LinearGradient(
                colors: [
                    Color(red: 0.94, green: 0.92, blue: 0.87),
                    Color(red: 0.80, green: 0.86, blue: 0.92)
                ],
                startPoint: .topLeading,
                endPoint: .bottomTrailing
            )
            .ignoresSafeArea()

            VStack(spacing: 18) {
                header
                HStack(alignment: .top, spacing: 18) {
                    transcriptPanel
                    metricsPanel
                }
            }
            .padding(24)
        }
    }

    private var header: some View {
        VStack(alignment: .leading, spacing: 14) {
            HStack(alignment: .firstTextBaseline) {
                VStack(alignment: .leading, spacing: 4) {
                    Text("SpeechNotes")
                        .font(.custom("Avenir Next Condensed", size: 38))
                        .foregroundStyle(Color(red: 0.14, green: 0.16, blue: 0.18))

                    Text("Live Whisper streaming on macOS, with the speaker layer ready for Phase 2.")
                        .font(.custom("Avenir Next", size: 15))
                        .foregroundStyle(.secondary)
                }

                Spacer()

                Button(model.isRunning ? "Stop Session" : "Start Session") {
                    model.toggleCapture()
                }
                .buttonStyle(.borderedProminent)
                .tint(model.isRunning ? Color(red: 0.62, green: 0.20, blue: 0.22) : Color(red: 0.18, green: 0.35, blue: 0.28))
            }

            VStack(spacing: 12) {
                HStack(spacing: 12) {
                    TextField("Path to ggml model", text: $model.modelPath)
                        .textFieldStyle(.roundedBorder)
                        .font(.custom("Menlo", size: 12))

                    Button("Browse") {
                        model.chooseModel()
                    }
                }

                HStack(spacing: 14) {
                    Picker("Input", selection: $model.source) {
                        ForEach(AudioSourceKind.allCases) { source in
                            Text(source.rawValue).tag(source)
                        }
                    }
                    .pickerStyle(.segmented)
                    .frame(maxWidth: 300)

                    TextField("Language", text: $model.language)
                        .textFieldStyle(.roundedBorder)
                        .frame(width: 110)

                    Toggle("Use GPU", isOn: $model.useGPU)
                        .toggleStyle(.checkbox)

                    Toggle("Voice Gate", isOn: $model.enableVAD)
                        .toggleStyle(.checkbox)

                    Spacer()

                    StatusChip(title: model.isRunning ? "Live" : "Idle", detail: model.liveStatus)
                }
            }
        }
        .padding(22)
        .background(cardBackground)
    }

    private var transcriptPanel: some View {
        VStack(alignment: .leading, spacing: 14) {
            Text("Transcript")
                .font(.custom("Avenir Next Condensed", size: 28))

            ScrollView {
                Text(model.transcriptText.isEmpty ? "Waiting for audio frames..." : model.transcriptText)
                    .font(.custom("Avenir Next", size: 21))
                    .foregroundStyle(Color(red: 0.10, green: 0.12, blue: 0.15))
                    .frame(maxWidth: .infinity, alignment: .topLeading)
                    .textSelection(.enabled)
            }
            .frame(maxWidth: .infinity, maxHeight: .infinity)
            .padding(18)
            .background(Color.white.opacity(0.82), in: RoundedRectangle(cornerRadius: 18, style: .continuous))

            if !model.errorMessage.isEmpty {
                Text(model.errorMessage)
                    .font(.custom("Avenir Next Demi Bold", size: 13))
                    .foregroundStyle(Color(red: 0.62, green: 0.20, blue: 0.22))
                    .padding(.horizontal, 4)
            }
        }
        .padding(22)
        .frame(maxWidth: .infinity, minHeight: 540)
        .background(cardBackground)
    }

    private var metricsPanel: some View {
        VStack(alignment: .leading, spacing: 18) {
            Text("Pipeline")
                .font(.custom("Avenir Next Condensed", size: 28))

            MetricRow(label: "Buffered Audio", value: String(format: "%.0f ms", model.bufferedAudioMs))
            MetricRow(label: "Inference", value: String(format: "%.0f ms", model.inferenceMs))
            MetricRow(label: "Window", value: model.lastWindowLabel)
            MetricRow(label: "Source", value: model.source.rawValue)
            MetricRow(label: "Language", value: model.language.isEmpty ? "auto" : model.language)

            Divider()
                .padding(.vertical, 2)

            Text("Recent Windows")
                .font(.custom("Avenir Next Demi Bold", size: 15))

            ScrollView {
                LazyVStack(alignment: .leading, spacing: 10) {
                    ForEach(model.recentEvents) { event in
                        VStack(alignment: .leading, spacing: 4) {
                            Text(String(format: "%.2fs - %.2fs", event.startMs / 1000.0, event.endMs / 1000.0))
                                .font(.custom("Menlo", size: 11))
                                .foregroundStyle(.secondary)

                            Text(event.text.isEmpty ? "silence" : event.text)
                                .font(.custom("Avenir Next", size: 13))
                                .foregroundStyle(Color(red: 0.12, green: 0.15, blue: 0.18))
                                .fixedSize(horizontal: false, vertical: true)
                        }
                        .padding(12)
                        .frame(maxWidth: .infinity, alignment: .leading)
                        .background(Color.white.opacity(0.75), in: RoundedRectangle(cornerRadius: 14, style: .continuous))
                    }
                }
            }
        }
        .padding(22)
        .frame(width: 320)
        .frame(minHeight: 540)
        .background(cardBackground)
    }

    private var cardBackground: some ShapeStyle {
        .thinMaterial
    }
}

private struct StatusChip: View {
    let title: String
    let detail: String

    var body: some View {
        VStack(alignment: .leading, spacing: 2) {
            Text(title.uppercased())
                .font(.custom("Menlo", size: 11))
                .foregroundStyle(.secondary)

            Text(detail)
                .font(.custom("Avenir Next Demi Bold", size: 13))
                .lineLimit(1)
        }
        .padding(.horizontal, 14)
        .padding(.vertical, 10)
        .background(Color.white.opacity(0.72), in: Capsule())
    }
}

private struct MetricRow: View {
    let label: String
    let value: String

    var body: some View {
        HStack {
            Text(label)
                .font(.custom("Menlo", size: 12))
                .foregroundStyle(.secondary)

            Spacer()

            Text(value)
                .font(.custom("Avenir Next Demi Bold", size: 14))
                .foregroundStyle(Color(red: 0.12, green: 0.15, blue: 0.18))
        }
    }
}
