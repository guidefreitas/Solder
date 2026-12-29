// Convolution with a response that lasts seconds, without delay and without the bursts of work that make small audio buffers drop out.
// The start is a plain FIR; the rest is split into blocks of 64, 512 and 4096 samples. A block's sound is needed only one block after it
// was heard, and its transforms and products are spread evenly over that time.
#pragma once
#include <juce_dsp/juce_dsp.h>

class LongConvolver
{
public:
    /** ir: one channel, or two for left and right. rate is only kept for the caller. Allocates: not for the audio thread. */
    LongConvolver (const juce::AudioBuffer<float>& ir, double sampleRate) : rate (sampleRate), channels (juce::jlimit (1, 2, ir.getNumChannels()))
    {
        const int n = ir.getNumSamples(); for (int c = 0; c < channels; ++c) for (int i = 0; i < juce::jmin (n, taps); ++i) fir[(size_t) c][(size_t) (taps - 1 - i)] = ir.getSample (c, i);
        for (int k = 0; k < 3; ++k) if (const int from = 2 * sizes[k], to = k < 2 ? 2 * sizes[k + 1] : n; n > from) levels.push_back (std::make_unique<Level> (ir, channels, sizes[k], from, juce::jmin (n, to)));
        reset();
    }
    const double rate;

    /** Forgets what was ringing. shifted: does its larger pieces of work half a block later, so two of these playing side by side don't both do them at once. */
    void reset (bool shifted = false) noexcept { past.fill (0); for (auto& l : levels) l->reset (shifted); }

    /** in: one channel. left and right are replaced, and may not be the same memory as in. */
    void process (const float* in, float* left, float* right, int n) noexcept
    {
        float* out[] = { left, right };
        for (int pos = 0; pos < n;)
        {
            const int m = juce::jmin (n - pos, chunk); std::copy (in + pos, in + pos + m, past.begin() + taps - 1);
            for (int c = 0; c < channels; ++c) for (int i = 0; i < m; ++i) { const float *h = fir[(size_t) c].data(), *x = past.data() + i; float acc[8] = {}; for (int k = 0; k < taps; k += 8) for (int j = 0; j < 8; ++j) acc[j] += h[k + j] * x[k + j]; out[c][pos + i] = acc[0] + acc[1] + acc[2] + acc[3] + acc[4] + acc[5] + acc[6] + acc[7]; }
            std::copy (past.begin() + m, past.begin() + m + taps - 1, past.begin()); pos += m;
        }
        for (auto& l : levels) l->process (in, out, n);
        if (channels == 1) std::copy (left, left + n, right);
    }

private:
    static constexpr int sizes[] = { 64, 512, 4096 }, taps = 2 * sizes[0], chunk = 64;

    /** One stretch of the response, in blocks of P samples. While block b comes in, block b-1 is worked on and the result of b-2 is played, so the stretch starts 2P into the response. */
    struct Level
    {
        Level (const juce::AudioBuffer<float>& ir, int chans, int size, int from, int to) : P (size), channels (chans), parts ((to - from + P - 1) / P), bins (P + 1), fft (juce::roundToInt (std::log2 (2 * P)))
        {
            work.assign ((size_t) (4 * P), 0); recent.assign ((size_t) (2 * P), 0); frame = recent; spectra.assign ((size_t) (parts * bins * 2), 0);
            for (int c = 0; c < channels; ++c)
            {
                sum[c].assign ((size_t) (2 * bins), 0); ready[c].assign ((size_t) P, 0); playing[c] = ready[c]; response[c].assign (spectra.size(), 0);
                for (int k = 0; k < parts; ++k) { std::fill (work.begin(), work.end(), 0.0f); const int at = from + k * P, m = juce::jmin (P, to - at); std::copy (ir.getReadPointer (c, at), ir.getReadPointer (c, at) + m, work.begin()); transform (response[c].data() + k * bins * 2); }
            }
            fftWeight = 4 + 2 * (int) std::log2 (P) / 3; total = fftWeight * (1 + channels) + parts * channels;
        }
        void reset (bool shifted) noexcept { std::fill (recent.begin(), recent.end(), 0.0f); for (int c = 0; c < channels; ++c) { std::fill (ready[c].begin(), ready[c].end(), 0.0f); std::fill (playing[c].begin(), playing[c].end(), 0.0f); } pos = shifted ? P / 2 : 0; heard = 0; step = parts + 1 + channels; done = total; }
        void process (const float* in, float* const* out, int n) noexcept
        {
            while (n > 0)
            {
                const int m = juce::jmin (n, P - pos); std::copy (in, in + m, recent.begin() + P + pos); for (int c = 0; c < channels; ++c) juce::FloatVectorOperations::add (out[c] + offset, playing[c].data() + pos, m);
                pos += m; in += m; offset += m; n -= m; const int due = (int) ((juce::int64) total * pos / P); while (done < due) next();
                if (pos < P) continue;
                pos = 0; for (int c = 0; c < channels; ++c) { std::swap (playing[c], ready[c]); std::fill (sum[c].begin(), sum[c].end(), 0.0f); }
                std::copy (recent.begin(), recent.end(), frame.begin()); std::copy (recent.begin() + P, recent.end(), recent.begin()); newest = (newest + 1) % parts; heard = juce::jmin (heard + 1, parts); step = 0; done = 0;
            }
            offset = 0;
        }
    private:
        void transform (float* split) noexcept { fft.performRealOnlyForwardTransform (work.data(), true); for (int i = 0; i < bins; ++i) { split[i] = work[(size_t) (2 * i)]; split[bins + i] = work[(size_t) (2 * i + 1)]; } }
        void next() noexcept
        {
            if (step == 0) { std::copy (frame.begin(), frame.end(), work.begin()); transform (spectra.data() + newest * bins * 2); done += fftWeight; }
            else if (step <= parts)
            {
                const int k = step - 1; if (k < heard) for (int c = 0; c < channels; ++c)
                {
                    const float *x = spectra.data() + (newest - k + parts) % parts * bins * 2, *y = x + bins, *a = response[c].data() + k * bins * 2, *b = a + bins; float *re = sum[c].data(), *im = re + bins;
                    for (int i = 0; i < bins; ++i) { re[i] += x[i] * a[i] - y[i] * b[i]; im[i] += x[i] * b[i] + y[i] * a[i]; }
                }
                done += channels;
            }
            else
            {
                const int c = step - parts - 1; const float *re = sum[c].data(), *im = re + bins; for (int i = 0; i < bins; ++i) { work[(size_t) (2 * i)] = re[i]; work[(size_t) (2 * i + 1)] = im[i]; }
                fft.performRealOnlyInverseTransform (work.data()); std::copy (work.begin() + P, work.begin() + 2 * P, ready[c].begin()); done += fftWeight;
            }
            ++step;
        }
        const int P, channels, parts, bins; juce::dsp::FFT fft; int fftWeight = 0, total = 0, pos = 0, offset = 0, newest = 0, heard = 0, step = 0, done = 0;
        std::vector<float> work, recent, frame, spectra, response[2], sum[2], ready[2], playing[2];
    };
    const int channels; std::array<std::array<float, (size_t) taps>, 2> fir {}; std::array<float, (size_t) (taps - 1 + chunk)> past {}; std::vector<std::unique_ptr<Level>> levels;
};
