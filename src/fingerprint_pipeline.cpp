// Copyright (C) 2026  Lukas Lalinsky
// Distributed under the MIT license, see the LICENSE file for details.

#include <chromaprint.h>
#include "fingerprint_pipeline.h"
#include "fingerprinter.h"
#include "fingerprinter_configuration.h"
#include "cp2/cp2_fingerprinter.h"

namespace chromaprint {

namespace {

// The classic chroma algorithms (TEST1 .. TEST5).
class ChromaPipeline : public FingerprintPipeline
{
public:
	explicit ChromaPipeline(FingerprinterConfiguration *config) : m_fingerprinter(config) {}

	bool Start(int sample_rate, int num_channels) override { return m_fingerprinter.Start(sample_rate, num_channels); }
	void Consume(const int16_t *input, int length) override { m_fingerprinter.Consume(input, length); }
	void Finish() override { m_fingerprinter.Finish(); }
	const std::vector<uint32_t> &GetFingerprint() const override { return m_fingerprinter.GetFingerprint(); }
	void ClearFingerprint() override { m_fingerprinter.ClearFingerprint(); }
	bool SetOption(const char *name, int value) override { return m_fingerprinter.SetOption(name, value); }

	int sample_rate() const override { return config()->sample_rate(); }
	int item_duration() const override { return config()->item_duration(); }
	int delay() const override { return config()->delay(); }

private:
	const FingerprinterConfiguration *config() const {
		return const_cast<Fingerprinter &>(m_fingerprinter).config();
	}

	Fingerprinter m_fingerprinter;
};

} // namespace

FingerprintPipeline *CreateFingerprintPipeline(int algorithm)
{
	if (algorithm == CHROMAPRINT_ALGORITHM_CP2) {
		return new cp2::Fingerprinter();
	}
	FingerprinterConfiguration *config = CreateFingerprinterConfiguration(algorithm);
	if (!config) {
		return 0;
	}
	return new ChromaPipeline(config);
}

}; // namespace chromaprint
