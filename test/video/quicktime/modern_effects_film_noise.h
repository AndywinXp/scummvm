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

#include "test/video/quicktime/modern_movie_fakes.h"
#include "test/video/quicktime/modern_sprite_support.h"
#include "video/quicktime/modern/effects.h"
#include "video/quicktime/modern/errors.h"

// The film noise effect ('fmns'): the toning of the picture, the marks that are drawn over it and the state that the marks live on in from
// one frame to the next.

namespace QuickTimeModernEffectsFilmNoiseTest {

typedef QuickTimeModernSpriteTest::Bytes Bytes;

const int kWidth = 64;
const int kHeight = 48;

class Context : public QuickTimeModern::EffectContext {
public:
	explicit Context(uint32 color) : _color(color) {
		timing.scale = 600;
		timing.virtualStart = 0;
		timing.virtualDuration = 1200;
		timing.value = 0;
	}

	~Context() override {
		_picture.free();
	}

	const QuickTimeModern::EffectTime &frameTime() const override { return timing; }

	const Graphics::Surface *source(QuickTime::OSType name, int width, int height) override {
		if (name != MKTAG('s', 'r', 'c', 'A'))
			return nullptr;

		if (_picture.w == 0) {
			Graphics::PixelFormat format;
			QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
			_picture.create(kWidth, kHeight, format);
			for (int y = 0; y < kHeight; y++) {
				for (int x = 0; x < kWidth; x++)
					*static_cast<uint32 *>(_picture.getBasePtr(x, y)) = _color;
			}
		}

		return &_picture;
	}

	QuickTimeModern::EffectTime timing;

private:
	uint32 _color;
	Graphics::Surface _picture;
};

Bytes number(QuickTime::OSType type, uint32 value) {
	return QuickTimeModernSpriteTest::leaf(type, 1, QuickTimeModernSpriteTest::bytes32(value));
}

Bytes sample(const Common::Array<Bytes> &parameters, uint sources = 1) {
	using namespace QuickTimeModernSpriteTest;

	Common::Array<Bytes> children;
	children.push_back(leaf(MKTAG('w', 'h', 'a', 't'), 1, bytes32(MKTAG('f', 'm', 'n', 's'))));
	children.push_back(leaf(MKTAG('s', 'r', 'c', 's'), 1, bytes32(sources)));
	if (sources > 0)
		children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 1, bytes32(MKTAG('s', 'r', 'c', 'A'))));

	for (uint i = 0; i < parameters.size(); i++)
		children.push_back(parameters[i]);

	return container(node(MKTAG('s', 'e', 'a', 'n'), 1, children));
}

// The parameters that turn the marks off, and the toning that was asked for
Common::Array<Bytes> noMarks(uint32 fade) {
	Common::Array<Bytes> parameters;
	parameters.push_back(number(MKTAG('d', 'd', 'e', 'n'), 0));
	parameters.push_back(number(MKTAG('s', 'd', 'e', 'n'), 0));
	parameters.push_back(number(MKTAG('h', 'd', 'e', 'n'), 0));
	parameters.push_back(number(MKTAG('f', 'a', 'd', 'e'), fade));
	return parameters;
}

// A frame of the effect: the picture and the answer of the codec
class Frame {
public:
	Frame(QuickTimeModern::EffectCodec &codec, Context &context, const Bytes &data) : result(0) {
		QuickTime::SampleDescription description;
		description.kind = QuickTime::kMediaVideo;
		description.format = MKTAG('f', 'm', 'n', 's');
		description.video.width = kWidth;
		description.video.height = kHeight;

		Graphics::PixelFormat format;
		QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
		_picture.create(kWidth, kHeight, format);

		QuickTimeModern::IcmFrame frame;
		frame.description = &description;
		frame.data = data.data();
		frame.size = data.size();
		frame.destination = &_picture;
		frame.effect = &context;

		uint16 completion = 0;
		result = codec.bandDecompress(nullptr, frame, completion);
	}

	~Frame() {
		_picture.free();
	}

	uint32 pixel(int x, int y) const { return *static_cast<const uint32 *>(_picture.getBasePtr(x, y)); }

	// The number of pixels that are not as the source had them
	int changed(uint32 color) const {
		int count = 0;
		for (int y = 0; y < kHeight; y++) {
			for (int x = 0; x < kWidth; x++)
				count += pixel(x, y) != color ? 1 : 0;
		}

		return count;
	}

	bool equals(const Frame &other) const {
		for (int y = 0; y < kHeight; y++) {
			for (int x = 0; x < kWidth; x++) {
				if (pixel(x, y) != other.pixel(x, y))
					return false;
			}
		}

		return true;
	}

	QuickTime::ComponentResult result;

private:
	Graphics::Surface _picture;
};

bool isGrey(uint32 pixel) {
	return (pixel & 0xFF) == ((pixel >> 8) & 0xFF) && (pixel & 0xFF) == ((pixel >> 16) & 0xFF);
}

} // End of namespace QuickTimeModernEffectsFilmNoiseTest

