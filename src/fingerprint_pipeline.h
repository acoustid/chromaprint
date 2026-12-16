// Copyright (C) 2026  Lukas Lalinsky
// Distributed under the MIT license, see the LICENSE file for details.

#ifndef CHROMAPRINT_FINGERPRINT_PIPELINE_H_
#define CHROMAPRINT_FINGERPRINT_PIPELINE_H_

#include <stdint.h>
#include <vector>

namespace chromaprint {

// What the public API needs from a fingerprinting algorithm. The classic chroma pipeline (Fingerprinter) and CP2
// (cp2/) are separate implementations behind this interface; see CreateFingerprintPipeline.
class FingerprintPipeline
{
public:
	virtual ~FingerprintPipeline() {}

	virtual bool Start(int sample_rate, int num_channels) = 0;
	virtual void Consume(const int16_t *input, int length) = 0;
	virtual void Finish() = 0;
	virtual const std::vector<uint32_t> &GetFingerprint() const = 0;
	virtual void ClearFingerprint() = 0;
	virtual bool SetOption(const char *name, int value) = 0;

	virtual int sample_rate() const = 0;
	// samples (at sample_rate) between consecutive items
	virtual int item_duration() const = 0;
	// samples from the start of the audio to the start of the first item's window
	virtual int delay() const = 0;
};

// Returns 0 for an unknown algorithm.
FingerprintPipeline *CreateFingerprintPipeline(int algorithm);

}; // namespace chromaprint

#endif
