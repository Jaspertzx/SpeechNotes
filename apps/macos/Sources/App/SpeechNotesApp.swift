import SwiftUI

@main
struct SpeechNotesApp: App {
    @State private var model = AppModel()

    var body: some Scene {
        WindowGroup("SpeechNotes") {
            MainView(model: model)
                .frame(minWidth: 1120, minHeight: 760)
        }
        .windowResizability(.contentSize)
    }
}
