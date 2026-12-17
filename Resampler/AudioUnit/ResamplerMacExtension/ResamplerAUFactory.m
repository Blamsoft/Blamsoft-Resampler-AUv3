#import <Foundation/Foundation.h>
#import <AudioToolbox/AudioToolbox.h>
#import "ResamplerAU.h"

// NSExtensionPrincipalClass. The Audio Unit itself is created by ResamplerAUFactory.
@interface ResamplerMacExtensionPrincipal : NSObject
@end

@implementation ResamplerMacExtensionPrincipal
@end

// Looked up by name from the extension's AudioComponents dictionary.
// The DSP class lives in the shared framework; this is only the registration entry.
__attribute__((visibility("default"), used, ns_returns_retained))
AUAudioUnit *ResamplerAUFactory(const AudioComponentDescription *desc) {
    return [[AUv3Resampler alloc] initWithComponentDescription:*desc error:nil];
}
