/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include <cxxtest/TestSuite.h>

#include "common/array.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/ptr.h"

#include "test/video/quicktime/codec3_vectors.h"
#include "test/video/quicktime/modern_icm_support.h"

// The codecs that the modern releases added to the five of the first ones, as the image compression
// manager uses them: what they ask for, which pictures they write into which displays, and what a
// release changes.

namespace QuickTimeCodec3IcmTest {

using namespace QuickTime;
using namespace QuickTimeModern;
using namespace QuickTimeModernIcmTest;
using namespace QuickTimeCodec3Vectors;

const OSType kMsvc = MKTAG('m', 's', 'v', 'c');
const OSType kFlic = MKTAG('f', 'l', 'i', 'c');
const OSType kYuv2 = MKTAG('y', 'u', 'v', '2');
const OSType kJpeg = MKTAG('j', 'p', 'e', 'g');
const OSType kSorenson = MKTAG('S', 'V', 'Q', '1');
const OSType kH263 = MKTAG('h', '2', '6', '3');

/**
 * A display with the codecs of a release, a description and the sequence that
 * draws with them.
 */
struct Drawing {
	IcmEnv env;
	SampleDescription description;
	Common::ScopedPtr<DecompressionSequence> sequence;
	ComponentResult error;

	Drawing(Version version, uint depth, uint16 width, uint16 height, OSType format, uint16 descriptionDepth) : env(version, depth, width, height),
			description(fakeDescription(width, height, descriptionDepth, format)), error(kNoErr) {
		registerModernCodecs(env.components, env.version, env.capabilities);
	}

	bool begin() {
		sequence.reset(env.icm.beginSequence(description, env.destination(), env.compositor, error));
		return sequence != nullptr;
	}

	ComponentResult draw(const byte *data, uint32 size, uint32 flags = 0) {
		FrameOutcome outcome;
		return sequence->decompressFrame(data, size, flags, outcome);
	}

	void colorAt(int x, int y, byte &red, byte &green, byte &blue) {
		const Graphics::Surface &surface = env.compositor.surface();
		surface.format.colorToRGB(surface.getPixel(x, y), red, green, blue);
	}
};

/** The colour that a display of 15 bits shows for a component of 5 bits. */
inline byte expand5(uint value) {
	return (byte)((value << 3) | (value >> 2));
}

/** The md5 of the entries that the display has now, as a string. */
inline Common::String entriesDigest(IcmEnv &env, int width, int height) {
	Common::Array<byte> entries;
	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++)
			entries.push_back((byte)pixelAt(env, x, y));
	}

	Common::MemoryReadStream stream(entries.data(), entries.size());
	return Common::computeStreamMD5AsString(stream);
}

} // End of namespace QuickTimeCodec3IcmTest

class QuickTimeCodec3IcmTestSuite : public CxxTest::TestSuite {
public:
	void setUp() { _world.reset(new QuickTimeModernIcmTest::IcmWorld()); }
	void tearDown() { _world.reset(); }

	void test_the_codecs_answer_with_the_speeds_of_their_modules() {
		using namespace QuickTimeCodec3IcmTest;
		static const struct {
			OSType format;
			uint32 speed;
		} kCodecs[4] = {{kMsvc, 199}, {kFlic, 200}, {kYuv2, 200}, {kJpeg, 400}};

		static const Version kVersions[3] = {kVersion3_0, kVersion4_12, kVersion5_02};
		for (uint v = 0; v < ARRAYSIZE(kVersions); v++) {
			IcmEnv env(kVersions[v]);
			registerModernCodecs(env.components, env.version, env.capabilities);
			for (uint i = 0; i < ARRAYSIZE(kCodecs); i++) {
				CodecCandidate candidate;
				TS_ASSERT_EQUALS(env.icm.selectCodec(kCodecs[i].format, 0, candidate), kNoErr);
				TS_ASSERT_EQUALS(candidate.score, kCodecs[i].speed);
			}
		}
	}