class QuickTimeModernEffectsFilmNoiseTestSuite : public CxxTest::TestSuite {
public:
	void test_the_fade_that_leaves_the_picture_as_it_is_copies_the_source() {
		using namespace QuickTimeModernEffectsFilmNoiseTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createFilmNoiseEffect(QuickTime::kVersion3_0));
		Context context(0xFF4080C0u);
		Frame frame(*codec, context, sample(noMarks(1)));
		TS_ASSERT_EQUALS(frame.result, QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame.changed(0xFF4080C0u), 0);
	}

	void test_the_grey_fade_makes_the_luminance_of_the_pixels() {
		using namespace QuickTimeModernEffectsFilmNoiseTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createFilmNoiseEffect(QuickTime::kVersion4_12));
		Context context(0xFF4080C0u);
		Frame frame(*codec, context, sample(noMarks(3)));

		// 0.114 of the blue byte, 0.299 of the red one and 0.587 of the green one
		const uint32 level = (7497u * 0xC0 + 19589u * 0x40 + 38443u * 0x80 + 0x8000) >> 16;
		TS_ASSERT_EQUALS(frame.pixel(5, 5), 0xFF000000u | level * 0x010101u);
		TS_ASSERT_EQUALS(frame.changed(0xFF000000u | level * 0x010101u), 0);
	}

	void test_the_sepia_fade_tints_a_grey_picture_towards_red() {
		using namespace QuickTimeModernEffectsFilmNoiseTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createFilmNoiseEffect(QuickTime::kVersion4_12));
		Context context(0xFF808080u);
		Frame frame(*codec, context, sample(noMarks(2)));
		const uint32 pixel = frame.pixel(3, 3);
		TS_ASSERT_LESS_THAN(pixel & 0xFF, (pixel >> 8) & 0xFF);
		TS_ASSERT_LESS_THAN((pixel >> 8) & 0xFF, (pixel >> 16) & 0xFF);
	}

	void test_a_fade_that_is_not_one_of_the_five_gives_a_black_picture_with_the_alpha_of_the_source() {
		using namespace QuickTimeModernEffectsFilmNoiseTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createFilmNoiseEffect(QuickTime::kVersion3_0));
		Context context(0xFF4080C0u);
		Frame none(*codec, context, sample(noMarks(0)));
		TS_ASSERT_EQUALS(none.changed(0xFF000000u), 0);
		Frame more(*codec, context, sample(noMarks(6)));
		TS_ASSERT_EQUALS(more.changed(0xFF000000u), 0);
	}

	void test_the_default_fade_is_grey_and_the_first_frame_has_no_marks() {
		using namespace QuickTimeModernEffectsFilmNoiseTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createFilmNoiseEffect(QuickTime::kVersion4_12));
		Context context(0xFF4080C0u);
		Frame frame(*codec, context, sample(Common::Array<Bytes>()));
		const uint32 level = (7497u * 0xC0 + 19589u * 0x40 + 38443u * 0x80 + 0x8000) >> 16;
		TS_ASSERT_EQUALS(frame.changed(0xFF000000u | level * 0x010101u), 0);
	}

	void test_a_parameter_that_is_not_a_number_of_four_bytes_is_missing() {
		using namespace QuickTimeModernEffectsFilmNoiseTest;

		Common::Array<Bytes> parameters = noMarks(1);
		parameters.push_back(QuickTimeModernSpriteTest::leaf(MKTAG('f', 'a', 'd', 'e'), 1, QuickTimeModernSpriteTest::bytes16(1)));
		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createFilmNoiseEffect(QuickTime::kVersion3_0));
		Context context(0xFF4080C0u);

		// The first fade atom of the sample holds a good 1 and is the one that is read
		Frame frame(*codec, context, sample(parameters));
		TS_ASSERT_EQUALS(frame.changed(0xFF4080C0u), 0);

		Common::Array<Bytes> bad;
		bad.push_back(QuickTimeModernSpriteTest::leaf(MKTAG('f', 'a', 'd', 'e'), 1, QuickTimeModernSpriteTest::bytes16(1)));
		bad.push_back(number(MKTAG('d', 'd', 'e', 'n'), 0));
		bad.push_back(number(MKTAG('s', 'd', 'e', 'n'), 0));
		bad.push_back(number(MKTAG('h', 'd', 'e', 'n'), 0));
		Frame grey(*codec, context, sample(bad));
		TS_ASSERT_EQUALS(grey.changed(0xFF000000u | ((7497u * 0xC0 + 19589u * 0x40 + 38443u * 0x80 + 0x8000) >> 16) * 0x010101u), 0);
	}

	void test_dust_is_dark_grey_and_the_next_frame_has_other_dust() {
		using namespace QuickTimeModernEffectsFilmNoiseTest;

		Common::Array<Bytes> parameters = noMarks(1);
		parameters[0] = number(MKTAG('d', 'd', 'e', 'n'), 49);
		parameters.push_back(number(MKTAG('d', 's', 'i', 'z'), 4));
		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createFilmNoiseEffect(QuickTime::kVersion3_0));
		Context context(0xFFFFFFFFu);
		const Bytes data = sample(parameters);
		Frame first(*codec, context, data);
		Frame second(*codec, context, data);

		TS_ASSERT_LESS_THAN(0, first.changed(0xFFFFFFFFu));
		for (int y = 0; y < kHeight; y++) {
			for (int x = 0; x < kWidth; x++) {
				const uint32 pixel = first.pixel(x, y);
				if (pixel != 0xFFFFFFFFu) {
					TS_ASSERT(isGrey(pixel));
					TS_ASSERT_LESS_THAN_EQUALS(pixel & 0xFF, 25u);
				}
			}
		}

		TS_ASSERT(!first.equals(second));
	}

	void test_a_new_instance_starts_the_marks_again() {
		using namespace QuickTimeModernEffectsFilmNoiseTest;

		Common::Array<Bytes> parameters = noMarks(1);
		parameters[0] = number(MKTAG('d', 'd', 'e', 'n'), 49);
		parameters.push_back(number(MKTAG('d', 's', 'i', 'z'), 4));
		const Bytes data = sample(parameters);
		Context context(0xFFFFFFFFu);

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createFilmNoiseEffect(QuickTime::kVersion3_0));
		Frame first(*codec, context, data);
		Frame later(*codec, context, data);

		// The effect keeps what an instance drew with the instance, and the test has the instance 0 until it is closed
		codec->close(nullptr);
		Frame again(*codec, context, data);
		TS_ASSERT(first.equals(again));
		TS_ASSERT(!first.equals(later));
	}

	void test_scratches_are_made_in_the_course_of_the_frames_and_are_light_grey() {
		using namespace QuickTimeModernEffectsFilmNoiseTest;

		Common::Array<Bytes> parameters = noMarks(1);
		parameters[1] = number(MKTAG('s', 'd', 'e', 'n'), 25);
		parameters.push_back(number(MKTAG('s', 'd', 'u', 'r'), 40));
		parameters.push_back(number(MKTAG('s', 'w', 'i', 'd'), 6));
		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createFilmNoiseEffect(QuickTime::kVersion4_12));
		Context context(0xFF000000u);
		const Bytes data = sample(parameters);

		// The first frame has none: a scratch is made when a draw comes up 0 for it
		Frame first(*codec, context, data);
		TS_ASSERT_EQUALS(first.changed(0xFF000000u), 0);

		int most = 0;
		for (int frame = 0; frame < 300; frame++) {
			Frame later(*codec, context, data);
			most = MAX(most, later.changed(0xFF000000u));
			for (int y = 0; y < kHeight; y++) {
				for (int x = 0; x < kWidth; x++) {
					if (later.pixel(x, y) != 0xFF000000u)
						TS_ASSERT(isGrey(later.pixel(x, y)));
				}
			}
		}

		TS_ASSERT_LESS_THAN(kHeight - 1, most);
	}

	void test_quicktime_3_shows_the_256th_frame_of_an_instance_the_first_time() {
		using namespace QuickTimeModernEffectsFilmNoiseTest;

		// The movie task of QuickTime 3 makes a frame at every pass, so that a movie that is shown once shows the frame that the instance
		// has made after 255 passes without a picture
		Common::Array<Bytes> parameters = noMarks(1);
		parameters[0] = number(MKTAG('d', 'd', 'e', 'n'), 49);
		parameters.push_back(number(MKTAG('d', 's', 'i', 'z'), 4));
		const Bytes data = sample(parameters);
		Context context(0xFFFFFFFFu);

		Common::ScopedPtr<QuickTimeModern::EffectCodec> later(QuickTimeModern::createFilmNoiseEffect(QuickTime::kVersion4_12));
		for (int i = 0; i < 255; i++)
			Frame skipped(*later, context, data);

		Frame expected(*later, context, data);
		Common::ScopedPtr<QuickTimeModern::EffectCodec> old(QuickTimeModern::createFilmNoiseEffect(QuickTime::kVersion3_0));
		Frame first(*old, context, data);
		Frame second(*old, context, data);
		Frame next(*later, context, data);
		TS_ASSERT(first.equals(expected));
		TS_ASSERT(second.equals(next));
		TS_ASSERT_LESS_THAN(0, first.changed(0xFFFFFFFFu));
	}

	void test_the_unhandled_fades_of_quicktime_4_start_from_black() {
		using namespace QuickTimeModernEffectsFilmNoiseTest;

		// The original starts the channels from part of an address, which is black most of the time
		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createFilmNoiseEffect(QuickTime::kVersion4_12));
		Context context(0xFF4080C0u);
		Frame frame(*codec, context, sample(noMarks(0)));
		TS_ASSERT_EQUALS(frame.changed(0xFF000000u), 0);
	}

	void test_the_effect_needs_its_source() {
		using namespace QuickTimeModernEffectsFilmNoiseTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createFilmNoiseEffect(QuickTime::kVersion3_0));
		Context context(0xFF4080C0u);
		Frame frame(*codec, context, sample(Common::Array<Bytes>(), 0));
		TS_ASSERT_EQUALS(frame.result, (QuickTime::ComponentResult)QuickTimeModern::kParamErr);
	}
};
