// Host-free checks for Resampler's 64-sample DSP batches.
//
// A host may render any frame count, and parameter events split a render at
// any sample. The DSP itself is only defined on batches of 64 real samples.
// These tests lock three facts:
//   * multiples of 64, with no automation, stay sample-identical to 1.2.0
//   * odd sizes and sample-accurate events produce that same 64-sample stream
//     (a delay of less than one batch, then the identical samples — nothing
//     dropped, nothing duplicated, nothing read past the input)
//   * frame counts above maximumFramesToRender are rejected

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "DSPKernel.hpp"
#include "ResamplerDSPKernel.hpp"

static int g_fails = 0;

static void expect(bool ok, const char* msg) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        g_fails++;
    }
}

static void setup(ResamplerDSPKernel& k) {
    k.init(2, 44100.0);
    k.maximumFramesToRender = 512;
    k.setParameter(ResamplerParamDownsamplerMode, 0);
    k.setParameter(ResamplerParamQuantizerMode, 0);
    k.setParameter(ResamplerParamUpsamplerMode, 0);
    k.setParameter(ResamplerParamRoutingMode, 1);
    k.setParameter(ResamplerParamDownsamplerQuality, 0);
    k.setParameter(ResamplerParamQuantizerAlgorithm, 0);
    k.setParameter(ResamplerParamUpsamplerQuality, 0);
    k.setParameter(ResamplerParamRate, 8000);
    k.setParameter(ResamplerParamDepth, 8);
    k.setParameter(ResamplerParamMix, 100);
}

static void makeInput(std::vector<float>& L, std::vector<float>& R, int n) {
    L.resize(n);
    R.resize(n);
    for (int i = 0; i < n; i++) {
        L[i] = 0.45f * std::sin(2.0 * 3.141592653589793 * 220.0 * i / 44100.0);
        R[i] = 0.30f * std::sin(2.0 * 3.141592653589793 * 330.0 * i / 44100.0);
        if (i % 64 == 0) {
            L[i] = 0.8f;
        }
    }
}

struct Stereo {
    std::vector<float> L, R;
};

static Stereo renderBlocks(const std::vector<float>& inL, const std::vector<float>& inR,
                           const std::vector<int>& blocks, ResamplerDSPKernel& k) {
    Stereo out;
    out.L.assign(inL.size(), -999.f);
    out.R.assign(inR.size(), -999.f);
    AudioBufferList inBl, outBl;
    inBl.mNumberBuffers = 2;
    inBl.mBuffers[0].mNumberChannels = 1;
    inBl.mBuffers[0].mDataByteSize = (UInt32)(inL.size() * sizeof(float));
    inBl.mBuffers[0].mData = const_cast<float*>(inL.data());
    inBl.mBuffers[1] = inBl.mBuffers[0];
    inBl.mBuffers[1].mData = const_cast<float*>(inR.data());
    outBl.mNumberBuffers = 2;
    outBl.mBuffers[0].mNumberChannels = 1;
    outBl.mBuffers[0].mDataByteSize = (UInt32)(out.L.size() * sizeof(float));
    outBl.mBuffers[0].mData = out.L.data();
    outBl.mBuffers[1] = outBl.mBuffers[0];
    outBl.mBuffers[1].mData = out.R.data();
    k.setBuffers(&inBl, &outBl);
    int pos = 0;
    for (int n : blocks) {
        // Point the kernel at this slice only, so a read past `n` is a real OOB.
        AudioBufferList inSlice = inBl;
        AudioBufferList outSlice = outBl;
        inSlice.mBuffers[0].mData = const_cast<float*>(inL.data() + pos);
        inSlice.mBuffers[1].mData = const_cast<float*>(inR.data() + pos);
        inSlice.mBuffers[0].mDataByteSize = (UInt32)(n * sizeof(float));
        inSlice.mBuffers[1].mDataByteSize = (UInt32)(n * sizeof(float));
        outSlice.mBuffers[0].mData = out.L.data() + pos;
        outSlice.mBuffers[1].mData = out.R.data() + pos;
        outSlice.mBuffers[0].mDataByteSize = (UInt32)(n * sizeof(float));
        outSlice.mBuffers[1].mDataByteSize = (UInt32)(n * sizeof(float));
        k.setBuffers(&inSlice, &outSlice);
        k.process((AUAudioFrameCount)n, 0);
        pos += n;
    }
    return out;
}

