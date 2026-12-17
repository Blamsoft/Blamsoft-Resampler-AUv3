# Resampler Bitcrusher (iOS AUv3)

Source code for **Resampler Bitcrusher**, an iOS Audio Unit v3 (effect) app by [Blamsoft, Inc.](https://blamsoft.com), released under the MIT license.

Resampler is Blamsoft's bitcrusher/resampler effect as an Audio Unit v3 extension for iOS.

- Audio Unit component (type / subtype / manufacturer, from `Resampler/AudioUnit/ResamplerAppExtension/Info.plist`): `aufx / fltr / bLam`
- Bundle IDs: `com.blamsoft.*` (see the Xcode project)
- Marketing version in the Xcode project: `1.2.1`

## License

Blamsoft's code in this repository is released under the [MIT License](LICENSE). The Blamsoft name and logos are trademarks of Blamsoft, Inc.; the license covers the code, not the trademarks.

### Third-party code and notices
- Several files come from Apple's **AudioUnitV3Example** sample code (for example the `AUv3Host` app, `Utility/SimplePlayEngine.swift`, `DSPKernel.hpp/.mm`, `BufferedAudioBus.hpp` and `ParameterRamper.hpp`). They are used under Apple's sample code license, which is kept in `Resampler/AudioUnit/LICENSE.txt` together with Apple's original `Resampler/AudioUnit/README.md`. The MIT license in this repository covers Blamsoft's own code; Apple's notice applies to Apple's code.
- `JukeboxTypes.h` in this project is a small Blamsoft-written header (a few typedefs, "Created by Andrew John Best") so the DSP code shared with the Rack Extension compiles without the Reason SDK. It is not a Reason Studios SDK file.
- `CircularSlider.swift` (the rotary knob control in the framework) is third-party tutorial code by Yari D'areglia (based on his "BWCircularSlider" tutorial). It is **not covered by the MIT license** in this repository and keeps its original notice ("Copyright (c) 2014 Yari D'areglia. All rights reserved."), which is left unchanged in the file.
- `ResamplerFramework/kiss_fft.c`, `kiss_fft.h` and `_kiss_fft_guts.h` are **KISS FFT** by Mark Borgerding (BSD license). Their copyright and license notices are kept in the files.

## Repository layout

The layout mirrors Blamsoft's internal source tree, so the relative paths inside the Xcode project keep working.

```
Resampler/AudioUnit/Resampler.xcodeproj   Xcode project (iOS app, iOS extension, shared DSP, macOS app, macOS extension)
Resampler/AudioUnit/ResamplerApp/            containing iOS app (includes the PDF user manual)
Resampler/AudioUnit/ResamplerAppExtension/   the iOS Audio Unit app extension
Resampler/AudioUnit/ResamplerFramework/   shared Audio Unit, DSP kernel and DSP code (iOS and macOS compile these same files)
Resampler/AudioUnit/ResamplerMac/            native macOS app that contains the Audio Unit
Resampler/AudioUnit/ResamplerMacExtension/   macOS Audio Unit extension (factory only; DSP stays in the shared sources)
Resampler/AudioUnit/AUv3Host/            Apple's sample Audio Unit host, used for testing
Resampler/AudioUnit/Utility/             SimplePlayEngine (Apple sample code)
```

## Building

No proprietary SDK is needed: the project uses only Apple's iOS SDK (AudioToolbox, AVFoundation, CoreAudioKit, UIKit).

1. Open `Resampler/AudioUnit/Resampler.xcodeproj` in Xcode on a Mac.
2. In Signing & Capabilities, choose your own development team for each target (the original team ID was removed), and change the `com.blamsoft.*` bundle IDs if you will sign the app yourself.
3. Build and run the **ResamplerApp** scheme on an iOS device or simulator. The app registers the Audio Unit; hosts such as GarageBand, AUM or the included AUv3Host can then load it.
4. Build the **ResamplerMac** scheme for My Mac. It is a native macOS app (not Mac Catalyst) with bundle ID `com.blamsoft.ResamplerMac`. The Audio Unit extension is `com.blamsoft.ResamplerMac.AppExtension`. Both compile the same DSP and kernel sources as the iOS plug-in. The component type / subtype / manufacturer stays `aufx / fltr / bLam`.

The iOS deployment target is 12.0 and the macOS deployment target is 12.0, so a current Xcode may ask to update project settings.

## What is not in this repository

- The demo player loads `electric_guitar.wav` (see `Utility/SimplePlayEngine.swift`); that file is not in Blamsoft's source tree for this app. Add any short audio file with that name to the app targets.
- Code signing settings: the Apple developer team ID was removed from the Xcode project. Set your own team in Xcode (Signing & Capabilities) before building for a device.
- Personal Xcode user data (`xcuserdata`), source art (Illustrator/Photoshop files), App Store marketing images, demo songs and business documents.

## Support and contributions

This code is published as-is, without warranty (see [LICENSE](LICENSE)). Questions: https://blamsoft.com
