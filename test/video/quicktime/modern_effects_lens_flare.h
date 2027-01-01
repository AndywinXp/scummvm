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

#include "common/ptr.h"

#include "test/video/quicktime/modern_sprite_support.h"
#include "video/quicktime/modern/effects.h"
#include "video/quicktime/modern/errors.h"

// The lens flare effect on small pictures: what each kind of sample adds to the picture of its only
// source.

namespace QuickTimeModernEffectsLensFlareTest {

typedef QuickTimeModernSpriteTest::Bytes Bytes;
using namespace QuickTimeModernSpriteTest;

const int kSize = 32;

// What the track gives the effect: one picture of a flat colour and a time
class Context : public QuickTimeModern::EffectContext {
public:
	Context(byte blue, byte green, byte red) {
		timing.scale = 600;
		timing.virtualDuration = 1200;
		Graphics::PixelFormat format;
		QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
		_picture.create(kSize, kSize, format);
		for (int y = 0; y < kSize; y++) {
			for (int x = 0; x < kSize; x++) {
				byte *pixel = static_cast<byte *>(_picture.getBasePtr(x, y));
				pixel[0] = blue;
				pixel[1] = green;
				pixel[2] = red;
				pixel[3] = 0xFF;
			}
		}
	}

	~Context() override { _picture.free(); }

	const QuickTimeModern::EffectTime &frameTime() const override { return timing; }

	const Graphics::Surface *source(QuickTime::OSType name, int width, int height) override {
		return name == MKTAG('s', 'r', 'c', 'A') ? &_picture : nullptr;
	}

	QuickTimeModern::EffectTime timing;

private:
	Graphics::Surface _picture;
};

Bytes number(QuickTime::OSType type, int32 id, uint32 value) {
	return leaf(type, id, bytes32(value));
}

// The atoms of a container are in the order of their types, then of their ids, as in a container
// that QuickTime wrote
void sortAtoms(Common::Array<Bytes> &atoms) {
	for (uint i = 1; i < atoms.size(); i++) {
		for (uint j = i; j > 0; j--) {
			bool before = false;
			for (uint k = 4; k < 12; k++) {
				if (atoms[j][k] != atoms[j - 1][k]) {
					before = atoms[j][k] < atoms[j - 1][k];
					break;
				}
			}

			if (!before)
				break;

			Bytes swap = atoms[j];
			atoms[j] = atoms[j - 1];
			atoms[j - 1] = swap;
		}
	}
}

Bytes sample(Common::Array<Bytes> flareAtoms, const Common::Array<Bytes> &globals) {
	Common::Array<Bytes> children;
	children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 1, bytes32(MKTAG('s', 'r', 'c', 'A'))));
	children.push_back(leaf(MKTAG('s', 'r', 'c', 's'), 1, bytes32(1)));
	for (uint i = 0; i < globals.size(); i++)
		children.push_back(globals[i]);

	if (flareAtoms.size()) {
		sortAtoms(flareAtoms);
		children.push_back(node(MKTAG('l', 'e', 'n', 's'), 1, flareAtoms));
	}

	children.push_back(leaf(MKTAG('w', 'h', 'a', 't'), 1, bytes32(MKTAG('l', 'e', 'n', 's'))));
	sortAtoms(children);
	return container(node(MKTAG('s', 'e', 'a', 'n'), 1, children));
}

class Picture {
public:
	Picture() : _result(0) {
		Graphics::PixelFormat format;
		QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
		_picture.create(kSize, kSize, format);
	}

	~Picture() { _picture.free(); }

	QuickTime::ComponentResult render(Context &context, const Bytes &data, QuickTime::Version version = QuickTime::kVersion4_12) {
		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createLensFlareEffect(version));
		QuickTime::SampleDescription description;
		description.kind = QuickTime::kMediaVideo;
		description.format = MKTAG('l', 'e', 'n', 's');
		description.video.width = kSize;
		description.video.height = kSize;

		QuickTimeModern::IcmFrame frame;
		frame.description = &description;
		frame.data = data.data();
		frame.size = data.size();
		frame.destination = &_picture;
		frame.effect = &context;