	void test_microsoft_video_1_writes_15_bit_words_and_the_icm_converts_them_for_a_display_of_32_bits() {
		using namespace QuickTimeCodec3IcmTest;
		Drawing drawing(kVersion3_0, 32, 8, 8, kMsvc, 16);
		TS_ASSERT(drawing.begin());
		if (!drawing.sequence)
			return;

		TS_ASSERT_EQUALS(drawing.sequence->path(), DecompressionSequence::kPathIntermediate);
		TS_ASSERT_EQUALS(drawing.sequence->decodeFormat(), (OSType)kPixel16LE555);
		TS_ASSERT_EQUALS(drawing.sequence->wants().pixelFormats.size(), 1u);
		TS_ASSERT_EQUALS(drawing.draw(kMsvc16Sample, sizeof(kMsvc16Sample)), kNoErr);

		for (int y = 0; y < 8; y++) {
			for (int x = 0; x < 8; x++) {
				byte red, green, blue;
				drawing.colorAt(x, y, red, green, blue);
				const uint16 word = kMsvc16Picture[y * 8 + x];
				TS_ASSERT_EQUALS(red, expand5((word >> 10) & 0x1F));
				TS_ASSERT_EQUALS(green, expand5((word >> 5) & 0x1F));
				TS_ASSERT_EQUALS(blue, expand5(word & 0x1F));
			}
		}
	}

	void test_microsoft_video_1_draws_straight_into_a_display_of_15_bits() {
		using namespace QuickTimeCodec3IcmTest;
		Drawing drawing(kVersion4_12, 15, 8, 8, kMsvc, 16);
		TS_ASSERT(drawing.begin());
		if (!drawing.sequence)
			return;

		TS_ASSERT_EQUALS(drawing.sequence->path(), DecompressionSequence::kPathDirect);
		TS_ASSERT_EQUALS(drawing.draw(kMsvc16Sample, sizeof(kMsvc16Sample)), kNoErr);

		for (int y = 0; y < 8; y++) {
			for (int x = 0; x < 8; x++)
				TS_ASSERT_EQUALS(pixelAt(drawing.env, x, y), (uint32)kMsvc16Picture[y * 8 + x]);
		}
	}

	void test_microsoft_video_1_of_8_bits_names_the_colours_of_its_table() {
		using namespace QuickTimeCodec3IcmTest;
		Drawing drawing(kVersion5_02, 32, 8, 8, kMsvc, 8);

		// a table of its own in the description: entry i is the colour (8 i, 4 i, 2 i) mod 256,
		// with 16 bit components
		drawing.description.video.clutId = 0;
		drawing.description.video.hasColorTable = true;
		for (uint i = 0; i < 256; i++) {
			ColorTableEntry entry;
			entry.value = (uint16)i;
			entry.red = (uint16)(((8 * i) & 0xFF) << 8);
			entry.green = (uint16)(((4 * i) & 0xFF) << 8);
			entry.blue = (uint16)(((2 * i) & 0xFF) << 8);
			drawing.description.video.colorTable.entries.push_back(entry);
		}

		TS_ASSERT(drawing.begin());
		if (!drawing.sequence)
			return;

		TS_ASSERT_EQUALS(drawing.draw(kMsvc8Sample, sizeof(kMsvc8Sample)), kNoErr);
		for (int y = 0; y < 8; y++) {
			for (int x = 0; x < 8; x++) {
				const uint index = kMsvc8Picture[y * 8 + x];
				byte red, green, blue;
				drawing.colorAt(x, y, red, green, blue);
				TS_ASSERT_EQUALS((uint)red, (8 * index) & 0xFF);
				TS_ASSERT_EQUALS((uint)green, (4 * index) & 0xFF);
				TS_ASSERT_EQUALS((uint)blue, (2 * index) & 0xFF);
			}
		}
	}

	void test_autodesk_animator_writes_the_format_of_the_display_when_it_knows_it_and_32_bits_else() {
		using namespace QuickTimeCodec3IcmTest;
		static const struct {
			uint depth;
			OSType written;
		} kDisplays[5] = {{32, kPixel32BGRA}, {24, kPixel24RGB}, {15, kPixel16LE555}, {8, kPixel8Indexed}, {4, kPixel32BGRA}};

		for (uint i = 0; i < ARRAYSIZE(kDisplays); i++) {
			Drawing drawing(kVersion3_0, kDisplays[i].depth, 8, 4, kFlic, 24);
			TS_ASSERT(drawing.begin());
			if (!drawing.sequence)
				return;

			TS_ASSERT_EQUALS(drawing.sequence->wants().pixelFormats.size(), 1u);
			TS_ASSERT_EQUALS(drawing.sequence->wants().pixelFormats[0], kDisplays[i].written);
		}
	}

