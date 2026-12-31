// Host-side checks for AUv3Resampler state save and restore.
//
// A fresh audio unit still has factory kernel defaults. Restore must apply the
// saved document, including documents written by 1.2.1 that have no
// resampler.parameters snapshot.

#import <AudioToolbox/AudioToolbox.h>
#import <Foundation/Foundation.h>
#import <ResamplerFramework/ResamplerAU.h>

#include <cmath>
#include <cstdio>

static int g_fails = 0;

static void expect(bool ok, const char* msg) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        g_fails++;
    }
}

static AudioComponentDescription resamplerDescription() {
    AudioComponentDescription desc = {0};
    desc.componentType = kAudioUnitType_Effect;
    desc.componentSubType = 'fltr';
    desc.componentManufacturer = 'bLam';
    return desc;
}

static AUv3Resampler* makeUnit() {
    NSError* error = nil;
    AUv3Resampler* unit = [[AUv3Resampler alloc] initWithComponentDescription:resamplerDescription()
                                                                     options:0
                                                                       error:&error];
    if (unit == nil) {
        std::fprintf(stderr, "FAIL: could not create AUv3Resampler (%s)\n",
                     error.localizedDescription.UTF8String);
        g_fails++;
    }
    return unit;
}

static AUParameter* parameterNamed(AUv3Resampler* unit, NSString* identifier) {
    for (AUParameter* param in unit.parameterTree.allParameters) {
        if ([param.identifier isEqualToString:identifier]) {
            return param;
        }
    }
    return nil;
}

static void setParam(AUv3Resampler* unit, NSString* identifier, float value) {
    AUParameter* param = parameterNamed(unit, identifier);
    expect(param != nil, "parameter exists");
    [param setValue:value];
}

static float getParam(AUv3Resampler* unit, NSString* identifier) {
    AUParameter* param = parameterNamed(unit, identifier);
    expect(param != nil, "parameter exists");
    return param.value;
}

static void expectNear(float actual, float expected, const char* msg) {
    expect(std::fabs(actual - expected) < 0.001f, msg);
    if (std::fabs(actual - expected) >= 0.001f) {
        std::fprintf(stderr, "  got %.4f expected %.4f\n", actual, expected);
    }
}

static void applySavedSettings(AUv3Resampler* unit) {
    setParam(unit, @"downsampler_mode", 2);
    setParam(unit, @"quantizer_mode", 1);
    setParam(unit, @"upsampler_mode", 1);
    setParam(unit, @"routing_mode", 2);
    setParam(unit, @"downsampler_quality", 3);
    setParam(unit, @"quantizer_algorithm", 4);
    setParam(unit, @"upsampler_quality", 5);
    setParam(unit, @"rate", 2200);
    setParam(unit, @"depth", 4);
    setParam(unit, @"mix", 35);
}

static void expectSavedSettings(AUv3Resampler* unit, const char* prefix) {
    char msg[128];
    std::snprintf(msg, sizeof(msg), "%s downsampler_mode", prefix);
    expectNear(getParam(unit, @"downsampler_mode"), 2, msg);
    std::snprintf(msg, sizeof(msg), "%s quantizer_mode", prefix);
    expectNear(getParam(unit, @"quantizer_mode"), 1, msg);
    std::snprintf(msg, sizeof(msg), "%s upsampler_mode", prefix);
    expectNear(getParam(unit, @"upsampler_mode"), 1, msg);
    std::snprintf(msg, sizeof(msg), "%s routing_mode", prefix);
    expectNear(getParam(unit, @"routing_mode"), 2, msg);
    std::snprintf(msg, sizeof(msg), "%s downsampler_quality", prefix);
    expectNear(getParam(unit, @"downsampler_quality"), 3, msg);
    std::snprintf(msg, sizeof(msg), "%s quantizer_algorithm", prefix);
    expectNear(getParam(unit, @"quantizer_algorithm"), 4, msg);
    std::snprintf(msg, sizeof(msg), "%s upsampler_quality", prefix);
    expectNear(getParam(unit, @"upsampler_quality"), 5, msg);
    std::snprintf(msg, sizeof(msg), "%s rate", prefix);
    expectNear(getParam(unit, @"rate"), 2200, msg);
    std::snprintf(msg, sizeof(msg), "%s depth", prefix);
    expectNear(getParam(unit, @"depth"), 4, msg);
    std::snprintf(msg, sizeof(msg), "%s mix", prefix);
    expectNear(getParam(unit, @"mix"), 35, msg);
}

static void testSnapshotRoundTrip() {
    AUv3Resampler* source = makeUnit();
    applySavedSettings(source);
    NSDictionary* state = source.fullState;
    expect([state[@"resampler.parameters"] isKindOfClass:[NSDictionary class]],
           "fullState stores a parameter snapshot");

    AUv3Resampler* restored = makeUnit();
    expectNear(getParam(restored, @"mix"), 100, "fresh unit starts at the factory mix");
    restored.fullState = state;
    expectSavedSettings(restored, "snapshot restore");
}

static void testDocumentRoundTrip() {
    AUv3Resampler* source = makeUnit();
    applySavedSettings(source);
    NSDictionary* state = source.fullStateForDocument;
    expect([state[@"resampler.parameters"] isKindOfClass:[NSDictionary class]],
           "fullStateForDocument stores a parameter snapshot");

    AUv3Resampler* restored = makeUnit();
    restored.fullStateForDocument = state;
    expectSavedSettings(restored, "document restore");
}

static void testLegacyStateWithoutSnapshot() {
    AUv3Resampler* source = makeUnit();
    applySavedSettings(source);
    NSMutableDictionary* legacy = [source.fullState mutableCopy];
    [legacy removeObjectForKey:@"resampler.parameters"];
    expect(legacy[@"resampler.parameters"] == nil, "legacy document has no snapshot");

    AUv3Resampler* restored = makeUnit();
    restored.fullState = legacy;
    expectSavedSettings(restored, "legacy restore");
}

int main() {
    @autoreleasepool {
        testSnapshotRoundTrip();
        testDocumentRoundTrip();
        testLegacyStateWithoutSnapshot();
        if (g_fails) {
            std::fprintf(stderr, "%d state restore checks failed\n", g_fails);
            return 1;
        }
        std::printf("all state restore checks passed\n");
        return 0;
    }
}