		uint16 completion = 0;
		_result = codec->bandDecompress(nullptr, frame, completion);
		return _result;
	}

	// The channels of a pixel: blue, green, red
	const byte *pixel(int x, int y) const { return static_cast<const byte *>(_picture.getBasePtr(x, y)); }

private:
	Graphics::Surface _picture;
	QuickTime::ComponentResult _result;
};

// One flare of the type given, with the colour and the size, in the order that the sample needs
Common::Array<Bytes> flare(uint32 type, uint32 size, const Bytes &color, uint32 location = 0, uint32 repeats = 1) {
	Common::Array<Bytes> atoms;
	atoms.push_back(number(MKTAG('f', 'c', 'n', 't'), 1, repeats));
	if (color.size())
		atoms.push_back(leaf(MKTAG('f', 'l', 'r', 'c'), 1, color));

	atoms.push_back(number(MKTAG('f', 's', 'i', 'z'), 1, size));
	atoms.push_back(number(MKTAG('f', 't', 'y', 'p'), 1, type));
	atoms.push_back(number(MKTAG('f', 'y', 'l', 'c'), 1, location));
	return atoms;
}

Bytes color(uint16 red, uint16 green, uint16 blue) {
	Bytes bytes;
	QuickTimeModernSpriteTest::put16(bytes, red);
	QuickTimeModernSpriteTest::put16(bytes, green);
	QuickTimeModernSpriteTest::put16(bytes, blue);
	return bytes;
}

} // End of namespace QuickTimeModernEffectsLensFlareTest

class QuickTimeModernEffectsLensFlareTestSuite : public CxxTest::TestSuite {
public:
	void test_a_sample_without_flares_shows_the_source() {
		using namespace QuickTimeModernEffectsLensFlareTest;

		Context context(0x10, 0x20, 0x30);
		Picture picture;
		TS_ASSERT_EQUALS(picture.render(context, sample(Common::Array<Bytes>(), Common::Array<Bytes>())), QuickTime::kNoErr);
		for (int y = 0; y < kSize; y += 7) {
			for (int x = 0; x < kSize; x += 5) {
				TS_ASSERT_EQUALS(picture.pixel(x, y)[0], 0x10);
				TS_ASSERT_EQUALS(picture.pixel(x, y)[1], 0x20);
				TS_ASSERT_EQUALS(picture.pixel(x, y)[2], 0x30);
				TS_ASSERT_EQUALS(picture.pixel(x, y)[3], 0xFF);
			}
		}
	}

	void test_a_disc_lights_the_middle_and_leaves_the_corners_alone() {
		using namespace QuickTimeModernEffectsLensFlareTest;

		Context context(0, 0, 0);
		Picture picture;
		TS_ASSERT_EQUALS(picture.render(context, sample(flare(1, 0x8000, Bytes()), Common::Array<Bytes>())), QuickTime::kNoErr);

		// The picture of a flare without a place is made in the middle, as large as half of the
		// picture and white
		TS_ASSERT_LESS_THAN(200, picture.pixel(kSize / 2, kSize / 2)[0]);
		TS_ASSERT_LESS_THAN(200, picture.pixel(kSize / 2, kSize / 2)[1]);
		TS_ASSERT_LESS_THAN(200, picture.pixel(kSize / 2, kSize / 2)[2]);
		TS_ASSERT_EQUALS(picture.pixel(0, 0)[0], 0);
		TS_ASSERT_EQUALS(picture.pixel(kSize - 1, 0)[1], 0);
		TS_ASSERT_EQUALS(picture.pixel(0, kSize - 1)[2], 0);
		TS_ASSERT_EQUALS(picture.pixel(kSize - 1, kSize - 1)[2], 0);
	}

	void test_the_colour_of_the_flare_lights_its_channels() {
		using namespace QuickTimeModernEffectsLensFlareTest;

		Context context(0, 0, 0);
		Picture picture;
		TS_ASSERT_EQUALS(picture.render(context, sample(flare(1, 0x8000, color(0xFFFF, 0, 0)), Common::Array<Bytes>())), QuickTime::kNoErr);
		TS_ASSERT_LESS_THAN(200, picture.pixel(kSize / 2, kSize / 2)[2]);
		TS_ASSERT_EQUALS(picture.pixel(kSize / 2, kSize / 2)[1], 0);
		TS_ASSERT_EQUALS(picture.pixel(kSize / 2, kSize / 2)[0], 0);
	}