	void test_autodesk_animator_writes_the_entries_that_the_lookup_of_a_display_of_256_colours_gives() {
		using namespace QuickTimeCodec3IcmTest;
		static const Version kVersions[3] = {kVersion3_0, kVersion4_12, kVersion5_02};

		// the frames go straight into the display, or through the picture of the sequence
		for (uint buffer = 0; buffer < 2; buffer++) {
			for (uint v = 0; v < ARRAYSIZE(kVersions); v++) {
				Drawing drawing(kVersions[v], 8, 8, 4, kFlic, 24);
				TS_ASSERT(drawing.begin());
				if (!drawing.sequence)
					return;

				TS_ASSERT((drawing.sequence->wants().flags & kIcmCanRemapColor) != 0);
				TS_ASSERT_EQUALS(drawing.sequence->path(), DecompressionSequence::kPathDirect);
				for (uint frame = 0; frame < 2; frame++) {
					const bool first = frame == 0;
					const uint32 flags = buffer ? (uint32)kFrameUseImageBuffer : 0;
					TS_ASSERT_EQUALS(drawing.draw(first ? kFlicFrame1 : kFlicFrame2, first ? sizeof(kFlicFrame1) : sizeof(kFlicFrame2), flags), kNoErr);
					for (int y = 0; y < 4; y++) {
						for (int x = 0; x < 8; x++)
							TS_ASSERT_EQUALS(pixelAt(drawing.env, x, y), (uint32)kFlicEntries[v][frame][y * 8 + x]);
					}
				}
			}
		}
	}

	void test_autodesk_animator_draws_the_pictures_of_its_frames_and_a_picture_of_15_bits_cuts_the_colours() {
		using namespace QuickTimeCodec3IcmTest;
		static const uint kDepths[3] = {32, 24, 15};
		for (uint d = 0; d < ARRAYSIZE(kDepths); d++) {
			Drawing drawing(kVersion4_12, kDepths[d], 8, 4, kFlic, 24);
			TS_ASSERT(drawing.begin());
			if (!drawing.sequence)
				return;

			TS_ASSERT_EQUALS(drawing.draw(kFlicFrame1, sizeof(kFlicFrame1)), kNoErr);
			TS_ASSERT_EQUALS(drawing.draw(kFlicFrame2, sizeof(kFlicFrame2)), kNoErr);
			for (int y = 0; y < 4; y++) {
				for (int x = 0; x < 8; x++) {
					byte red, green, blue;
					drawing.colorAt(x, y, red, green, blue);
					const byte *expected = kFlicPicture2 + (y * 8 + x) * 3;
					if (kDepths[d] == 15) {
						TS_ASSERT_EQUALS(red, expand5(expected[0] >> 3));
						TS_ASSERT_EQUALS(green, expand5(expected[1] >> 3));
						TS_ASSERT_EQUALS(blue, expand5(expected[2] >> 3));
					} else {
						TS_ASSERT_EQUALS(red, expected[0]);
						TS_ASSERT_EQUALS(green, expected[1]);
						TS_ASSERT_EQUALS(blue, expected[2]);
					}
				}
			}
		}
	}

	void test_component_video_converts_for_displays_of_32_24_and_15_bits_without_a_stop_at_15_bits() {
		using namespace QuickTimeCodec3IcmTest;
		static const uint kDepths[3] = {32, 24, 15};
		// a surface with 24 bit pixels, red first, is a bitmap of memory: the codec gives 15 bit words to the converters
		static const OSType kWritten[3] = {kPixel32BGRA, kPixel16LE555, kPixel16LE555};
		for (uint d = 0; d < ARRAYSIZE(kDepths); d++) {
			Drawing drawing(kVersion3_0, kDepths[d], 4, 4, kYuv2, 24);
			TS_ASSERT(drawing.begin());
			if (!drawing.sequence)
				return;

			TS_ASSERT_EQUALS(drawing.sequence->wants().pixelFormats[0], kWritten[d]);
			TS_ASSERT_EQUALS(drawing.draw(kYuv2Sample, sizeof(kYuv2Sample)), kNoErr);
			for (int y = 0; y < 4; y++) {
				for (int x = 0; x < 4; x++) {
					byte red, green, blue;
					drawing.colorAt(x, y, red, green, blue);
					const byte *expected = kYuv2Picture + (y * 4 + x) * 3;
					if (kWritten[d] == kPixel16LE555) {
						TS_ASSERT_EQUALS(red, expand5(expected[0] >> 3));
						TS_ASSERT_EQUALS(green, expand5(expected[1] >> 3));
						TS_ASSERT_EQUALS(blue, expand5(expected[2] >> 3));
					} else {
						TS_ASSERT_EQUALS(red, expected[0]);
						TS_ASSERT_EQUALS(green, expected[1]);
						TS_ASSERT_EQUALS(blue, expected[2]);
					}
				}
			}
		}
	}

