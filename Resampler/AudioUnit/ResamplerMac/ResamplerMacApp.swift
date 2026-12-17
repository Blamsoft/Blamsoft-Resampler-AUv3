import SwiftUI

@main
struct ResamplerMacApp: App {
    var body: some Scene {
        WindowGroup {
            VStack(alignment: .leading, spacing: 12) {
                Text("Resampler Bitcrusher")
                    .font(.title)
                Text("This app installs the Resampler Audio Unit. Open it from Logic, GarageBand, or another Audio Unit host. The effect uses the same DSP as the iOS plug-in.")
                    .fixedSize(horizontal: false, vertical: true)
            }
            .padding(24)
            .frame(minWidth: 440, minHeight: 160)
        }
    }
}
