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

// The convolution effects ('genk', 'blur', 'shrp', 'edge' and 'embs') on small pictures: where each weight of a kernel looks, what the
// borders do, what the parameters default to and what the filters of QuickTime 4 leave alone.

namespace QuickTimeModernEffectsConvolveTest {

typedef QuickTimeModernSpriteTest::Bytes Bytes;

const int kWidth = 6;
const int kHeight = 5;

// The picture of the source: each pixel is different, so every tap of a kernel shows
uint32 sourcePixel(int x, int y) {
	const uint32 blue = 20 + 30 * x + y;
	const uint32 green = 200 - 10 * y - x;
	const uint32 red = 15 * x + 40 * y;
	return blue | (green << 8) | (red << 16) | 0xFF000000u;
}

class Context : public QuickTimeModern::EffectContext {
public:
	Context() : flat(false) {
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
					*static_cast<uint32 *>(_picture.getBasePtr(x, y)) = flat ? 0xFF4080C0u : sourcePixel(x, y);
			}
		}

		return &_picture;
	}

	QuickTimeModern::EffectTime timing;
	bool flat;

private:
	Graphics::Surface _picture;
};

// The picture of a frame of an effect
class Frame {
public:
	Frame(QuickTimeModern::EffectCodec &codec, Context &context, const Bytes &data) : result(0) {
		QuickTime::SampleDescription description;
		description.kind = QuickTime::kMediaVideo;
		description.format = MKTAG('g', 'e', 'n', 'k');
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

	QuickTime::ComponentResult result;

private:
	Graphics::Surface _picture;
};

Bytes number(QuickTime::OSType type, int32 id, uint32 value) {
	return QuickTimeModernSpriteTest::leaf(type, id, QuickTimeModernSpriteTest::bytes32(value));
}

// The sample of an effect with one source and the parameters that the test gives
Bytes sample(QuickTime::OSType effect, const Common::Array<Bytes> &parameters, uint sources = 1) {
	using namespace QuickTimeModernSpriteTest;

	Common::Array<Bytes> children;
	children.push_back(leaf(MKTAG('w', 'h', 'a', 't'), 1, bytes32(effect)));
	children.push_back(leaf(MKTAG('s', 'r', 'c', 's'), 1, bytes32(sources)));
	if (sources > 0)
		children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 1, bytes32(MKTAG('s', 'r', 'c', 'A'))));

	for (uint i = 0; i < parameters.size(); i++)
		children.push_back(parameters[i]);

	return container(node(MKTAG('s', 'e', 'a', 'n'), 1, children));
}

const uint32 kOne = 0x10000;

// Whether each channel of a pixel is within a few levels of the one that was expected
bool isNear(uint32 pixel, uint32 expected, int tolerance) {
	for (int shift = 0; shift < 24; shift += 8) {
		const int difference = (int)((pixel >> shift) & 0xFF) - (int)((expected >> shift) & 0xFF);
		if (difference > tolerance || difference < -tolerance)
			return false;
	}

	return true;
}

} // End of namespace QuickTimeModernEffectsConvolveTest

