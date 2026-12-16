// Copyright (C) 2026  Lukas Lalinsky
// Distributed under the MIT license, see the LICENSE file for details.

// CP2: a fingerprint in Chromaprint's format (one 32-bit item every 1365 samples at 11025 Hz, the top 28 bits used
// as the lookup key) with a learned hash in place of chroma + Haar classifiers.
//
// It shares Chromaprint's front end and nothing after it:
//   AudioProcessor (resample to 11025 Hz, mono) -> FFT (4096, hop 1365, Hamming / 32767, power spectrum)
//   -> BandEnergy  24 bands, geometric edges 50 Hz .. 4 kHz, summed bin power
//   -> BandFilter  5-tap FIR over time on the band powers: 0.25 0.75 1 0.75 0.25
//   -> Hasher      L = log10(E + 0.001); window of the last 16 frames = 384 values (oldest frame first);
//                  bit k (k = 0 is the MSB) = window . W[k] > T[k]
// W and T are learned (generalised eigenvectors of reference vs degraded patches, thresholds at the medians);
// they are in cp2_weights.h. Reference implementation and training: fp-experiments, src/fpx/cp2.py.

#ifndef CHROMAPRINT_CP2_FINGERPRINTER_H_
#define CHROMAPRINT_CP2_FINGERPRINTER_H_

#include <stdint.h>
#include <vector>

#include "audio_processor.h"
#include "feature_vector_consumer.h"
#include "fft.h"
#include "fft_frame_consumer.h"
#include "fingerprint_pipeline.h"

namespace chromaprint {
namespace cp2 {

constexpr int kSampleRate = 11025;
constexpr int kFrameSize = 4096;
constexpr int kOverlap = kFrameSize - kFrameSize / 3;  // hop 1365, as Chromaprint
constexpr int kItemDuration = kFrameSize - kOverlap;
constexpr int kBands = 24;
constexpr int kTaps = 5;
constexpr int kWindow = 16;
constexpr int kDim = kBands * kWindow;  // 384
constexpr int kBits = 32;

// Power spectrum -> 24 band powers.
class BandEnergy : public FFTFrameConsumer
{
public:
	explicit BandEnergy(FeatureVectorConsumer *consumer);
	void Consume(const FFTFrame &frame) override;

private:
	int m_begin[kBands], m_end[kBands];  // FFT bins [begin, end) per band
	std::vector<double> m_features;
	FeatureVectorConsumer *m_consumer;
};

// 5-tap FIR over time on the band powers.
class BandFilter : public FeatureVectorConsumer
{
public:
	explicit BandFilter(FeatureVectorConsumer *consumer);
	void Reset();
	void Consume(std::vector<double> &features) override;

private:
	double m_buffer[kTaps][kBands];
	int m_count;
	std::vector<double> m_result;
	FeatureVectorConsumer *m_consumer;
};

// Filtered band powers -> 32-bit items.
class Hasher : public FeatureVectorConsumer
{
public:
	Hasher();
	void Reset();
	void Consume(std::vector<double> &features) override;
	const std::vector<uint32_t> &fingerprint() const { return m_items; }
	void ClearFingerprint() { m_items.clear(); }

private:
	// the last 16 log frames, each stored twice so that the window is always contiguous: rows [m_pos, m_pos + 16)
	alignas(32) float m_ring[2 * kWindow][kBands];
	int m_pos;
	int m_count;
	std::vector<uint32_t> m_items;
};

class Fingerprinter : public FingerprintPipeline
{
public:
	Fingerprinter();

	bool Start(int sample_rate, int num_channels) override;
	void Consume(const int16_t *input, int length) override;
	void Finish() override;
	const std::vector<uint32_t> &GetFingerprint() const override { return m_hasher.fingerprint(); }
	void ClearFingerprint() override { m_hasher.ClearFingerprint(); }
	bool SetOption(const char *name, int value) override { return false; }

	int sample_rate() const override { return kSampleRate; }
	int item_duration() const override { return kItemDuration; }
	int delay() const override { return ((kTaps - 1) + (kWindow - 1)) * kItemDuration + kOverlap; }

private:
	Hasher m_hasher;
	BandFilter m_filter;
	BandEnergy m_bands;
	FFT m_fft;
	AudioProcessor m_audio;
};

}; // namespace cp2
}; // namespace chromaprint

#endif