	void test_a_brightness_of_zero_turns_the_flares_off() {
		using namespace QuickTimeModernEffectsLensFlareTest;

		Context context(0x10, 0x20, 0x30);
		Picture picture;
		Common::Array<Bytes> globals;
		globals.push_back(number(MKTAG('g', 'b', 'r', 'i'), 1, 0));
		TS_ASSERT_EQUALS(picture.render(context, sample(flare(1, 0x8000, Bytes()), globals)), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(picture.pixel(kSize / 2, kSize / 2)[0], 0x10);
		TS_ASSERT_EQUALS(picture.pixel(kSize / 2, kSize / 2)[1], 0x20);
		TS_ASSERT_EQUALS(picture.pixel(kSize / 2, kSize / 2)[2], 0x30);
	}

	void test_the_light_does_not_go_over_the_top_of_the_scale() {
		using namespace QuickTimeModernEffectsLensFlareTest;

		Context context(0xF0, 0xF0, 0xF0);
		Picture picture;
		TS_ASSERT_EQUALS(picture.render(context, sample(flare(1, 0x8000, Bytes()), Common::Array<Bytes>())), QuickTime::kNoErr);
		TS_ASSERT_LESS_THAN(0xF0, picture.pixel(kSize / 2, kSize / 2)[0]);
	}

	void test_a_kind_of_flare_that_does_not_exist_adds_nothing() {
		using namespace QuickTimeModernEffectsLensFlareTest;

		Context context(0x10, 0x20, 0x30);
		Picture picture;
		TS_ASSERT_EQUALS(picture.render(context, sample(flare(9, 0x8000, Bytes()), Common::Array<Bytes>())), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(picture.pixel(kSize / 2, kSize / 2)[0], 0x10);
		TS_ASSERT_EQUALS(picture.pixel(kSize / 2, kSize / 2)[2], 0x30);
	}

	void test_repeats_of_a_flare_that_has_no_place_to_vary_are_refused() {
		using namespace QuickTimeModernEffectsLensFlareTest;

		Context context(0, 0, 0);
		Picture picture;
		TS_ASSERT_EQUALS(picture.render(context, sample(flare(1, 0x2000, Bytes(), 0, 4), Common::Array<Bytes>())),
			(QuickTime::ComponentResult)QuickTimeModern::kCodecBadDataErr);
	}

	void test_repeats_draw_the_flare_again_in_other_places() {
		using namespace QuickTimeModernEffectsLensFlareTest;

		Context context(0, 0, 0);
		Picture once;
		Picture repeated;
		TS_ASSERT_EQUALS(once.render(context, sample(flare(1, 0x2000, Bytes(), 0x8000, 1), Common::Array<Bytes>())), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(repeated.render(context, sample(flare(1, 0x2000, Bytes(), 0x8000, 6), Common::Array<Bytes>())), QuickTime::kNoErr);

		int differences = 0;
		for (int y = 0; y < kSize; y++) {
			for (int x = 0; x < kSize; x++) {
				if (once.pixel(x, y)[1] != repeated.pixel(x, y)[1])
					differences++;
			}
		}

		TS_ASSERT_LESS_THAN(0, differences);
	}

	void test_the_flare_that_a_sample_without_a_source_has_is_refused() {
		using namespace QuickTimeModernEffectsLensFlareTest;

		Context context(0, 0, 0);
		Picture picture;
		// The sample names a source that the track does not have
		Common::Array<Bytes> children;
		children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 1, bytes32(MKTAG('n', 'o', 'n', 'e'))));
		const Bytes data = container(node(MKTAG('s', 'e', 'a', 'n'), 1, children));
		TS_ASSERT_EQUALS(picture.render(context, data), (QuickTime::ComponentResult)QuickTime::kCodecNothingToBlitErr);
	}
};
