#import <CoreAudioKit/CoreAudioKit.h>
#import "ResamplerAU.h"

// The extension's principal class. The system asks it for the audio unit.
// The DSP class is the shared AUv3Resampler.
@interface ResamplerMacExtensionPrincipal : AUViewController <AUAudioUnitFactory>
@end

@implementation ResamplerMacExtensionPrincipal

- (AUAudioUnit *)createAudioUnitWithComponentDescription:(AudioComponentDescription)desc error:(NSError **)error {
    return [[AUv3Resampler alloc] initWithComponentDescription:desc error:error];
}

@end