	void test_component_video_of_an_indexed_display_goes_through_15_bit_words_for_a_plain_copy() {
		using namespace QuickTimeCodec3IcmTest;
		Drawing drawing(kVersion3_0, 8, 4, 4, kYuv2, 24);
		TS_ASSERT(drawing.begin());
		if (!drawing.sequence)
			return;

		TS_ASSERT_EQUALS(drawing.sequence->wants().pixelFormats[0], (OSType)kPixel16LE555);
		TS_ASSERT_EQUALS(drawing.draw(kYuv2Sample, sizeof(kYuv2Sample)), kNoErr);
	}

	void test_component_video_makes_the_entries_of_a_display_of_256_colours_for_a_dithering_copy() {
		using namespace QuickTimeCodec3IcmTest;
		static const Version kVersions[3] = {kVersion3_0, kVersion4_12, kVersion5_02};
		for (uint v = 0; v < ARRAYSIZE(kVersions); v++) {
			Drawing drawing(kVersions[v], 8, 4, 4, kYuv2, 24);
			TS_ASSERT(drawing.begin());
			if (!drawing.sequence)
				return;

			GraphicsMode mode;
			mode.mode = kModeDitherCopy;
			drawing.sequence->setTransferMode(mode);
			TS_ASSERT_EQUALS(drawing.draw(kYuv2Sample, sizeof(kYuv2Sample)), kNoErr);
			TS_ASSERT_EQUALS(drawing.sequence->wants().pixelFormats[0], (OSType)kPixel8Indexed);
			TS_ASSERT((drawing.sequence->wants().flags & kIcmCanScale) != 0);

			// the noise of 3.0 is a constant, the later releases have a table of it
			for (int y = 0; y < 4; y++) {
				for (int x = 0; x < 4; x++)
					TS_ASSERT_EQUALS(pixelAt(drawing.env, x, y), (uint32)kYuv2Entries[v][y * 4 + x]);
			}
		}
	}

	void test_sorenson_video_1_of_4_1_2_and_5_02_makes_the_entries_of_a_display_of_256_colours_for_a_dithering_copy() {
		using namespace QuickTimeCodec3IcmTest;
		static const Version kVersions[2] = {kVersion4_12, kVersion5_02};
		const struct {
			const byte *data;
			uint32 size;
		} kFrames[4] = {{kSorensonFrame0, sizeof(kSorensonFrame0)}, {kSorensonFrame1, sizeof(kSorensonFrame1)},
			{kSorensonFrame2, sizeof(kSorensonFrame2)}, {kSorensonFrame3, sizeof(kSorensonFrame3)}};
		for (uint v = 0; v < ARRAYSIZE(kVersions); v++) {
			Drawing drawing(kVersions[v], 8, 16, 16, kSorenson, 24);
			TS_ASSERT(drawing.begin());
			if (!drawing.sequence)
				return;

			GraphicsMode mode;
			mode.mode = kModeDitherCopy;
			drawing.sequence->setTransferMode(mode);
			for (uint f = 0; f < ARRAYSIZE(kFrames); f++) {
				TS_ASSERT_EQUALS(drawing.draw(kFrames[f].data, kFrames[f].size), kNoErr);
				TS_ASSERT_EQUALS(drawing.sequence->wants().pixelFormats[0], (OSType)kPixel8Indexed);
				TS_ASSERT_EQUALS(entriesDigest(drawing.env, 16, 16), Common::String(kSorensonEntries[f]));
			}
		}
	}

