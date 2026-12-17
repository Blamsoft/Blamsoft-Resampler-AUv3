/*
	<samplecode>
		<abstract>
			A DSPKernel subclass implementing the realtime signal processing portion of the Resampler audio unit.
		</abstract>
	</samplecode>
*/

#ifndef FilterDSPKernel_hpp
#define FilterDSPKernel_hpp

#include "JukeboxTypes.h"
#include "properties.h"
#include "outputs.h"
#include "dsp.h"
#include "DSPKernel.hpp"
#include "ParameterRamper.hpp"

static inline float convertBadValuesToZero(float x) {
	/*
		Eliminate denormals, not-a-numbers, and infinities.
		Denormals will fail the first test (absx > 1e-15), infinities will fail 
        the second test (absx < 1e15), and NaNs will fail both tests. Zero will
        also fail both tests, but since it will get set to zero that is OK.
	*/
		
	float absx = fabs(x);

    if (absx > 1e-15 && absx < 1e15) {
		return x;
	}

    return 0.0;
}

enum {
    ResamplerParamDownsamplerMode = 0,
    ResamplerParamQuantizerMode,
    ResamplerParamUpsamplerMode,
    ResamplerParamRoutingMode,
    ResamplerParamDownsamplerQuality,
    ResamplerParamQuantizerAlgorithm,
    ResamplerParamUpsamplerQuality,
    ResamplerParamRate,
    ResamplerParamDepth,
    ResamplerParamMix,
};

static inline double squared(double x) {
    return x * x;
}

/*
	ResamplerDSPKernel
	Performs our filter signal processing.
	As a non-ObjC class, this is safe to use from render thread.
*/
class ResamplerDSPKernel : public DSPKernel {
public:
    // MARK: Types
	struct FilterState {
		float x1 = 0.0;
		float x2 = 0.0;
		float y1 = 0.0;
		float y2 = 0.0;
		
		void clear() {
			x1 = 0.0;
			x2 = 0.0;
			y1 = 0.0;
			y2 = 0.0;
		}

		void convertBadStateValuesToZero() {
			/*
				These filters work by feedback. If an infinity or NaN should come 
                into the filter input, the feedback variables can become infinity 
                or NaN which will cause the filter to stop operating. This function
                clears out any bad numbers in the feedback variables.
			*/
			x1 = convertBadValuesToZero(x1);
			x2 = convertBadValuesToZero(x2);
			y1 = convertBadValuesToZero(y1);
			y2 = convertBadValuesToZero(y2);
		}
	};
	
    // MARK: Member Functions

    ResamplerDSPKernel() {
        properties = new data_t();
        properties_prev = new data_t();
        outputs = new outputs_t();
        outputs_prev = new outputs_t();
        state = new dsp_t(properties, outputs);
        state_prev = new dsp_t(properties_prev, outputs_prev);
        cross_fader = 1.0f;
    }

    ~ResamplerDSPKernel() {
        delete properties;
        delete properties_prev;
        delete outputs;
        delete outputs_prev;
        delete state;
        delete state_prev;
    }
	
	void init(int channelCount, double inSampleRate) {
		sampleRate = float(inSampleRate);
		nyquist = 0.5 * sampleRate;
		inverseNyquist = 1.0 / nyquist;
	}
	
	void reset() {
        state->reset();
        state_prev->reset();
        staged = 0;
        pendRead = 0;
        pendWrite = 0;
        pendCount = 0;
	}
	
	void setParameter(AUParameterAddress address, AUValue value) {
        switch (address) {
            case ResamplerParamDownsamplerMode:
                downsamplerModeValue = value;
                break;
            case ResamplerParamQuantizerMode:
                quantizerModeValue = value;
                break;
            case ResamplerParamUpsamplerMode:
                upsamplerModeValue = value;
                break;
            case ResamplerParamRoutingMode:
                routingModeValue = value;
                break;
            case ResamplerParamDownsamplerQuality:
                downsamplerQualityValue = value;
                break;
            case ResamplerParamQuantizerAlgorithm:
                quantizerAlgorithmValue = value;
                break;
            case ResamplerParamUpsamplerQuality:
                upsamplerQualityValue = value;
                break;
            case ResamplerParamRate:
                rateRamper.set(value);
                break;
            case ResamplerParamDepth:
                depthRamper.set(value);
                break;
            case ResamplerParamMix:
                mixRamper.set(value);
                break;
        }
	}