class QuickTimeModernEffectsConvolveTestSuite : public CxxTest::TestSuite {
public:
	void test_the_general_kernel_that_the_sample_does_not_give_changes_nothing() {
		using namespace QuickTimeModernEffectsConvolveTest;

		const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12};
		for (uint v = 0; v < ARRAYSIZE(versions); v++) {
			Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createGeneralConvolutionEffect(versions[v]));
			Context context;
			Frame frame(*codec, context, sample(MKTAG('g', 'e', 'n', 'k'), Common::Array<Bytes>()));
			TS_ASSERT_EQUALS(frame.result, QuickTime::kNoErr);
			for (int y = 0; y < kHeight; y++) {
				for (int x = 0; x < kWidth; x++)
					TS_ASSERT_EQUALS(frame.pixel(x, y), sourcePixel(x, y));
			}
		}
	}

	void test_a_weight_of_the_kernel_takes_the_pixel_that_it_is_at_and_the_centre_pixel_outside_the_picture() {
		using namespace QuickTimeModernEffectsConvolveTest;

		// QuickTime 4 numbers the weights row by row: the fourth is the one to the left of the centre
		Common::Array<Bytes> parameters;
		parameters.push_back(number(MKTAG('s', 'i', 'z', 'e'), 1, 3));
		parameters.push_back(number(MKTAG('c', 'e', 'l', 'l'), 5, 0));
		parameters.push_back(number(MKTAG('c', 'e', 'l', 'l'), 4, kOne));
		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createGeneralConvolutionEffect(QuickTime::kVersion4_12));
		Context context;
		Frame frame(*codec, context, sample(MKTAG('g', 'e', 'n', 'k'), parameters));
		for (int y = 0; y < kHeight; y++) {
			TS_ASSERT_EQUALS(frame.pixel(0, y), sourcePixel(0, y));
			for (int x = 1; x < kWidth; x++)
				TS_ASSERT_EQUALS(frame.pixel(x, y), sourcePixel(x - 1, y));
		}

		// QuickTime 3 goes down the columns: the second weight is the one to the left of the centre
		parameters.clear();
		parameters.push_back(number(MKTAG('c', 'e', 'l', 'l'), 5, 0));
		parameters.push_back(number(MKTAG('c', 'e', 'l', 'l'), 2, kOne));
		Common::ScopedPtr<QuickTimeModern::EffectCodec> old(QuickTimeModern::createGeneralConvolutionEffect(QuickTime::kVersion3_0));
		Frame oldFrame(*old, context, sample(MKTAG('g', 'e', 'n', 'k'), parameters));
		for (int y = 0; y < kHeight; y++) {
			TS_ASSERT_EQUALS(oldFrame.pixel(0, y), sourcePixel(0, y));
			for (int x = 1; x < kWidth; x++)
				TS_ASSERT_EQUALS(oldFrame.pixel(x, y), sourcePixel(x - 1, y));
		}
	}

	void test_a_kernel_of_five_reaches_two_pixels_up() {
		using namespace QuickTimeModernEffectsConvolveTest;

		// The weight of the third column of the first row (the third weight) is two rows up
		Common::Array<Bytes> parameters;
		parameters.push_back(number(MKTAG('s', 'i', 'z', 'e'), 1, 5));
		parameters.push_back(number(MKTAG('c', 'e', 'l', 'l'), 13, 0));
		parameters.push_back(number(MKTAG('c', 'e', 'l', 'l'), 3, kOne));
		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createGeneralConvolutionEffect(QuickTime::kVersion4_12));
		Context context;
		Frame frame(*codec, context, sample(MKTAG('g', 'e', 'n', 'k'), parameters));
		for (int y = 0; y < kHeight; y++) {
			for (int x = 0; x < kWidth; x++)
				TS_ASSERT_EQUALS(frame.pixel(x, y), sourcePixel(x, y >= 2 ? y - 2 : y));
		}
	}

	void test_the_first_weight_of_quicktime_3_is_in_an_atom_of_a_type_of_its_own() {
		using namespace QuickTimeModernEffectsConvolveTest;

		// The atom 'cell' 1 is not read; 'cel1' 1 is the weight above and to the left of the centre
		Common::Array<Bytes> parameters;
		parameters.push_back(number(MKTAG('c', 'e', 'l', 'l'), 5, 0));
		parameters.push_back(number(MKTAG('c', 'e', 'l', 'l'), 1, kOne));
		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createGeneralConvolutionEffect(QuickTime::kVersion3_0));
		Context context;
		Frame ignored(*codec, context, sample(MKTAG('g', 'e', 'n', 'k'), parameters));
		TS_ASSERT_EQUALS(ignored.pixel(2, 2), 0xFF000000u);

		parameters.clear();
		parameters.push_back(number(MKTAG('c', 'e', 'l', 'l'), 5, 0));
		parameters.push_back(number(MKTAG('c', 'e', 'l', '1'), 1, kOne));
		Frame read(*codec, context, sample(MKTAG('g', 'e', 'n', 'k'), parameters));
		TS_ASSERT_EQUALS(read.pixel(2, 2), sourcePixel(1, 1));
		TS_ASSERT_EQUALS(read.pixel(0, 0), sourcePixel(0, 0));
	}

	void test_a_weight_that_is_not_a_number_of_four_bytes_is_missing() {
		using namespace QuickTimeModernEffectsConvolveTest;

		Common::Array<Bytes> parameters;
		parameters.push_back(number(MKTAG('s', 'i', 'z', 'e'), 1, 3));
		parameters.push_back(QuickTimeModernSpriteTest::leaf(MKTAG('c', 'e', 'l', 'l'), 5, QuickTimeModernSpriteTest::bytes16(1)));
		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createGeneralConvolutionEffect(QuickTime::kVersion4_12));
		Context context;
		Frame frame(*codec, context, sample(MKTAG('g', 'e', 'n', 'k'), parameters));

		// The centre is 1.0 when the sample does not have it
		TS_ASSERT_EQUALS(frame.pixel(2, 2), sourcePixel(2, 2));
	}

	void test_the_emboss_of_a_flat_picture_is_a_middle_grey() {
		using namespace QuickTimeModernEffectsConvolveTest;

		const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12};
		for (uint v = 0; v < ARRAYSIZE(versions); v++) {
			Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createEmbossEffect(versions[v]));
			Context context;
			context.flat = true;
			Frame frame(*codec, context, sample(MKTAG('e', 'm', 'b', 's'), Common::Array<Bytes>()));
			TS_ASSERT_EQUALS(frame.result, QuickTime::kNoErr);
			TS_ASSERT_EQUALS(frame.pixel(2, 2), 0xFF656565u);
			TS_ASSERT_EQUALS(frame.pixel(0, 0), 0xFF656565u);
		}
	}

	void test_the_edges_of_a_flat_picture_are_black_in_grey_and_in_colour() {
		using namespace QuickTimeModernEffectsConvolveTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createEdgeDetectionEffect(QuickTime::kVersion4_12));
		Context context;
		context.flat = true;
		Frame grey(*codec, context, sample(MKTAG('e', 'd', 'g', 'e'), Common::Array<Bytes>()));
		TS_ASSERT_EQUALS(grey.pixel(2, 2), 0xFF000000u);

		// A 'colz' that is not 0 keeps the colours of the pixels: what remains is the flat picture, taken out
		Common::Array<Bytes> parameters;
		parameters.push_back(number(MKTAG('c', 'o', 'l', 'z'), 1, 1));
		Frame colour(*codec, context, sample(MKTAG('e', 'd', 'g', 'e'), parameters));
		TS_ASSERT_EQUALS(colour.pixel(2, 2), 0xFF000000u);
	}

	void test_the_edges_of_a_picture_are_grey_and_the_alpha_is_opaque() {
		using namespace QuickTimeModernEffectsConvolveTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createEdgeDetectionEffect(QuickTime::kVersion4_12));
		Context context;
		Frame frame(*codec, context, sample(MKTAG('e', 'd', 'g', 'e'), Common::Array<Bytes>()));
		for (int y = 0; y < kHeight; y++) {
			for (int x = 0; x < kWidth; x++) {
				const uint32 pixel = frame.pixel(x, y);
				TS_ASSERT_EQUALS(pixel >> 24, 0xFFu);
				TS_ASSERT_EQUALS(pixel & 0xFF, (pixel >> 8) & 0xFF);
				TS_ASSERT_EQUALS(pixel & 0xFF, (pixel >> 16) & 0xFF);
			}
		}
	}

	void test_the_blur_and_the_sharpen_of_a_flat_picture_are_flat_too() {
		using namespace QuickTimeModernEffectsConvolveTest;

		// The kernels of QuickTime 3 do not add up to 1, so the level changes; the filters of QuickTime 4 hold it within a few levels
		const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12};
		for (uint v = 0; v < ARRAYSIZE(versions); v++) {
			for (int kind = 0; kind < 2; kind++) {
				Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(kind ? QuickTimeModern::createSharpenEffect(versions[v]) :
					QuickTimeModern::createBlurEffect(versions[v]));
				Context context;
				context.flat = true;
				Common::Array<Bytes> parameters;
				parameters.push_back(number(MKTAG('k', 's', 'i', 'z'), 1, 5));
				Frame frame(*codec, context, sample(kind ? MKTAG('s', 'h', 'r', 'p') : MKTAG('b', 'l', 'u', 'r'), parameters));
				TS_ASSERT_EQUALS(frame.result, QuickTime::kNoErr);
				for (int y = 0; y < kHeight; y++) {
					for (int x = 0; x < kWidth; x++) {
						TS_ASSERT_EQUALS(frame.pixel(x, y), frame.pixel(0, 0));
						if (versions[v] == QuickTime::kVersion4_12)
							TS_ASSERT(isNear(frame.pixel(x, y), 0xFF4080C0u, 4));
					}
				}
			}
		}
	}

	void test_the_blur_of_quicktime_4_makes_a_pixel_from_its_row_and_its_column() {
		using namespace QuickTimeModernEffectsConvolveTest;

				Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createBlurEffect(QuickTime::kVersion4_12));
		Context context;
		Common::Array<Bytes> parameters;
		parameters.push_back(number(MKTAG('k', 's', 'i', 'z'), 1, 9));
		Frame frame(*codec, context, sample(MKTAG('b', 'l', 'u', 'r'), parameters));
		TS_ASSERT_EQUALS(frame.result, QuickTime::kNoErr);

		// The blue of the picture grows to the right and the blurred picture still has it growing
		TS_ASSERT_LESS_THAN(frame.pixel(0, 2) & 0xFF, frame.pixel(5, 2) & 0xFF);
	}

	void test_the_effect_needs_its_source() {
		using namespace QuickTimeModernEffectsConvolveTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createBlurEffect(QuickTime::kVersion4_12));
		Context context;
		Frame frame(*codec, context, sample(MKTAG('b', 'l', 'u', 'r'), Common::Array<Bytes>(), 0));
		TS_ASSERT_EQUALS(frame.result, (QuickTime::ComponentResult)QuickTimeModern::kParamErr);
	}
};