	void test_h263_of_3_0_makes_the_entries_of_a_display_of_256_colours_for_a_dithering_copy() {
		using namespace QuickTimeCodec3IcmTest;
		const struct {
			const byte *data;
			uint32 size;
		} kPictures[5] = {{kH263PictureA, sizeof(kH263PictureA)}, {kH263PictureB, sizeof(kH263PictureB)},
			{kH263PictureG, sizeof(kH263PictureG)}, {kH263PictureC, sizeof(kH263PictureC)}, {kH263PictureF, sizeof(kH263PictureF)}};
		Drawing drawing(kVersion3_0, 8, 128, 96, kH263, 24);
		TS_ASSERT(drawing.begin());
		if (!drawing.sequence)
			return;

		GraphicsMode mode;
		mode.mode = kModeDitherCopy;
		drawing.sequence->setTransferMode(mode);
		for (uint i = 0; i < ARRAYSIZE(kPictures); i++) {
			TS_ASSERT_EQUALS(drawing.draw(kPictures[i].data, kPictures[i].size), kNoErr);
			TS_ASSERT_EQUALS(drawing.sequence->wants().pixelFormats[0], (OSType)kPixel8Indexed);
			TS_ASSERT_EQUALS(entriesDigest(drawing.env, 128, 96), Common::String(kH263Entries[i]));
		}
	}

	void test_photo_jpeg_of_each_release_makes_its_pictures_for_a_display_of_32_bits() {
		using namespace QuickTimeCodec3IcmTest;
		static const Version kVersions[3] = {kVersion3_0, kVersion4_12, kVersion5_02};
		for (uint v = 0; v < ARRAYSIZE(kVersions); v++) {
			Drawing drawing(kVersions[v], 32, 16, 16, kJpeg, 24);
			TS_ASSERT(drawing.begin());
			if (!drawing.sequence)
				return;

			TS_ASSERT_EQUALS(drawing.sequence->wants().pixelFormats[0], (OSType)kPixel32BGRA);
			TS_ASSERT_EQUALS(drawing.draw(kJpeg420, sizeof(kJpeg420)), kNoErr);

			const byte *rows = kVersions[v] == kVersion3_0 ? kJpeg420Rows3 : kJpeg420Rows4;
			for (int y = 0; y < 16; y++) {
				for (int x = 0; x < 16; x++) {
					byte red, green, blue;
					drawing.colorAt(x, y, red, green, blue);
					const byte *expected = rows + ((y / 8) * 16 + x) * 3;
					TS_ASSERT_EQUALS(red, expected[0]);
					TS_ASSERT_EQUALS(green, expected[1]);
					TS_ASSERT_EQUALS(blue, expected[2]);
				}
			}
		}
	}

	void test_photo_jpeg_for_a_display_of_15_bits_has_the_colours_of_3_0_in_every_release() {
		using namespace QuickTimeCodec3IcmTest;
		static const Version kVersions[3] = {kVersion3_0, kVersion4_12, kVersion5_02};
		for (uint v = 0; v < ARRAYSIZE(kVersions); v++) {
			Drawing drawing(kVersions[v], 15, 16, 16, kJpeg, 24);
			TS_ASSERT(drawing.begin());
			if (!drawing.sequence)
				return;

			TS_ASSERT_EQUALS(drawing.sequence->wants().pixelFormats[0], (OSType)kPixel16LE555);
			TS_ASSERT_EQUALS(drawing.draw(kJpeg420, sizeof(kJpeg420)), kNoErr);

			for (int y = 0; y < 16; y++) {
				for (int x = 0; x < 16; x++) {
					byte red, green, blue;
					drawing.colorAt(x, y, red, green, blue);
					const byte *expected = kJpeg420Rows3 + ((y / 8) * 16 + x) * 3;
					TS_ASSERT_EQUALS(red, expand5(expected[0] >> 3));
					TS_ASSERT_EQUALS(green, expand5(expected[1] >> 3));
					TS_ASSERT_EQUALS(blue, expand5(expected[2] >> 3));
				}
			}
		}
	}

	void test_photo_jpeg_refuses_a_picture_that_is_not_24_32_or_40_bits_deep() {
		using namespace QuickTimeCodec3IcmTest;
		Drawing drawing(kVersion3_0, 32, 16, 16, kJpeg, 16);
		TS_ASSERT(!drawing.begin());
		TS_ASSERT(drawing.error != kNoErr);
	}

private:
	Common::ScopedPtr<QuickTimeModernIcmTest::IcmWorld> _world;
};
