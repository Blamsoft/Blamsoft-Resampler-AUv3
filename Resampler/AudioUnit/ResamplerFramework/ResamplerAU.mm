/*
	Copyright (C) 2015 Apple Inc. All Rights Reserved.
	See LICENSE.txt for this sample’s licensing information
	
	Abstract:
	An AUAudioUnit subclass. Illustrates parameter management and rendering, including in-place processing and buffer management.
*/

#import "ResamplerAU.h"
#import <AVFoundation/AVFoundation.h>
#import "ResamplerDSPKernel.hpp"
#import "BufferedAudioBus.hpp"

@interface AUv3Resampler ()

@property AUAudioUnitBus *outputBus;
@property AUAudioUnitBusArray *inputBusArray;
@property AUAudioUnitBusArray *outputBusArray;

@property (nonatomic, readwrite) AUParameterTree *parameterTree;

@end


@implementation AUv3Resampler {
	// C++ members need to be ivars; they would be copied on access if they were properties.
    ResamplerDSPKernel _kernel;

    BufferedInputBus _inputBus;
}
@synthesize parameterTree = _parameterTree;

- (instancetype)initWithComponentDescription:(AudioComponentDescription)componentDescription options:(AudioComponentInstantiationOptions)options error:(NSError **)outError {
    self = [super initWithComponentDescription:componentDescription options:options error:outError];

    if (self == nil) {
    	return nil;
    }
	
	// Initialize a default format for the busses.
    AVAudioFormat *defaultFormat = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:44100. channels:2];

	// Create a DSP kernel to handle the signal processing.
	_kernel.init(defaultFormat.channelCount, defaultFormat.sampleRate);
    
    // Create AUParameters
    
    // Mode Boxes
    AUParameter *downsamplerModeParam = [AUParameterTree createParameterWithIdentifier:@"downsampler_mode"
                                                                                  name:@"Downsampler Mode"
                                                                               address:ResamplerParamDownsamplerMode
                                                                                   min:0
                                                                                   max:2
                                                                                  unit:kAudioUnitParameterUnit_Indexed
                                                                              unitName:nil
                                                                                 flags:0 | kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable
                                                                          valueStrings:@[@"Classic", @"Modern", @"Off"]
                                                                   dependentParameters:nil];
    AUParameter *quantizerModeParam = [AUParameterTree createParameterWithIdentifier:@"quantizer_mode"
                                                                                  name:@"Quantizer Mode"
                                                                               address:ResamplerParamQuantizerMode
                                                                                   min:0
                                                                                   max:2
                                                                                  unit:kAudioUnitParameterUnit_Indexed
                                                                              unitName:nil
                                                                                 flags:0 | kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable
                                                                          valueStrings:@[@"Scrunch", @"Scatter", @"Off"]
                                                                   dependentParameters:nil];
    AUParameter *upsamplerModeParam = [AUParameterTree createParameterWithIdentifier:@"upsampler_mode"
                                                                                name:@"Upsampler Mode"
                                                                             address:ResamplerParamUpsamplerMode
                                                                                 min:0
                                                                                 max:1
                                                                                unit:kAudioUnitParameterUnit_Indexed
                                                                            unitName:nil
                                                                               flags:0 | kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable
                                                                        valueStrings:@[@"Classic", @"Modern"]
                                                                 dependentParameters:nil];
    AUParameter *routingModeParam = [AUParameterTree createParameterWithIdentifier:@"routing_mode"
                                                                                name:@"Routing Mode"
                                                                             address:ResamplerParamRoutingMode
                                                                                 min:0
                                                                                 max:2
                                                                                unit:kAudioUnitParameterUnit_Indexed
                                                                            unitName:nil
                                                                               flags:0 | kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable
                                                                        valueStrings:@[@"Q→D→U", @"D→Q→U", @"D→U→Q"]
                                                                 dependentParameters:nil];
    
    // Linear Sliders
    AUParameter *downsamplerQualityParam = [AUParameterTree createParameterWithIdentifier:@"downsampler_quality"
                                                                                     name:@"Downsampler Quality"
                                                                                  address:ResamplerParamDownsamplerQuality
                                                                                      min:0
                                                                                      max:5
                                                                                     unit:kAudioUnitParameterUnit_Indexed
                                                                                 unitName:nil
                                                                                    flags:0 | kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable
                                                                             valueStrings:@[@"0", @"1", @"2", @"3", @"4", @"5"]
                                                                      dependentParameters:nil];
    AUParameter *quantizerAlgorithmParam = [AUParameterTree createParameterWithIdentifier:@"quantizer_algorithm"
                                                                                     name:@"Quantizer Algorithm"
                                                                                  address:ResamplerParamQuantizerAlgorithm
                                                                                      min:0
                                                                                      max:5
                                                                                     unit:kAudioUnitParameterUnit_Indexed
                                                                                 unitName:nil
                                                                                    flags:0 | kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable
                                                                             valueStrings:@[@"0", @"1", @"2", @"3", @"4", @"5"]
                                                                      dependentParameters:nil];
    AUParameter *upsamplerQualityParam = [AUParameterTree createParameterWithIdentifier:@"upsampler_quality"
                                                                                     name:@"Upsampler Quality"
                                                                                  address:ResamplerParamUpsamplerQuality
                                                                                      min:0
                                                                                      max:5
                                                                                     unit:kAudioUnitParameterUnit_Indexed
                                                                                 unitName:nil
                                                                                    flags:0 | kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable
                                                                             valueStrings:@[@"0", @"1", @"2", @"3", @"4", @"5"]
                                                                      dependentParameters:nil];
    
    // Knobs
    AUParameter *rateParam = [AUParameterTree createParameterWithIdentifier:@"rate"
                                                                      name:@"Rate"
                                                                   address:ResamplerParamRate
                                                                       min:100.0
                                                                       max:44100.0
                                                                      unit:kAudioUnitParameterUnit_Hertz
                                                                  unitName:nil
                                                                     flags:kAudioUnitParameterFlag_DisplayLogarithmic | kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable
                                                              valueStrings:nil
                                                       dependentParameters:nil];
    AUParameter *depthParam = [AUParameterTree createParameterWithIdentifier:@"depth"
                                                                       name:@"Depth"
                                                                    address:ResamplerParamDepth
                                                                        min:2.5
                                                                        max:16.0
                                                                       unit:kAudioUnitParameterUnit_Generic
                                                                   unitName:@"Bits"
                                                                      flags:kAudioUnitParameterFlag_DisplayLogarithmic | kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable
                                                               valueStrings:nil
                                                        dependentParameters:nil];
    AUParameter *mixParam = [AUParameterTree createParameterWithIdentifier:@"mix"
                                                                      name:@"Mix"
                                                                   address:ResamplerParamMix
                                                                       min:0.0
                                                                       max:100.0
                                                                      unit:kAudioUnitParameterUnit_Percent
                                                                  unitName:nil
                                                                     flags:0 | kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable
                                                              valueStrings:nil
                                                       dependentParameters:nil];
    
    
    // Initialize the parameter values.
    downsamplerModeParam.value = 0;
    quantizerModeParam.value = 0;
    upsamplerModeParam.value = 0;
    routingModeParam.value = 1;
    downsamplerQualityParam.value = 0;
    quantizerAlgorithmParam.value = 0;
    upsamplerQualityParam.value = 0;
    rateParam.value = 8000;
    depthParam.value = 8;
    mixParam.value = 100;
	
    _kernel.setParameter(ResamplerParamDownsamplerMode, downsamplerModeParam.value);
    _kernel.setParameter(ResamplerParamQuantizerMode, quantizerModeParam.value);
    _kernel.setParameter(ResamplerParamUpsamplerMode, upsamplerModeParam.value);
    _kernel.setParameter(ResamplerParamRoutingMode, routingModeParam.value);
    _kernel.setParameter(ResamplerParamDownsamplerQuality, downsamplerQualityParam.value);
    _kernel.setParameter(ResamplerParamQuantizerAlgorithm, quantizerAlgorithmParam.value);
    _kernel.setParameter(ResamplerParamUpsamplerQuality, upsamplerQualityParam.value);
    _kernel.setParameter(ResamplerParamRate, rateParam.value);
    _kernel.setParameter(ResamplerParamDepth, depthParam.value);
    _kernel.setParameter(ResamplerParamMix, mixParam.value);
	
	// Create the parameter tree.
    _parameterTree = [AUParameterTree createTreeWithChildren:@[
           downsamplerModeParam,
           quantizerModeParam,
           upsamplerModeParam,
           routingModeParam,
           downsamplerQualityParam,
           quantizerAlgorithmParam,
           upsamplerQualityParam,
           rateParam,
           depthParam,
           mixParam,
	]];

    // Make a local pointer to the kernel to avoid capturing self.
    __block ResamplerDSPKernel *dspKernel = &_kernel;
    
    // implementorValueProvider is called when the value needs to be refreshed.
    _parameterTree.implementorValueProvider = ^(AUParameter *param) {
        return dspKernel->getParameter(param.address);
    };
    
    // implementorValueObserver is called when a parameter changes value.
    _parameterTree.implementorValueObserver = ^(AUParameter *param, AUValue value) {
        dspKernel->setParameter(param.address, value);
    };
    
    // A function to provide string representations of parameter values.
    _parameterTree.implementorStringFromValueCallback = ^(AUParameter *param, const AUValue *__nullable valuePtr) {
        AUValue value = valuePtr == nil ? param.value : *valuePtr;
        
        //switch (param.address) {
        return [NSString stringWithFormat:@"%.2f", value];
        //}
    };
    
	// Create the input and output busses.
	_inputBus.init(defaultFormat, 8);
    _outputBus = [[AUAudioUnitBus alloc] initWithFormat:defaultFormat error:nil];

	// Create the input and output bus arrays.
	_inputBusArray  = [[AUAudioUnitBusArray alloc] initWithAudioUnit:self busType:AUAudioUnitBusTypeInput  busses: @[_inputBus.bus]];
	_outputBusArray = [[AUAudioUnitBusArray alloc] initWithAudioUnit:self busType:AUAudioUnitBusTypeOutput busses: @[_outputBus]];

	self.maximumFramesToRender = 512;
    _kernel.maximumFramesToRender = self.maximumFramesToRender;
	
	return self;
}