// Host audio for an unaligned stream is `delay` zeros followed by the real
// 64-sample reference. The unsent tail sits in the kernel queue. Together
// they are the reference, with nothing dropped or repeated.
static bool recoverMatches(const Stereo& host, ResamplerDSPKernel& k, const Stereo& ref, const char* name) {
    const int N = (int)ref.L.size();
    const int queued = k.testQueued();
    const int staged = k.testStaged();
    expect(staged == 0, name);
    expect(queued >= 0 && queued < 64, name);
    if (queued < 0 || queued >= 64 || staged != 0) {
        return false;
    }
    std::vector<float> qL(queued), qR(queued);
    k.testCopyQueued(qL.data(), qR.data());
    const int delay = queued;
    bool ok = true;
    for (int i = 0; i < delay; i++) {
        if (host.L[i] != 0.f || host.R[i] != 0.f) {
            ok = false;
            break;
        }
    }
    for (int i = delay; i < N; i++) {
        if (host.L[i] != ref.L[i - delay] || host.R[i] != ref.R[i - delay]) {
            ok = false;
            break;
        }
    }
    for (int i = 0; i < queued; i++) {
        if (qL[i] != ref.L[N - delay + i] || qR[i] != ref.R[N - delay + i]) {
            ok = false;
            break;
        }
    }
    // Every reference sample appears once: host[delay:] then the queue.
    int seen = (N - delay) + queued;
    if (seen != N) {
        ok = false;
    }
    expect(ok, name);
    if (!ok) {
        std::fprintf(stderr, "  %s delay=%d queued=%d staged=%d N=%d\n", name, delay, queued, staged, N);
    }
    return ok;
}

static Stereo reference64(const std::vector<float>& inL, const std::vector<float>& inR) {
    ResamplerDSPKernel k;
    setup(k);
    return renderBlocks(inL, inR, std::vector<int>(inL.size() / 64, 64), k);
}

static std::vector<int> patternBlocks(int n, const int* pattern, int npat) {
    std::vector<int> blocks;
    int left = n;
    int i = 0;
    while (left > 0) {
        int take = pattern[i % npat];
        if (take > left) {
            take = left;
        }
        blocks.push_back(take);
        left -= take;
        i++;
    }
    return blocks;
}

static void checkBlocks(const char* name, const std::vector<int>& blocks) {
    const int N = 512;
    std::vector<float> inL, inR;
    makeInput(inL, inR, N);
    Stereo ref = reference64(inL, inR);
    ResamplerDSPKernel k;
    setup(k);
    Stereo host = renderBlocks(inL, inR, blocks, k);
    int sum = 0;
    for (int b : blocks) {
        sum += b;
    }
    expect(sum == N, "block sizes cover the input");
    recoverMatches(host, k, ref, name);
}

static void checkIdentical(const Stereo& a, const Stereo& b, const char* name) {
    expect(a.L.size() == b.L.size(), name);
    bool ok = a.L.size() == b.L.size();
    for (size_t i = 0; ok && i < a.L.size(); i++) {
        if (a.L[i] != b.L[i] || a.R[i] != b.R[i]) {
            ok = false;
            std::fprintf(stderr, "  first mismatch at %zu\n", i);
        }
    }
    expect(ok, name);
}

