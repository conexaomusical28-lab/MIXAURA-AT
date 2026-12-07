#include "../Source/DSP/TuneEngine.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

namespace
{
struct Wav
{
    double sampleRate = 0.0;
    int channels = 0;
    std::vector<std::vector<float>> samples;
};

uint16_t read16 (std::istream& in)
{
    uint8_t b[2] {};
    in.read (reinterpret_cast<char*> (b), 2);
    return (uint16_t) (b[0] | (uint16_t) b[1] << 8);
}

uint32_t read32 (std::istream& in)
{
    uint8_t b[4] {};
    in.read (reinterpret_cast<char*> (b), 4);
    return (uint32_t) b[0] | (uint32_t) b[1] << 8 | (uint32_t) b[2] << 16 | (uint32_t) b[3] << 24;
}

bool loadPcm16 (const char* path, Wav& wav)
{
    std::ifstream in (path, std::ios::binary);
    char tag[4] {};
    in.read (tag, 4);
    if (! in || std::memcmp (tag, "RIFF", 4) != 0) return false;
    (void) read32 (in);
    in.read (tag, 4);
    if (! in || std::memcmp (tag, "WAVE", 4) != 0) return false;

    uint16_t format = 0, channels = 0, bits = 0;
    uint32_t rate = 0, dataBytes = 0;
    while (in && ! in.eof())
    {
        in.read (tag, 4);
        if (! in) break;
        const uint32_t size = read32 (in);
        const auto next = in.tellg() + (std::streamoff) (size + (size & 1u));
        if (std::memcmp (tag, "fmt ", 4) == 0 && size >= 16)
        {
            format = read16 (in);
            channels = read16 (in);
            rate = read32 (in);
            (void) read32 (in);
            (void) read16 (in);
            bits = read16 (in);
        }
        else if (std::memcmp (tag, "data", 4) == 0)
        {
            dataBytes = size;
            break;
        }
        in.seekg (next);
    }

    if (! in || format != 1 || bits != 16 || channels == 0 || channels > 2 || rate == 0 || dataBytes == 0)
        return false;

    wav.sampleRate = rate;
    wav.channels = channels;
    const size_t frameCount = dataBytes / (2u * channels);
    wav.samples.assign (channels, std::vector<float> (frameCount));
    for (size_t i = 0; i < frameCount; ++i)
        for (int ch = 0; ch < channels; ++ch)
            wav.samples[(size_t) ch][i] = (float) (int16_t) read16 (in) / 32768.0f;
    return (bool) in;
}

struct Metrics
{
    double inputPeak = 0.0, outputPeak = 0.0;
    double inputRms = 0.0, outputRms = 0.0;
    double inputStep99 = 0.0, outputStep99 = 0.0, inputStepMax = 0.0, outputStepMax = 0.0;
    double inputPitchResidualMedian = 0.0, outputPitchResidualMedian = 0.0;
    double inputPitchResidual95 = 0.0, outputPitchResidual95 = 0.0;
    double inputVoicedPercent = 0.0, outputVoicedPercent = 0.0, clipPercent = 0.0;
    double realtimePercent = 0.0;
    size_t invalidSamples = 0;
};

double percentile (std::vector<double>& values, double p)
{
    if (values.empty()) return 0.0;
    const size_t index = std::min (values.size() - 1, (size_t) (p * (values.size() - 1)));
    std::nth_element (values.begin(), values.begin() + (std::ptrdiff_t) index, values.end());
    return values[index];
}

void measurePitch (const std::vector<float>& mono, double sr, double& median, double& p95, double& voicedPercent)
{
    aura::YinPitchDetector detector;
    detector.prepare (sr, 60.0f, 1100.0f);
    std::vector<double> residuals;
    size_t voiced = 0, frames = 0;
    for (float x : mono)
        if (detector.pushSample (x))
        {
            ++frames;
            const float hz = detector.getFrequency();
            if (hz >= 60.0f && hz <= 1100.0f && detector.getConfidence() >= 0.80f)
            {
                const double midi = 69.0 + 12.0 * std::log2 ((double) hz / 440.0);
                const double nearest = std::round (midi);
                residuals.push_back (std::abs (midi - nearest) * 100.0);
                ++voiced;
            }
        }
    auto copy = residuals;
    median = percentile (copy, 0.50);
    p95 = percentile (residuals, 0.95);
    voicedPercent = frames > 0 ? 100.0 * (double) voiced / (double) frames : 0.0;
}

Metrics process (const Wav& source, bool lowLatency, int blockSize)
{
    const int vocalRange = lowLatency ? 2 : 6;
    aura::TuneEngine engine;
    engine.prepare (source.sampleRate, source.channels, lowLatency, vocalRange);
    const size_t latency = (size_t) engine.getLatencySamples();
    aura::TuneSettings settings;
    settings.scale = 13;
    settings.manualNotes.fill (true);
    settings.lowLatency = lowLatency;
    settings.range = vocalRange;
    engine.setSettings (settings);

    auto output = source.samples;
    for (auto& channel : output) channel.resize (channel.size() + latency, 0.0f);
    const auto start = std::chrono::steady_clock::now();
    for (size_t offset = 0; offset < output[0].size(); offset += (size_t) blockSize)
    {
        const int count = (int) std::min ((size_t) blockSize, output[0].size() - offset);
        std::array<float*, 2> channels {};
        for (int ch = 0; ch < source.channels; ++ch)
            channels[(size_t) ch] = output[(size_t) ch].data() + offset;
        engine.process (channels.data(), source.channels, count);
    }
    const double elapsed = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();

    Metrics m;
    double inputEnergy = 0.0, outputEnergy = 0.0;
    std::vector<double> inputSteps, outputSteps;
    inputSteps.reserve (source.samples[0].size());
    outputSteps.reserve (source.samples[0].size());
    std::vector<float> inputMono (source.samples[0].size()), outputMono (source.samples[0].size());
    size_t clipCount = 0, finiteCount = 0;
    for (size_t i = 0; i < inputMono.size(); ++i)
    {
        for (int ch = 0; ch < source.channels; ++ch)
        {
            const float in = source.samples[(size_t) ch][i];
            const float out = output[(size_t) ch][i + latency];
            m.inputPeak = std::max (m.inputPeak, std::abs ((double) in));
            if (std::isfinite (out))
            {
                m.outputPeak = std::max (m.outputPeak, std::abs ((double) out));
                outputEnergy += (double) out * out;
                ++finiteCount;
                if (std::abs (out) >= 0.999f) ++clipCount;
                if (i > 0)
                    outputSteps.push_back (std::abs ((double) out - output[(size_t) ch][i - 1 + latency]));
            }
            else
                ++m.invalidSamples;
            inputEnergy += (double) in * in;
            if (i > 0) inputSteps.push_back (std::abs ((double) in - source.samples[(size_t) ch][i - 1]));
            inputMono[i] += in / (float) source.channels;
            outputMono[i] += std::isfinite (out) ? out / (float) source.channels : 0.0f;
        }
    }

    m.inputRms = std::sqrt (inputEnergy / (double) (inputMono.size() * (size_t) source.channels));
    m.outputRms = finiteCount > 0 ? std::sqrt (outputEnergy / (double) finiteCount) : 0.0;
    m.realtimePercent = elapsed * 100.0 / ((double) source.samples[0].size() / source.sampleRate);
    m.inputStep99 = percentile (inputSteps, 0.99);
    m.outputStep99 = percentile (outputSteps, 0.99);
    m.inputStepMax = inputSteps.empty() ? 0.0 : *std::max_element (inputSteps.begin(), inputSteps.end());
    m.outputStepMax = outputSteps.empty() ? 0.0 : *std::max_element (outputSteps.begin(), outputSteps.end());
    m.clipPercent = finiteCount > 0 ? 100.0 * (double) clipCount / (double) finiteCount : 0.0;
    measurePitch (inputMono, source.sampleRate, m.inputPitchResidualMedian, m.inputPitchResidual95, m.inputVoicedPercent);
    measurePitch (outputMono, source.sampleRate, m.outputPitchResidualMedian, m.outputPitchResidual95, m.outputVoicedPercent);
    return m;
}
}

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::fprintf (stderr, "Usage: RealVoiceOfflineTest <16-bit PCM WAV> [block-size ...]\n");
        return 2;
    }

    Wav wav;
    if (! loadPcm16 (argv[1], wav))
    {
        std::fprintf (stderr, "Unsupported or unreadable WAV: %s\n", argv[1]);
        return 2;
    }

    const std::vector<int> defaults { 32, 64, 128, 256, 512, 1024 };
    std::vector<int> blocks;
    for (int i = 2; i < argc; ++i) blocks.push_back (std::max (1, std::atoi (argv[i])));
    if (blocks.empty()) blocks = defaults;

    const auto frames = wav.samples[0].size();
    std::printf ("FILE %s\nFORMAT %.0f Hz, %d ch, %zu frames, %.3f s\n",
                 argv[1], wav.sampleRate, wav.channels, frames, (double) frames / wav.sampleRate);
    for (bool lowLatency : { false, true })
        for (int block : blocks)
        {
            const auto m = process (wav, lowLatency, block);
            const int vocalRange = lowLatency ? 2 : 6;
            aura::TuneEngine latencyEngine;
            latencyEngine.prepare (wav.sampleRate, wav.channels, lowLatency, vocalRange);
            std::printf ("mode=%s range=%d block=%d latency=%d samples/%.3f ms input_peak=%.4f output_peak=%.4f "
                         "rms=%.4f/%.4f pitch_residual=%.1f/%.1f cents median, %.1f/%.1f cents p95 "
                         "voiced=%.1f/%.1f%% steps99=%.4f/%.4f maxstep=%.4f/%.4f clipped=%.5f%% invalid=%zu cpu=%.1f%% core\n",
                         lowLatency ? "LowLatency" : "Quality", vocalRange, block,
                         latencyEngine.getLatencySamples(),
                         latencyEngine.getLatencySamples() * 1000.0 / wav.sampleRate,
                         m.inputPeak, m.outputPeak, m.inputRms, m.outputRms,
                         m.inputPitchResidualMedian, m.outputPitchResidualMedian,
                         m.inputPitchResidual95, m.outputPitchResidual95,
                         m.inputVoicedPercent, m.outputVoicedPercent, m.inputStep99, m.outputStep99,
                         m.inputStepMax, m.outputStepMax, m.clipPercent, m.invalidSamples, m.realtimePercent);
        }
    return 0;
}