static NSString * const kResamplerParametersKey = @"resampler.parameters";

// Parameter-tree restore reads values through implementorValueProvider, which
// returns the kernel. On a fresh load the kernel still has the factory
// defaults, so writing those values back erases the document the host just
// restored. Snapshots below are the kernel goals captured at save time, and
// restore writes them with setValue: (the observer updates the kernel) instead
// of reading param.value.
- (NSDictionary<NSString *, NSNumber *> *)resampler_parameterSnapshot {
    NSMutableDictionary<NSString *, NSNumber *> *snapshot = [NSMutableDictionary dictionary];
    for (AUParameter *param in _parameterTree.allParameters) {
        snapshot[param.identifier] = @(_kernel.getParameter(param.address));
    }
    return snapshot;
}

- (void)resampler_applySnapshot:(NSDictionary *)snapshot {
    for (AUParameter *param in _parameterTree.allParameters) {
        id value = snapshot[param.identifier];
        if ([value isKindOfClass:[NSNumber class]]) {
            [param setValue:[(NSNumber *)value floatValue]];
        }
    }
}

- (void)resampler_syncKernelFromStoredValues {
    AUImplementorValueProvider provider = _parameterTree.implementorValueProvider;
    _parameterTree.implementorValueProvider = nil;
    for (AUParameter *param in _parameterTree.allParameters) {
        [param setValue:param.value];
    }
    _parameterTree.implementorValueProvider = provider;
}