static void testAlignedIdentity() {
    const int N = 512;
    std::vector<float> inL, inR;
    makeInput(inL, inR, N);
    Stereo a = reference64(inL, inR);
    ResamplerDSPKernel k128;
    setup(k128);
    Stereo b = renderBlocks(inL, inR, std::vector<int>(4, 128), k128);
    ResamplerDSPKernel k256;
    setup(k256);
    Stereo c = renderBlocks(inL, inR, std::vector<int>(2, 256), k256);
    ResamplerDSPKernel k512;
    setup(k512);
    Stereo d = renderBlocks(inL, inR, std::vector<int>(1, 512), k512);
    ResamplerDSPKernel k192;
    setup(k192);
    // 192 + 192 + 128
    Stereo e = renderBlocks(inL, inR, {192, 192, 128}, k192);
    checkIdentical(a, b, "128-sample blocks match 64-sample reference");
    checkIdentical(a, c, "256-sample blocks match 64-sample reference");
    checkIdentical(a, d, "512-sample block matches 64-sample reference");
    checkIdentical(a, e, "192-sample blocks match 64-sample reference");
    expect(k512.testQueued() == 0, "aligned render leaves no queued samples");
    expect(k512.testStaged() == 0, "aligned render leaves no staged input");
    expect(k512.testRoutingPrev() == 1, "routing mode previous is initialized and updated");
}

static void testOddBlocks() {
    const int ones[1] = {1};
    const int sizes[4] = {1, 37, 100, 511};
    const int mix[8] = {37, 1, 100, 13, 511, 64, 7, 96};
    const int tail[2] = {511, 1};
    const int hundred[1] = {100};
    checkBlocks("1-sample blocks", patternBlocks(512, ones, 1));
    checkBlocks("1, 37, 100, 511", patternBlocks(512, sizes, 4));
    checkBlocks("511 then 1", patternBlocks(512, tail, 2));
    checkBlocks("100-sample blocks", patternBlocks(512, hundred, 1));
    checkBlocks("random mix", patternBlocks(512, mix, 8));
}

struct Ev {
    int sample;
    AUParameterAddress address;
    float value;
    AUAudioFrameCount ramp;
};

static Stereo renderEvents(const std::vector<float>& inL, const std::vector<float>& inR,
                           const std::vector<int>& blocks, const std::vector<Ev>& events,
                           ResamplerDSPKernel& k) {
    Stereo out;
    out.L.assign(inL.size(), -999.f);
    out.R.assign(inR.size(), -999.f);
    int pos = 0;
    for (int n : blocks) {
        AURenderEvent storage[8];
        std::memset(storage, 0, sizeof(storage));
        int ne = 0;
        for (const Ev& e : events) {
            if (e.sample >= pos && e.sample < pos + n) {
                storage[ne].parameter.head.eventType = AURenderEventParameterRamp;
                storage[ne].parameter.head.eventSampleTime = e.sample; // absolute, like a host
                storage[ne].parameter.parameterAddress = e.address;
                storage[ne].parameter.value = e.value;
                storage[ne].parameter.rampDurationSampleFrames = e.ramp;
                ne++;
            }
        }
        for (int i = 0; i < ne; i++) {
            storage[i].parameter.head.next = (i + 1 < ne) ? &storage[i + 1] : nullptr;
        }
        AudioBufferList inSlice, outSlice;
        std::memset(&inSlice, 0, sizeof(inSlice));
        std::memset(&outSlice, 0, sizeof(outSlice));
        inSlice.mNumberBuffers = 2;
        inSlice.mBuffers[0].mNumberChannels = 1;
        inSlice.mBuffers[0].mData = const_cast<float*>(inL.data() + pos);
        inSlice.mBuffers[0].mDataByteSize = (UInt32)(n * sizeof(float));
        inSlice.mBuffers[1] = inSlice.mBuffers[0];
        inSlice.mBuffers[1].mData = const_cast<float*>(inR.data() + pos);
        outSlice.mNumberBuffers = 2;
        outSlice.mBuffers[0].mNumberChannels = 1;
        outSlice.mBuffers[0].mData = out.L.data() + pos;
        outSlice.mBuffers[0].mDataByteSize = (UInt32)(n * sizeof(float));
        outSlice.mBuffers[1] = outSlice.mBuffers[0];
        outSlice.mBuffers[1].mData = out.R.data() + pos;
        k.setBuffers(&inSlice, &outSlice);
        AudioTimeStamp ts;
        std::memset(&ts, 0, sizeof(ts));
        ts.mSampleTime = pos;
        k.processWithEvents(&ts, (AUAudioFrameCount)n, ne ? &storage[0] : nullptr);
        pos += n;
    }
    return out;
}