	AUValue getParameter(AUParameterAddress address) {
        // Return the goal. It is not thread safe to return the ramping value.
        switch (address) {
            case ResamplerParamDownsamplerMode:
                return downsamplerModeValue;
            case ResamplerParamQuantizerMode:
                return quantizerModeValue ;
            case ResamplerParamUpsamplerMode:
                return upsamplerModeValue;
            case ResamplerParamRoutingMode:
                return routingModeValue;
            case ResamplerParamDownsamplerQuality:
                return downsamplerQualityValue;
            case ResamplerParamQuantizerAlgorithm:
                return quantizerAlgorithmValue;
            case ResamplerParamUpsamplerQuality:
                return upsamplerQualityValue;
            case ResamplerParamRate:
                return rateRamper.goal();
            case ResamplerParamDepth:
                return depthRamper.goal();
            case ResamplerParamMix:
                return mixRamper.goal();
			default:
                return 0.0f;
        }
	}

	void startRamp(AUParameterAddress address, AUValue value, AUAudioFrameCount duration) override {
        switch (address) {
            case ResamplerParamDownsamplerMode:
                downsamplerModeValue = value;
                break;
            case ResamplerParamQuantizerMode:
                quantizerModeValue = value;
                break;
            case ResamplerParamUpsamplerMode:
                upsamplerModeValue = value;
                break;
            case ResamplerParamRoutingMode:
                routingModeValue = value;
                break;
            case ResamplerParamDownsamplerQuality:
                downsamplerQualityValue = value;
                break;
            case ResamplerParamQuantizerAlgorithm:
                quantizerAlgorithmValue = value;
                break;
            case ResamplerParamUpsamplerQuality:
                upsamplerQualityValue = value;
                break;
            case ResamplerParamRate:
                rateRamper.startRamp(value, duration);
                break;
            case ResamplerParamDepth:
                depthRamper.startRamp(value, duration);
                break;
            case ResamplerParamMix:
                mixRamper.startRamp(value, duration);
                break;
		}
	}
	
	void setBuffers(AudioBufferList* inBufferList, AudioBufferList* outBufferList) {
		inBufferListPtr = inBufferList;
		outBufferListPtr = outBufferList;
	}
	
	void process(AUAudioFrameCount frameCount, AUAudioFrameCount bufferOffset) override {
        if (!beginRender(frameCount)) {
            return;
        }
        consume(frameCount, bufferOffset, nullptr, 0);
        emit(frameCount, bufferOffset);
    }

    void processWithEvents(AudioTimeStamp const* timestamp, AUAudioFrameCount frameCount, AURenderEvent const* events) override {
        if (!beginRender(frameCount)) {
            return;
        }
        // Parameter events used to split this render into partial process() calls.
        // Those splits were not multiples of 64, so the kernel read past the input
        // and fed the fixed-size DSP a torn batch. Events are applied on the sample
        // they are stamped on, and the DSP still sees whole 64-sample batches.
        AUEventSampleTime timeBase = timestamp ? (AUEventSampleTime)timestamp->mSampleTime : 0;
        consume(frameCount, 0, events, timeBase);
        emit(frameCount, 0);
    }

private:
    bool beginRender(AUAudioFrameCount frameCount) {
        if (frameCount > maximumFramesToRender || frameCount > kOutputCapacity) {
            exceededMaximumFrames = true;
            return false;
        }
        exceededMaximumFrames = false;
        return true;
    }

    void updateModeCrossfade() {
        int downsampler_mode = downsamplerModeValue;
        int quantizer_mode = quantizerModeValue;
        int upsampler_mode = upsamplerModeValue;
        int routing_mode = routingModeValue;
        int downsampler_quality = downsamplerQualityValue;
        int quantizer_algorithm = quantizerAlgorithmValue;
        int upsampler_quality = upsamplerQualityValue;
        if (downsampler_mode != downsampler_mode_prev || quantizer_mode != quantizer_mode_prev || upsampler_mode != upsampler_mode_prev || routing_mode != routing_mode_prev || downsampler_quality != downsampler_quality_prev || quantizer_algorithm != quantizer_algorithm_prev || upsampler_quality != upsampler_quality_prev) {
            cross_fader = 0;
            data_t *properties_swap = properties;
            properties = properties_prev;
            properties_prev = properties_swap;
            outputs_t *outputs_swap = outputs;
            outputs = outputs_prev;
            outputs_prev = outputs_swap;
            dsp_t *state_swap = state;
            state = state_prev;
            state_prev = state_swap;
        }
        downsampler_mode_prev = downsampler_mode;
        quantizer_mode_prev = quantizer_mode;
        upsampler_mode_prev = upsampler_mode;
        routing_mode_prev = routing_mode;
        downsampler_quality_prev = downsampler_quality;
        quantizer_algorithm_prev = quantizer_algorithm;
        upsampler_quality_prev = upsampler_quality;
    }

