#include <gtest/gtest.h>
#include <stdint.h>
#include <cmath>
#include <cstring>
#include <vector>
#include "chromaprint.h"
#include "utils/scope_exit.h"

namespace chromaprint {

// 10 s at 11025 Hz: LCG noise plus a slow chirp, deterministic on every platform
static std::vector<int16_t> TestSignal()
{
	std::vector<int16_t> x(11025 * 10);
	uint32_t v = 12345;
	for (size_t i = 0; i < x.size(); i++) {
		v = v * 1664525u + 1013904223u;
		double t = double(i) / 11025;
		int noise = (int(v >> 16) - 32768) / 4;
		x[i] = int16_t(noise + int(8000 * std::sin(2 * M_PI * (200 + 30 * t) * t)));
	}
	return x;
}

static std::vector<uint32_t> RawFingerprint(const std::vector<int16_t> &x)
{
	ChromaprintContext *ctx = chromaprint_new(CHROMAPRINT_ALGORITHM_CP2);
	EXPECT_NE(nullptr, ctx);
	SCOPE_EXIT(chromaprint_free(ctx));
	EXPECT_EQ(1, chromaprint_start(ctx, 11025, 1));
	EXPECT_EQ(1, chromaprint_feed(ctx, x.data(), int(x.size())));
	EXPECT_EQ(1, chromaprint_finish(ctx));
	uint32_t *fp;
	int size;
	EXPECT_EQ(1, chromaprint_get_raw_fingerprint(ctx, &fp, &size));
	SCOPE_EXIT(chromaprint_dealloc(fp));
	return std::vector<uint32_t>(fp, fp + size);
}

TEST(CP2, Parameters)
{
	ChromaprintContext *ctx = chromaprint_new(CHROMAPRINT_ALGORITHM_CP2);
	ASSERT_NE(nullptr, ctx);
	SCOPE_EXIT(chromaprint_free(ctx));
	EXPECT_EQ(CHROMAPRINT_ALGORITHM_CP2, chromaprint_get_algorithm(ctx));
	EXPECT_EQ(11025, chromaprint_get_sample_rate(ctx));
	EXPECT_EQ(1365, chromaprint_get_item_duration(ctx));
	EXPECT_EQ((4 + 15) * 1365 + 2731, chromaprint_get_delay(ctx));
}

// Items from the reference implementation (fp-experiments, src/fpx/cp2.py) on the same signal.
TEST(CP2, MatchesReference)
{
	auto fp = RawFingerprint(TestSignal());
	ASSERT_EQ(59u, fp.size());
	const uint32_t expected[] = {0xd088e319U, 0xd0a8e319U, 0x50a8e259U, 0x5028e2fdU,
	                             0x50284afdU, 0x402c4afdU, 0x402c4effU, 0x003c4effU};
	for (int i = 0; i < 8; i++) {
		EXPECT_EQ(expected[i], fp[i]) << "item " << i;
	}
	EXPECT_EQ(0x00b3075bU, fp.back());
}

TEST(CP2, Silence)
{
	auto fp = RawFingerprint(std::vector<int16_t>(11025 * 5, 0));
	ASSERT_FALSE(fp.empty());
	for (auto item : fp) {
		EXPECT_EQ(0xf06c6e34U, item);
	}
}

TEST(CP2, EncodedHeader)
{
	auto x = TestSignal();
	ChromaprintContext *ctx = chromaprint_new(CHROMAPRINT_ALGORITHM_CP2);
	SCOPE_EXIT(chromaprint_free(ctx));
	ASSERT_EQ(1, chromaprint_start(ctx, 11025, 1));
	ASSERT_EQ(1, chromaprint_feed(ctx, x.data(), int(x.size())));
	ASSERT_EQ(1, chromaprint_finish(ctx));
	char *encoded;
	ASSERT_EQ(1, chromaprint_get_fingerprint(ctx, &encoded));
	SCOPE_EXIT(chromaprint_dealloc(encoded));
	uint32_t *fp;
	int size, algorithm;
	ASSERT_EQ(1, chromaprint_decode_fingerprint(encoded, int(strlen(encoded)), &fp, &size, &algorithm, 1));
	SCOPE_EXIT(chromaprint_dealloc(fp));
	EXPECT_EQ(CHROMAPRINT_ALGORITHM_CP2, algorithm);
	EXPECT_EQ(59, size);
}

}; // namespace chromaprint