// Reference: same input, clean 64-sample batches. The value used for a batch
// is the ramper value on the batch's last sample, after events at their times.
static Stereo referenceEvents(const std::vector<float>& inL, const std::vector<float>& inR,
                              const std::vector<Ev>& events) {
    const int N = (int)inL.size();
    ResamplerDSPKernel k;
    setup(k);
    ParameterRamper rate(8000.f), depth(8.f), mix(100.f);
    Stereo out;
    out.L.assign(N, 0);
    out.R.assign(N, 0);
    AudioBufferList inBl, outBl;
    std::memset(&inBl, 0, sizeof(inBl));
    std::memset(&outBl, 0, sizeof(outBl));
    inBl.mNumberBuffers = 2;
    inBl.mBuffers[0].mNumberChannels = 1;
    inBl.mBuffers[0].mData = const_cast<float*>(inL.data());
    inBl.mBuffers[1].mNumberChannels = 1;
    inBl.mBuffers[1].mData = const_cast<float*>(inR.data());
    outBl.mNumberBuffers = 2;
    outBl.mBuffers[0].mNumberChannels = 1;
    outBl.mBuffers[0].mData = out.L.data();
    outBl.mBuffers[1].mNumberChannels = 1;
    outBl.mBuffers[1].mData = out.R.data();
    k.setBuffers(&inBl, &outBl);
    int ev = 0;
    for (int pos = 0; pos < N; pos += 64) {
        float rateV = 0, depthV = 0, mixV = 0;
        for (int i = 0; i < 64; i++) {
            int s = pos + i;
            while (ev < (int)events.size() && events[ev].sample == s) {
                if (events[ev].address == ResamplerParamRate) {
                    rate.startRamp(events[ev].value, events[ev].ramp);
                } else if (events[ev].address == ResamplerParamDepth) {
                    depth.startRamp(events[ev].value, events[ev].ramp);
                } else if (events[ev].address == ResamplerParamMix) {
                    mix.startRamp(events[ev].value, events[ev].ramp);
                }
                ev++;
            }
            rateV = rate.getStep();
            depthV = depth.getStep();
            mixV = mix.getStep();
        }
        k.setParameter(ResamplerParamRate, rateV);
        k.setParameter(ResamplerParamDepth, depthV);
        k.setParameter(ResamplerParamMix, mixV);
        k.process(64, pos);
    }
    return out;
}

static void testEvents() {
    const int N = 512;
    std::vector<float> inL, inR;
    makeInput(inL, inR, N);
    std::vector<Ev> events = {
        {10, ResamplerParamMix, 0.f, 0},
        {37, ResamplerParamRate, 2000.f, 0},
        {100, ResamplerParamDepth, 4.f, 128},
        {511, ResamplerParamMix, 50.f, 0},
    };
    Stereo ref = referenceEvents(inL, inR, events);
    const int mixPat[8] = {1, 37, 100, 511, 7, 13, 64, 9};
    ResamplerDSPKernel k;
    setup(k);
    Stereo host = renderEvents(inL, inR, patternBlocks(N, mixPat, 8), events, k);
    recoverMatches(host, k, ref, "odd blocks with sample-accurate events");

    // One aligned render, events inside it. No delay: the whole buffer is known.
    ResamplerDSPKernel aligned;
    setup(aligned);
    Stereo one = renderEvents(inL, inR, {512}, events, aligned);
    checkIdentical(one, ref, "512-sample render with events matches 64-sample batches");
    expect(aligned.testQueued() == 0, "aligned event render is not delayed");
}