- (NSDictionary<NSString *, id> *)resampler_annotatedState:(NSDictionary<NSString *, id> *)state {
    NSMutableDictionary<NSString *, id> *annotated = state ? [state mutableCopy] : [NSMutableDictionary dictionary];
    annotated[kResamplerParametersKey] = [self resampler_parameterSnapshot];
    return annotated;
}

- (void)resampler_restoreState:(NSDictionary<NSString *, id> *)fullState document:(BOOL)document {
    if (document) {
        [super setFullStateForDocument:fullState];
    } else {
        [super setFullState:fullState];
    }
    id snapshot = fullState[kResamplerParametersKey];
    if ([snapshot isKindOfClass:[NSDictionary class]]) {
        [self resampler_applySnapshot:snapshot];
    } else {
        // Documents saved by 1.2.1 and earlier have only the parameter-tree archive.
        [self resampler_syncKernelFromStoredValues];
    }
}

#pragma mark - AUAudioUnit Overrides

- (NSDictionary<NSString *,id> *)fullState {
    return [self resampler_annotatedState:[super fullState]];
}

- (NSDictionary<NSString *,id> *)fullStateForDocument {
    return [self resampler_annotatedState:[super fullStateForDocument]];
}

- (void)setFullState:(NSDictionary<NSString *,id> *)fullState {
    [self resampler_restoreState:fullState document:NO];
}