    void applyEvent(AURenderEvent const* event) {
        switch (event->head.eventType) {
            case AURenderEventParameter:
            case AURenderEventParameterRamp: {
                AUParameterEvent const& paramEvent = event->parameter;
                startRamp(paramEvent.parameterAddress, paramEvent.value, paramEvent.rampDurationSampleFrames);
                break;
            }
            default:
                break;
        }
    }

    void consume(AUAudioFrameCount frameCount, AUAudioFrameCount bufferOffset, AURenderEvent const* events, AUEventSampleTime timeBase) {
        updateModeCrossfade();
        float* inL = (float*)inBufferListPtr->mBuffers[0].mData + bufferOffset;
        float* inR = inL;
        if (inBufferListPtr->mNumberBuffers > 1 && inBufferListPtr->mBuffers[1].mData != nullptr) {
            inR = (float*)inBufferListPtr->mBuffers[1].mData + bufferOffset;
        }
        AURenderEvent const* ev = events;
        double rate_value = batchRate;
        double depth_value = batchDepth;
        double mix = batchMix;
        for (AUAudioFrameCount i = 0; i < frameCount; i++) {
            AUEventSampleTime sampleTime = timeBase + (AUEventSampleTime)i;
            while (ev && ev->head.eventSampleTime <= sampleTime) {
                applyEvent(ev);
                ev = ev->head.next;
            }
            // Only the 64 samples that belong to this batch are read.
            stageL[staged] = inL[i];
            stageR[staged] = inR[i];
            rate_value = double(rateRamper.getStep());
            depth_value = double(depthRamper.getStep());
            mix = double(mixRamper.getStep()) / 100;
            staged++;
            if (staged == kBatch) {
                updateModeCrossfade();
                commitBatch(rate_value, depth_value, mix);
                staged = 0;
            }
        }
        batchRate = rate_value;
        batchDepth = depth_value;
        batchMix = mix;
    }

    void commitBatch(double rate_value, double depth_value, double mix) {
        int downsampler_mode = downsamplerModeValue;
        int quantizer_mode = quantizerModeValue;
        int upsampler_mode = upsamplerModeValue;
        int routing_mode = routingModeValue;
        int downsampler_quality = downsamplerQualityValue;
        int quantizer_algorithm = quantizerAlgorithmValue;
        int upsampler_quality = upsamplerQualityValue;

        properties->system_sample_rate = sampleRate;
        properties->onoffbypass = 1;
        if (downsampler_mode < 2) {
            properties->downsample_enable = true;
            properties->downsample_algorithm = 6 * downsampler_mode + downsampler_quality;
            properties->downsample_rate_with_cv = log10(rate_value / 100) / log10(2) / 8.7846348455575205777914165223737;
        }
        else {
            properties->downsample_enable = false;
        }
        if (quantizer_mode < 2) {
            properties->quantize_enable = true;
            properties->quantize_algorithm = 6 * quantizer_mode + quantizer_algorithm;
            properties->quantize_route = routing_mode;
            properties->quantize_depth_with_cv = log10(depth_value / 2.5) / log10(2) / 2.6780719051126376521296805705106;
        }
        else {
            properties->quantize_enable = false;
        }
        properties->upsample_algorithm = 6 * upsampler_mode + upsampler_quality;
        properties->dry_wet_with_cv = mix;

        properties->audio_in_left_connected = true;
        properties->audio_in_right_connected = true;
        properties->audio_out_left_connected = true;
        properties->audio_out_right_connected = true;

        TJBox_AudioSample *input_buffers[2];
        input_buffers[0] = stageL;
        input_buffers[1] = stageR;

        TJBox_AudioSample *output_buffers[2];
        output_buffers[0] = batchOutL;
        output_buffers[1] = batchOutR;
        state->process(input_buffers, output_buffers, kBatch);

        bool fade = cross_fader < 1.0f;
        if (fade) {
            output_buffers[0] = batchOutPrevL;
            output_buffers[1] = batchOutPrevR;
            state_prev->process(input_buffers, output_buffers, kBatch);
        }

        for (int i = 0; i < kBatch; i++) {
            float l;
            float r;
            if (cross_fader < 1.0f) {
                l = (1 - cross_fader) * batchOutPrevL[i] + cross_fader * batchOutL[i];
                r = (1 - cross_fader) * batchOutPrevR[i] + cross_fader * batchOutR[i];
                cross_fader += 1.0f / (sampleRate * 0.1f); // 0.1 seconds
            }
            else {
                l = batchOutL[i];
                r = batchOutR[i];
            }
            pendPush(l, r);
        }
    }