static void testRejectsTooManyFrames() {
    ResamplerDSPKernel k;
    setup(k);
    k.maximumFramesToRender = 512;
    std::vector<float> inL(513), inR(513), outL(513, 42.f), outR(513, 42.f);
    for (int i = 0; i < 513; i++) {
        inL[i] = 0.2f;
        inR[i] = -0.2f;
    }
    // Exact-sized views of 512 samples. The kernel must not touch sample 512.
    AudioBufferList inBl, outBl;
    std::memset(&inBl, 0, sizeof(inBl));
    std::memset(&outBl, 0, sizeof(outBl));
    inBl.mNumberBuffers = 2;
    inBl.mBuffers[0].mNumberChannels = 1;
    inBl.mBuffers[0].mData = inL.data();
    inBl.mBuffers[0].mDataByteSize = 512 * sizeof(float);
    inBl.mBuffers[1] = inBl.mBuffers[0];
    inBl.mBuffers[1].mData = inR.data();
    outBl.mNumberBuffers = 2;
    outBl.mBuffers[0].mNumberChannels = 1;
    outBl.mBuffers[0].mData = outL.data();
    outBl.mBuffers[0].mDataByteSize = 512 * sizeof(float);
    outBl.mBuffers[1] = outBl.mBuffers[0];
    outBl.mBuffers[1].mData = outR.data();
    k.setBuffers(&inBl, &outBl);
    k.process(513, 0);
    expect(k.testExceeded(), "frameCount above maximumFramesToRender is rejected");
    expect(outL[0] == 42.f && outR[0] == 42.f, "rejected render does not write output");
    expect(k.testStaged() == 0, "rejected render does not consume input");
}

class ProbeKernel : public DSPKernel {
public:
    AUAudioFrameCount framesProcessed = 0;
    AUAudioFrameCount maxRequest = 0;
    float lastValue = -1.f;
    int eventCount = 0;

    void process(AUAudioFrameCount frameCount, AUAudioFrameCount bufferOffset) override {
        (void)bufferOffset;
        framesProcessed += frameCount;
        if (frameCount > maxRequest) {
            maxRequest = frameCount;
        }
    }

    void startRamp(AUParameterAddress address, AUValue value, AUAudioFrameCount duration) override {
        (void)address;
        (void)duration;
        lastValue = value;
        eventCount++;
    }
};

static AURenderEvent makeParamEvent(AUEventSampleTime sampleTime, AUParameterAddress address, float value) {
    AURenderEvent event;
    std::memset(&event, 0, sizeof(event));
    event.parameter.head.eventType = AURenderEventParameterRamp;
    event.parameter.head.eventSampleTime = sampleTime;
    event.parameter.parameterAddress = address;
    event.parameter.value = value;
    event.parameter.rampDurationSampleFrames = 0;
    return event;
}

static void testBaseKernelEarlyEvents() {
    ProbeKernel kernel;
    AURenderEvent event = makeParamEvent(-8, ResamplerParamMix, 12.f);
    AudioTimeStamp ts;
    std::memset(&ts, 0, sizeof(ts));
    ts.mSampleTime = 64;
    kernel.processWithEvents(&ts, 32, &event);
    expect(kernel.framesProcessed == 32, "base kernel early event still renders only this buffer");
    expect(kernel.maxRequest <= 32, "base kernel early event does not request frames past the buffer");
    expect(kernel.eventCount == 1, "base kernel consumes an event stamped before the buffer");
    expect(kernel.lastValue == 12.f, "base kernel applies the early event value");
}