- (void)setFullStateForDocument:(NSDictionary<NSString *,id> *)fullStateForDocument {
    [self resampler_restoreState:fullStateForDocument document:YES];
}

- (AUAudioUnitBusArray *)inputBusses {
    return _inputBusArray;
}

- (AUAudioUnitBusArray *)outputBusses {
    return _outputBusArray;
}

- (NSArray<NSNumber *> *)channelCapabilities {
    // Stereo in, stereo out. The DSP reads a left and a right buffer.
    return @[@2, @2];
}

- (BOOL)allocateRenderResourcesAndReturnError:(NSError **)outError {
	if (![super allocateRenderResourcesAndReturnError:outError]) {
		return NO;
	}
	
    if (self.outputBus.format.channelCount != _inputBus.bus.format.channelCount) {
        if (outError) {
            *outError = [NSError errorWithDomain:NSOSStatusErrorDomain code:kAudioUnitErr_FailedInitialization userInfo:nil];
        }
        // Notify superclass that initialization was not successful
        self.renderResourcesAllocated = NO;
        
        return NO;
    }
	
	_inputBus.allocateRenderResources(self.maximumFramesToRender);
	
	_kernel.maximumFramesToRender = self.maximumFramesToRender;
	_kernel.init(self.outputBus.format.channelCount, self.outputBus.format.sampleRate);
	_kernel.reset();
	
	/*	
		While rendering, we want to schedule all parameter changes. Setting them 
        off the render thread is not thread safe.
	*/
    
    // BUG in scheduleParameterBlock
	//__block AUScheduleParameterBlock scheduleParameter = self.scheduleParameterBlock;
	
	// Ramp over 20 milliseconds.
	//__block AUAudioFrameCount rampTime = AUAudioFrameCount(0.02 * self.outputBus.format.sampleRate);
	
	//self.parameterTree.implementorValueObserver = ^(AUParameter *param, AUValue value) {
	//	scheduleParameter(AUEventSampleTimeImmediate, rampTime, param.address, value);
	//};
	
	return YES;
}
	
- (void)deallocateRenderResources {
	[super deallocateRenderResources];
	
	_inputBus.deallocateRenderResources();
	
	// Make a local pointer to the kernel to avoid capturing self.
	__block ResamplerDSPKernel *filterKernel = &_kernel;

	// Go back to setting parameters instead of scheduling them.
	self.parameterTree.implementorValueObserver = ^(AUParameter *param, AUValue value) {
		filterKernel->setParameter(param.address, value);
	};
}
	
- (AUInternalRenderBlock)internalRenderBlock {
	/*
		Capture in locals to avoid ObjC member lookups. If "self" is captured in
        render, we're doing it wrong.
	*/
	__block ResamplerDSPKernel *state = &_kernel;
	__block BufferedInputBus *input = &_inputBus;
    
    return ^AUAudioUnitStatus(
			 AudioUnitRenderActionFlags *actionFlags,
			 const AudioTimeStamp       *timestamp,
			 AVAudioFrameCount           frameCount,
			 NSInteger                   outputBusNumber,
			 AudioBufferList            *outputData,
			 const AURenderEvent        *realtimeEventListHead,
			 AURenderPullInputBlock      pullInputBlock) {
		if (frameCount > state->maximumFramesToRender) {
			return kAudioUnitErr_TooManyFramesToProcess;
		}

		AudioUnitRenderActionFlags pullFlags = 0;

		AUAudioUnitStatus err = input->pullInput(&pullFlags, timestamp, frameCount, 0, pullInputBlock);
		
        if (err != 0) {
			return err;
		}
		
		AudioBufferList *inAudioBufferList = input->mutableAudioBufferList;
		
		/* 
			If the caller passed non-nil output pointers, use those. Otherwise,     
            process in-place in the input buffer. If your algorithm cannot process 
            in-place, then you will need to preallocate an output buffer and use 
            it here.
		*/
		AudioBufferList *outAudioBufferList = outputData;
		if (outAudioBufferList->mBuffers[0].mData == nullptr) {
			for (UInt32 i = 0; i < outAudioBufferList->mNumberBuffers; ++i) {
				outAudioBufferList->mBuffers[i].mData = inAudioBufferList->mBuffers[i].mData;
			}
		}
		
		state->setBuffers(inAudioBufferList, outAudioBufferList);
		state->processWithEvents(timestamp, frameCount, realtimeEventListHead);

		return noErr;
	};
}
@end


