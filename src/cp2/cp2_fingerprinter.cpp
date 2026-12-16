// Copyright (C) 2026  Lukas Lalinsky
// Distributed under the MIT license, see the LICENSE file for details.

#include <cmath>
#include <cstring>
#include "cp2/cp2_fingerprinter.h"
#include "cp2/cp2_weights.h"

namespace chromaprint {
namespace cp2 {

// ------------------------------------------------------------------ bands

BandEnergy::BandEnergy(FeatureVectorConsumer *consumer) : m_features(kBands), m_consumer(consumer)
{
	// geometric edges 50 Hz .. 4 kHz; a bin belongs to the band whose [lo, hi) holds its frequency
	// (every band holds at least 4 bins at 4096 / 11025 Hz)
	const double fmin = 50.0, fmax = 4000.0;
	for (int b = 0; b < kBands; b++) {
		double lo = fmin * std::pow(fmax / fmin, double(b) / kBands);
		double hi = fmin * std::pow(fmax / fmin, double(b + 1) / kBands);
		if (b == kBands - 1) {
			hi = fmax;
		}
		m_begin[b] = int(std::ceil(lo * kFrameSize / kSampleRate));
		m_end[b] = int(std::ceil(hi * kFrameSize / kSampleRate));
	}
}

void BandEnergy::Consume(const FFTFrame &frame)
{
	for (int b = 0; b < kBands; b++) {
		double s = 0.0;
		for (int i = m_begin[b]; i < m_end[b]; i++) {
			s += frame[i];
		}
		m_features[b] = s;
	}
	m_consumer->Consume(m_features);
}

// ------------------------------------------------------------------ FIR

static const double kFir[kTaps] = {0.25, 0.75, 1.0, 0.75, 0.25};

BandFilter::BandFilter(FeatureVectorConsumer *consumer) : m_count(0), m_result(kBands), m_consumer(consumer) {}

void BandFilter::Reset()
{
	m_count = 0;
}

void BandFilter::Consume(std::vector<double> &features)
{
	std::memcpy(m_buffer[m_count % kTaps], features.data(), sizeof(double) * kBands);
	m_count++;
	if (m_count < kTaps) {
		return;
	}
	for (int b = 0; b < kBands; b++) {
		m_result[b] = 0.0;
	}
	for (int j = 0; j < kTaps; j++) {
		const double *row = m_buffer[(m_count - kTaps + j) % kTaps];
		for (int b = 0; b < kBands; b++) {
			m_result[b] += kFir[j] * row[b];
		}
	}
	m_consumer->Consume(m_result);
}

// ------------------------------------------------------------------ hash

Hasher::Hasher()
{
	Reset();
}

void Hasher::Reset()
{
	m_pos = 0;
	m_count = 0;
	m_items.clear();
}

void Hasher::Consume(std::vector<double> &features)
{
	// write the frame to ring slot m_pos and its copy at m_pos + 16; after advancing m_pos, rows m_pos .. m_pos + 15
	// are the last 16 frames, oldest first
	float row[kBands];
	for (int b = 0; b < kBands; b++) {
		row[b] = float(std::log10(features[b] + 1e-3));
	}
	std::memcpy(m_ring[m_pos], row, sizeof(row));
	std::memcpy(m_ring[m_pos + kWindow], row, sizeof(row));
	m_pos = (m_pos + 1) % kWindow;
	if (++m_count < kWindow) {
		return;
	}
	const float *p = m_ring[m_pos];
	uint32_t item = 0;
	for (int k = 0; k < kBits; k++) {
		const float *w = kWeights[k];
		// 8 partial sums in a fixed order: vectorises without -ffast-math and gives the same result everywhere
		float acc[8] = {0, 0, 0, 0, 0, 0, 0, 0};
		for (int i = 0; i < kDim; i += 8) {
			for (int l = 0; l < 8; l++) {
				acc[l] += p[i + l] * w[i + l];
			}
		}
		float z = ((acc[0] + acc[4]) + (acc[1] + acc[5])) + ((acc[2] + acc[6]) + (acc[3] + acc[7]));
		item = (item << 1) | (z > kThresholds[k] ? 1u : 0u);
	}
	m_items.push_back(item);
}

// ------------------------------------------------------------------ pipeline

Fingerprinter::Fingerprinter()
	: m_filter(&m_hasher), m_bands(&m_filter), m_fft(kFrameSize, kOverlap, &m_bands), m_audio(kSampleRate, &m_fft) {}

bool Fingerprinter::Start(int sample_rate, int num_channels)
{
	if (!m_audio.Reset(sample_rate, num_channels)) {
		return false;
	}
	m_fft.Reset();
	m_filter.Reset();
	m_hasher.Reset();
	return true;
}

void Fingerprinter::Consume(const int16_t *input, int length)
{
	m_audio.Consume(input, length);
}

void Fingerprinter::Finish()
{
	m_audio.Flush();
}

}; // namespace cp2
}; // namespace chromaprint