static void testKernelEarlyEvents() {
    const int N = 64;
    std::vector<float> inL, inR;
    makeInput(inL, inR, N);

    ResamplerDSPKernel atStart;
    setup(atStart);
    Ev startEv{0, ResamplerParamMix, 0.f, 0};
    Stereo startOut = renderEvents(inL, inR, {N}, {startEv}, atStart);

    ResamplerDSPKernel early;
    setup(early);
    Stereo earlyOut;
    earlyOut.L.assign(N, -999.f);
    earlyOut.R.assign(N, -999.f);
    AURenderEvent event = makeParamEvent(-12, ResamplerParamMix, 0.f);
    AudioBufferList inSlice, outSlice;
    std::memset(&inSlice, 0, sizeof(inSlice));
    std::memset(&outSlice, 0, sizeof(outSlice));
    inSlice.mNumberBuffers = 2;
    inSlice.mBuffers[0].mNumberChannels = 1;
    inSlice.mBuffers[0].mData = inL.data();
    inSlice.mBuffers[0].mDataByteSize = (UInt32)(N * sizeof(float));
    inSlice.mBuffers[1] = inSlice.mBuffers[0];
    inSlice.mBuffers[1].mData = inR.data();
    outSlice.mNumberBuffers = 2;
    outSlice.mBuffers[0].mNumberChannels = 1;
    outSlice.mBuffers[0].mData = earlyOut.L.data();
    outSlice.mBuffers[0].mDataByteSize = (UInt32)(N * sizeof(float));
    outSlice.mBuffers[1] = outSlice.mBuffers[0];
    outSlice.mBuffers[1].mData = earlyOut.R.data();
    early.setBuffers(&inSlice, &outSlice);
    AudioTimeStamp ts;
    std::memset(&ts, 0, sizeof(ts));
    ts.mSampleTime = 128;
    early.processWithEvents(&ts, (AUAudioFrameCount)N, &event);
    checkIdentical(earlyOut, startOut, "event stamped before the buffer matches an event at sample 0");
    expect(early.getParameter(ResamplerParamMix) == 0.f, "early event updates the mix goal");
}

static void testMonoBuffers() {
    const int N = 64;
    std::vector<float> inL, inR;
    makeInput(inL, inR, N);
    inR = inL;

    ResamplerDSPKernel stereo;
    setup(stereo);
    Stereo stereoOut = renderBlocks(inL, inR, {N}, stereo);

    ResamplerDSPKernel mono;
    setup(mono);
    std::vector<float> monoOut(N, -999.f);
    AudioBufferList inBl, outBl;
    std::memset(&inBl, 0, sizeof(inBl));
    std::memset(&outBl, 0, sizeof(outBl));
    inBl.mNumberBuffers = 1;
    inBl.mBuffers[0].mNumberChannels = 1;
    inBl.mBuffers[0].mData = inL.data();
    inBl.mBuffers[0].mDataByteSize = (UInt32)(N * sizeof(float));
    outBl.mNumberBuffers = 1;
    outBl.mBuffers[0].mNumberChannels = 1;
    outBl.mBuffers[0].mData = monoOut.data();
    outBl.mBuffers[0].mDataByteSize = (UInt32)(N * sizeof(float));
    mono.setBuffers(&inBl, &outBl);
    mono.process((AUAudioFrameCount)N, 0);

    bool ok = true;
    for (int i = 0; i < N; i++) {
        if (monoOut[i] != stereoOut.L[i]) {
            ok = false;
            break;
        }
    }
    expect(ok, "mono buffer matches the left channel of identical stereo");
}

static void testModePrevInitialized() {
    ResamplerDSPKernel a, b;
    expect(a.testRoutingPrev() == 0, "routing_mode_prev starts at 0");
    expect(a.testRoutingPrev() == b.testRoutingPrev(), "mode previous values are deterministic");
    setup(a);
    setup(b);
    const int N = 64;
    std::vector<float> inL, inR;
    makeInput(inL, inR, N);
    Stereo ha = renderBlocks(inL, inR, {64}, a);
    Stereo hb = renderBlocks(inL, inR, {64}, b);
    checkIdentical(ha, hb, "two fresh kernels match on the first block");
}

int main() {
    testModePrevInitialized();
    testAlignedIdentity();
    testOddBlocks();
    testEvents();
    testRejectsTooManyFrames();
    testBaseKernelEarlyEvents();
    testKernelEarlyEvents();
    testMonoBuffers();
    if (g_fails) {
        std::fprintf(stderr, "%d checks failed\n", g_fails);
        return 1;
    }
    std::printf("all kernel block checks passed\n");
    return 0;
}