    void emit(AUAudioFrameCount frameCount, AUAudioFrameCount bufferOffset) {
        if (pendCount < (int)frameCount) {
            // Not enough committed 64-sample outputs to fill this render.
            // A 63-sample cushion (one batch minus one) makes every later
            // block size able to pop what it needs. The cushion is silence at
            // the front of the stream; aligned renders never take this branch
            // and stay sample-identical to 1.2.0.
            int insert = (int)frameCount + (kBatch - 1 - staged) - pendCount;
            int deficit = (int)frameCount - pendCount;
            if (insert < deficit) {
                insert = deficit;
            }
            pendInsertZerosFront(insert);
        }
        float* outL = (float*)outBufferListPtr->mBuffers[0].mData + bufferOffset;
        float* outR = outL;
        if (outBufferListPtr->mNumberBuffers > 1 && outBufferListPtr->mBuffers[1].mData != nullptr) {
            outR = (float*)outBufferListPtr->mBuffers[1].mData + bufferOffset;
        }
        for (AUAudioFrameCount i = 0; i < frameCount; i++) {
            pendPop(outL[i], outR[i]);
        }
    }

    void pendPush(float l, float r) {
        pendL[pendWrite] = l;
        pendR[pendWrite] = r;
        pendWrite++;
        if (pendWrite >= kPendCap) {
            pendWrite = 0;
        }
        pendCount++;
    }

    void pendPop(float& l, float& r) {
        l = pendL[pendRead];
        r = pendR[pendRead];
        pendRead++;
        if (pendRead >= kPendCap) {
            pendRead = 0;
        }
        pendCount--;
    }

    void pendInsertZerosFront(int n) {
        pendRead -= n;
        if (pendRead < 0) {
            pendRead += kPendCap;
        }
        for (int i = 0; i < n; i++) {
            int idx = pendRead + i;
            if (idx >= kPendCap) {
                idx -= kPendCap;
            }
            pendL[idx] = 0.f;
            pendR[idx] = 0.f;
        }
        pendCount += n;
    }

    // MARK: Member Variables

private:
    data_t *properties;
    data_t *properties_prev;
    outputs_t *outputs;
    outputs_t *outputs_prev;
	dsp_t *state;
    dsp_t *state_prev;
    
    float cross_fader;
    // Zero, not leftover stack garbage. The first render crossfades only when a
    // mode actually differs from these defaults.
    int downsampler_mode_prev = 0;
    int quantizer_mode_prev = 0;
    int upsampler_mode_prev = 0;
    int routing_mode_prev = 0;
    int downsampler_quality_prev = 0;
    int quantizer_algorithm_prev = 0;
    int upsampler_quality_prev = 0;

    static const int kBatch = 64;
    static const int kOutputCapacity = 4096;
    static const int kPendCap = 8192;
    float stageL[kBatch] = {};
    float stageR[kBatch] = {};
    int staged = 0;
    float batchOutL[kBatch];
    float batchOutR[kBatch];
    float batchOutPrevL[kBatch];
    float batchOutPrevR[kBatch];
    float pendL[kPendCap];
    float pendR[kPendCap];
    int pendRead = 0;
    int pendWrite = 0;
    int pendCount = 0;
    double batchRate = 0;
    double batchDepth = 0;
    double batchMix = 0;
    bool exceededMaximumFrames = false;
	
	float sampleRate = 44100.0;
	float nyquist = 0.5 * sampleRate;
	float inverseNyquist = 1.0 / nyquist;
	
	AudioBufferList* inBufferListPtr = nullptr;
	AudioBufferList* outBufferListPtr = nullptr;

public:

	// Parameters.
    AUAudioFrameCount maximumFramesToRender = 512;
    int downsamplerModeValue = 0;
    int quantizerModeValue = 0;
    int upsamplerModeValue = 0;
    int routingModeValue = 0;
    int downsamplerQualityValue = 0;
    int quantizerAlgorithmValue = 0;
    int upsamplerQualityValue = 0;
    ParameterRamper rateRamper = 0.0;
    ParameterRamper depthRamper = 0.0;
    ParameterRamper mixRamper = 0.0;

#ifdef KERNEL_TEST
    int testQueued() const { return pendCount; }
    int testStaged() const { return staged; }
    bool testExceeded() const { return exceededMaximumFrames; }
    int testRoutingPrev() const { return routing_mode_prev; }
    void testCopyQueued(float* l, float* r) const {
        int idx = pendRead;
        for (int i = 0; i < pendCount; i++) {
            l[i] = pendL[idx];
            r[i] = pendR[idx];
            if (++idx >= kPendCap) {
                idx = 0;
            }
        }
    }
#endif
};

#endif /* FilterDSPKernel_hpp */
