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

// The effects for a sequence that asks for more than the normal accuracy, for displays of 16 bits and for sources made of two fields.
// The expected pictures are worked out from the arithmetic of each kernel on pictures of a few pixels.

namespace QuickTimeModernEffectsExtraTest {

typedef QuickTimeModernSpriteTest::Bytes Bytes;

const uint32 kNormalAccuracy = 512;
const uint32 kBestAccuracy = 1000;

// The pictures of the zoom: two sources of 4x2 or 8x4 pixels and what the effect makes of them
const uint32 kMagnify32First[] = {
	0x0A28C803, 0x0B3CBB14, 0x0C50AE25, 0x0D64A136, 0x0C31C108, 0x0D45B419,
	0x0E59A72A, 0x0F6D9A3B};
const uint32 kMagnify32Second[] = {
	0x0A5AAA2B, 0x0B6E9D3C, 0x0C82904D, 0x0D96835E, 0x0C63A330, 0x0D779641,
	0x0E8B8952, 0x0F9F7C63};
const uint32 kMagnify32Smooth[] = {
	0x0B2CC405, 0x0B36BD0D, 0x0C40B716, 0x0C4AB01E, 0x0C31C108, 0x0C3BBA10,
	0x0D45B419, 0x0D4FAD21};
const uint32 kMagnify32Plain[] = {
	0x0B3CBB14, 0x0B3CBB14, 0x0C50AE25, 0x0C50AE25, 0x0D45B419, 0x0D45B419,
	0x0E59A72A, 0x0E59A72A};
const uint32 kWindow32First[] = {
	0x0A28C803, 0x0B3CBB14, 0x0C50AE25, 0x0D64A136, 0x0E789447, 0x0F8C8758,
	0x10A07A69, 0x11B46D7A, 0x0C31C108, 0x0D45B419, 0x0E59A72A, 0x0F6D9A3B,
	0x10818D4C, 0x1195805D, 0x12A9736E, 0x13BD667F, 0x0E3ABA0D, 0x0F4EAD1E,
	0x1062A02F, 0x11769340, 0x128A8651, 0x139E7962, 0x14B26C73, 0x15C65F84,
	0x1043B312, 0x1157A623, 0x126B9934, 0x137F8C45, 0x14937F56, 0x15A77267,
	0x16BB6578, 0x17CF5889};
const uint32 kWindow32Second[] = {
	0x0A5AAA2B, 0x0B6E9D3C, 0x0C82904D, 0x0D96835E, 0x0EAA766F, 0x0FBE6980,
	0x10D25C91, 0x11E64FA2, 0x0C63A330, 0x0D779641, 0x0E8B8952, 0x0F9F7C63,
	0x10B36F74, 0x11C76285, 0x12DB5596, 0x13EF48A7, 0x0E6C9C35, 0x0F808F46,
	0x10948257, 0x11A87568, 0x12BC6879, 0x13D05B8A, 0x14E44E9B, 0x15F841AC,
	0x1075953A, 0x1189884B, 0x129D7B5C, 0x13B16E6D, 0x14C5617E, 0x15D9548F,
	0x16ED47A0, 0x17013AB1};
const uint32 kWindow32Smooth[] = {
	0x0A28C803, 0x0B3CBB14, 0x0C50AE25, 0x0D64A136, 0x0E789447, 0x0F8C8758,
	0x10A07A69, 0x11B46D7A, 0x0C31C108, 0x0D45B419, 0x0B68A036, 0x0D908658,
	0x0FB86C7A, 0x11E0529C, 0x12A9736E, 0x13BD667F, 0x0E3ABA0D, 0x0F4EAD1E,
	0x0F7A9240, 0x11A27862, 0x13CA5E84, 0x15B244A6, 0x14B26C73, 0x15C65F84,
	0x1043B312, 0x1157A623, 0x126B9934, 0x137F8C45, 0x14937F56, 0x15A77267,
	0x16BB6578, 0x17CF5889};
const uint32 kWindow32Plain[] = {
	0x0A28C803, 0x0B3CBB14, 0x0C50AE25, 0x0D64A136, 0x0E789447, 0x0F8C8758,
	0x10A07A69, 0x11B46D7A, 0x0C31C108, 0x0D45B419, 0x0A5AAA2B, 0x0C82904D,
	0x0EAA766F, 0x10D25C91, 0x12A9736E, 0x13BD667F, 0x0E3ABA0D, 0x0F4EAD1E,
	0x0E6C9C35, 0x10948257, 0x12BC6879, 0x14E44E9B, 0x14B26C73, 0x15C65F84,
	0x1043B312, 0x1157A623, 0x126B9934, 0x137F8C45, 0x14937F56, 0x15A77267,
	0x16BB6578, 0x17CF5889};
const uint32 kShifted32First[] = {
	0x0A28C803, 0x0B3CBB14, 0x0C50AE25, 0x0D64A136, 0x0E789447, 0x0F8C8758,
	0x10A07A69, 0x11B46D7A, 0x0C31C108, 0x0D45B419, 0x0E59A72A, 0x0F6D9A3B,
	0x10818D4C, 0x1195805D, 0x12A9736E, 0x13BD667F, 0x0E3ABA0D, 0x0F4EAD1E,
	0x1062A02F, 0x11769340, 0x128A8651, 0x139E7962, 0x14B26C73, 0x15C65F84,
	0x1043B312, 0x1157A623, 0x126B9934, 0x137F8C45, 0x14937F56, 0x15A77267,
	0x16BB6578, 0x17CF5889};
const uint32 kShifted32Second[] = {
	0x0A5AAA2B, 0x0B6E9D3C, 0x0C82904D, 0x0D96835E, 0x0EAA766F, 0x0FBE6980,
	0x10D25C91, 0x11E64FA2, 0x0C63A330, 0x0D779641, 0x0E8B8952, 0x0F9F7C63,
	0x10B36F74, 0x11C76285, 0x12DB5596, 0x13EF48A7, 0x0E6C9C35, 0x0F808F46,
	0x10948257, 0x11A87568, 0x12BC6879, 0x13D05B8A, 0x14E44E9B, 0x15F841AC,
	0x1075953A, 0x1189884B, 0x129D7B5C, 0x13B16E6D, 0x14C5617E, 0x15D9548F,
	0x16ED47A0, 0x17013AB1};
const uint32 kShifted32Smooth[] = {
	0x0A28C803, 0x0A28C803, 0x0B3CBB14, 0x0C50AE25, 0x0D64A136, 0x0E789447,
	0x0F8C8758, 0x10A07A69, 0x0C31C108, 0x0C31C108, 0x0B68A036, 0x0D908658,
	0x0FB86C7A, 0x11E0529C, 0x1195805D, 0x12A9736E, 0x0E3ABA0D, 0x0E3ABA0D,
	0x0F7A9240, 0x11A27862, 0x13CA5E84, 0x15B244A6, 0x139E7962, 0x14B26C73,
	0x1043B312, 0x1043B312, 0x1157A623, 0x126B9934, 0x137F8C45, 0x14937F56,
	0x15A77267, 0x16BB6578};
const uint32 kShifted32Plain[] = {
	0x0A28C803, 0x0B3CBB14, 0x0C50AE25, 0x0D64A136, 0x0E789447, 0x0F8C8758,
	0x10A07A69, 0x11B46D7A, 0x0C31C108, 0x0D45B419, 0x0A5AAA2B, 0x0C82904D,
	0x0EAA766F, 0x10D25C91, 0x12A9736E, 0x13BD667F, 0x0E3ABA0D, 0x0F4EAD1E,
	0x0E6C9C35, 0x10948257, 0x12BC6879, 0x14E44E9B, 0x14B26C73, 0x15C65F84,
	0x1043B312, 0x1157A623, 0x126B9934, 0x137F8C45, 0x14937F56, 0x15A77267,
	0x16BB6578, 0x17CF5889};
const uint16 kSecond555First[] = {
	0x0FE1, 0x9F83, 0x2F25, 0xBEC7, 0x97C2, 0x2764, 0xB706, 0x46A8};
const uint16 kSecond555Second[] = {
	0x3888, 0xC82A, 0x5BCC, 0xEB6E, 0xC069, 0x500B, 0xE3AD, 0x734F};
const uint16 kSecond555Smooth[] = {
	0x3868, 0x3868, 0x4029, 0x4CEA, 0x4069, 0x4069, 0x482A, 0x54EB};
const uint16 kSecond555Plain[] = {
	0x3888, 0x3888, 0xC82A, 0x5BCC, 0xC069, 0xC069, 0x500B, 0xE3AD};
const uint16 kMagnify565First[] = {
	0x1FE1, 0x3F43, 0x5EA5, 0x7E07, 0x2F82, 0x4EE4, 0x6E46, 0x8DA8};
const uint16 kMagnify565Second[] = {
	0x7108, 0x906A, 0xB7CC, 0xD72E, 0x80A9, 0xA00B, 0xC76D, 0xE6CF};
const uint16 kMagnify565Smooth[] = {
	0x27A1, 0x3742, 0x4703, 0x56A4, 0x2F82, 0x3F23, 0x4EE4, 0x5E85};
const uint16 kMagnify565Plain[] = {
	0x3F43, 0x3F43, 0x5EA5, 0x5EA5, 0x4EE4, 0x4EE4, 0x6E46, 0x6E46};
const uint16 kWindow555First[] = {
	0x0FE1, 0x9F83, 0x2F25, 0xBEC7, 0x4E69, 0xDE0B, 0x6DAD, 0xFD4F, 0x97C2, 0x2764,
	0xB706, 0x46A8, 0xD64A, 0x65EC, 0xF58E, 0x0530, 0x1FA3, 0xAF45, 0x3EE7, 0xCE89,
	0x5E2B, 0xEDCD, 0x7D6F, 0x8D11, 0xA784, 0x3726, 0xC6C8, 0x566A, 0xE60C, 0x75AE,
	0x8550, 0x14F2};
const uint16 kWindow555Second[] = {
	0x3888, 0xC82A, 0x5BCC, 0xEB6E, 0x7B10, 0x8AB2, 0x1A54, 0xA9F6, 0xC069, 0x500B,
	0xE3AD, 0x734F, 0x82F1, 0x1293, 0xA235, 0x31D7, 0x484A, 0xDBEC, 0x6B8E, 0xFB30,
	0x0AD2, 0x9A74, 0x2A16, 0xB9B8, 0xD02B, 0x63CD, 0xF36F, 0x0311, 0x92B3, 0x2255,
	0xB1F7, 0x4199};
const uint16 kWindow555Smooth[] = {
	0x0FE1, 0x9F83, 0x2F25, 0xBEC7, 0x4E69, 0xDE0B, 0x6DAD, 0xFD4F, 0x97C2, 0x2764,
	0x4449, 0x678D, 0x26D1, 0x2615, 0xF58E, 0x0530, 0x1FA3, 0xAF45, 0x560B, 0x574F,
	0x1693, 0x35D7, 0x7D6F, 0x8D11, 0xA784, 0x3726, 0xC6C8, 0x566A, 0xE60C, 0x75AE,
	0x8550, 0x14F2};
const uint16 kWindow555Plain[] = {
	0x0FE1, 0x9F83, 0x2F25, 0xBEC7, 0x4E69, 0xDE0B, 0x6DAD, 0xFD4F, 0x97C2, 0x2764,
	0x3888, 0x5BCC, 0x7B10, 0x1A54, 0xF58E, 0x0530, 0x1FA3, 0xAF45, 0x484A, 0x6B8E,
	0x0AD2, 0x2A16, 0x7D6F, 0x8D11, 0xA784, 0x3726, 0xC6C8, 0x566A, 0xE60C, 0x75AE,
	0x8550, 0x14F2};
const uint16 kWindow565First[] = {
	0x1FE1, 0x3F43, 0x5EA5, 0x7E07, 0x9D69, 0xBCCB, 0xDC2D, 0xFB8F, 0x2F82, 0x4EE4,
	0x6E46, 0x8DA8, 0xAD0A, 0xCC6C, 0xEBCE, 0x0B30, 0x3F23, 0x5E85, 0x7DE7, 0x9D49,
	0xBCAB, 0xDC0D, 0xFB6F, 0x1AD1, 0x4EC4, 0x6E26, 0x8D88, 0xACEA, 0xCC4C, 0xEBAE,
	0x0B10, 0x2A72};
const uint16 kWindow565Second[] = {
	0x7108, 0x906A, 0xB7CC, 0xD72E, 0xF690, 0x15F2, 0x3554, 0x54B6, 0x80A9, 0xA00B,
	0xC76D, 0xE6CF, 0x0631, 0x2593, 0x44F5, 0x6457, 0x904A, 0xB7AC, 0xD70E, 0xF670,
	0x15D2, 0x3534, 0x5496, 0x73F8, 0xA7EB, 0xC74D, 0xE6AF, 0x0611, 0x2573, 0x44D5,
	0x6437, 0x8399};
const uint16 kWindow565Smooth[] = {
	0x7108, 0x906A, 0xB7CC, 0xD72E, 0xF690, 0x15F2, 0x3554, 0x54B6, 0x80A9, 0xA00B,
	0x3762, 0x7626, 0xB4EA, 0xB3AE, 0x44F5, 0x6457, 0x904A, 0xB7AC, 0x56A4, 0x9568,
	0xD42C, 0x52F0, 0x5496, 0x73F8, 0xA7EB, 0xC74D, 0xE6AF, 0x0611, 0x2573, 0x44D5,
	0x6437, 0x8399};
const uint16 kWindow565Plain[] = {
	0x7108, 0x906A, 0xB7CC, 0xD72E, 0xF690, 0x15F2, 0x3554, 0x54B6, 0x80A9, 0xA00B,
	0x1FE1, 0x5EA5, 0x9D69, 0xDC2D, 0x44F5, 0x6457, 0x904A, 0xB7AC, 0x3F23, 0x7DE7,
	0xBCAB, 0xFB6F, 0x5496, 0x73F8, 0xA7EB, 0xC74D, 0xE6AF, 0x0611, 0x2573, 0x44D5,
	0x6437, 0x8399};

struct ZoomCase {
	const char *name;
	int variant;
	int32 percent;
	int32 distance;
	int width;
	int height;
	QuickTime::OSType format;
	const void *first;
	const void *second;
	const void *smooth;
	const void *plain;
};

const ZoomCase kZoomCases[] = {
	{"magnify32", 5, 0x10000, 0x10000, 4, 2, QuickTimeModern::kPixel32BGRA, kMagnify32First, kMagnify32Second, kMagnify32Smooth, kMagnify32Plain},
	{"window32", 1, 0x0, 0x10000, 8, 4, QuickTimeModern::kPixel32BGRA, kWindow32First, kWindow32Second, kWindow32Smooth, kWindow32Plain},
	{"shifted32", 3, 0x0, 0x10000, 8, 4, QuickTimeModern::kPixel32BGRA, kShifted32First, kShifted32Second, kShifted32Smooth, kShifted32Plain},
	{"second555", 6, 0x8000, 0x10000, 4, 2, QuickTimeModern::kPixel16LE555, kSecond555First, kSecond555Second, kSecond555Smooth, kSecond555Plain},
	{"magnify565", 5, 0x10000, 0x10000, 4, 2, QuickTimeModern::kPixel16LE565, kMagnify565First, kMagnify565Second, kMagnify565Smooth, kMagnify565Plain},
	{"window555", 1, 0x0, 0x10000, 8, 4, QuickTimeModern::kPixel16LE555, kWindow555First, kWindow555Second, kWindow555Smooth, kWindow555Plain},
	{"window565", 2, 0x10000, 0x10000, 8, 4, QuickTimeModern::kPixel16LE565, kWindow565First, kWindow565Second, kWindow565Smooth, kWindow565Plain},
};

// The two sources of an effect, in the format that the frame draws in, and what the first one says about its fields
class Pictures : public QuickTimeModern::EffectContext {
public:
	Pictures(int width, int height, QuickTime::OSType format) : _width(width), _height(height), _format(format), fieldsKnown(false) {
		timing.scale = 600;
		timing.virtualStart = 0;
		timing.virtualDuration = 1200;
		timing.value = 0;
		Graphics::PixelFormat surfaceFormat;
		QuickTimeModern::pixelFormatOfTag((QuickTimeModern::PixelFormatTag)format, surfaceFormat);
		_first.create(width, height, surfaceFormat);
		_second.create(width, height, surfaceFormat);
	}

	~Pictures() override {
		_first.free();
		_second.free();
	}

	// Give the pixels of a source, row after row
	void fill(bool second, const void *pixels) { copy(second ? _second : _first, pixels); }

	// Give all the pixels of a source the same value
	void fillAll(bool second, uint32 value) {
		Graphics::Surface &surface = second ? _second : _first;
		for (int y = 0; y < _height; y++) {
			for (int x = 0; x < _width; x++)
				put(surface, x, y, value);
		}
	}

	const QuickTimeModern::EffectTime &frameTime() const override { return timing; }

	const Graphics::Surface *source(QuickTime::OSType name, int width, int height) override {
		return sourceInFormat(name, width, height, QuickTimeModern::kPixel32BGRA);
	}

	const Graphics::Surface *sourceInFormat(QuickTime::OSType name, int width, int height, QuickTime::OSType format) override {
		if (format != _format)
			return nullptr;

		return name == MKTAG('s', 'r', 'c', 'A') ? &_first : &_second;
	}

	bool sourceFields(QuickTime::OSType name, QuickTimeModern::EffectFields &answer) override {
		answer = fields;
		return fieldsKnown;
	}

	QuickTimeModern::EffectTime timing;
	QuickTimeModern::EffectFields fields;
	bool fieldsKnown;

private:
	int _width;
	int _height;
	QuickTime::OSType _format;
	Graphics::Surface _first;
	Graphics::Surface _second;

	void put(Graphics::Surface &surface, int x, int y, uint32 value) {
		byte *pixel = static_cast<byte *>(surface.getBasePtr(x, y));
		if (surface.format.bytesPerPixel == 2)
			WRITE_UINT16(pixel, (uint16)value);
		else
			WRITE_UINT32(pixel, value);
	}

	void copy(Graphics::Surface &surface, const void *pixels) {
		for (int y = 0; y < _height; y++) {
			for (int x = 0; x < _width; x++) {
				const int index = y * _width + x;
				put(surface, x, y, surface.format.bytesPerPixel == 2 ? static_cast<const uint16 *>(pixels)[index] : static_cast<const uint32 *>(pixels)[index]);
			}
		}
	}
};

// The sample of an effect with two sources and the atoms that a test adds
Bytes sample(QuickTime::OSType effect, const Common::Array<Bytes> &extra) {
	using namespace QuickTimeModernSpriteTest;

	Common::Array<Bytes> children;
	children.push_back(leaf(MKTAG('w', 'h', 'a', 't'), 1, bytes32(effect)));
	children.push_back(leaf(MKTAG('s', 'r', 'c', 's'), 1, bytes32(2)));
	children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 1, bytes32(MKTAG('s', 'r', 'c', 'A'))));
	children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 2, bytes32(MKTAG('s', 'r', 'c', 'B'))));
	for (uint i = 0; i < extra.size(); i++)
		children.push_back(extra[i]);

	return container(node(MKTAG('s', 'e', 'a', 'n'), 1, children));
}

Bytes number(QuickTime::OSType type, uint32 value) {
	return QuickTimeModernSpriteTest::leaf(type, 1, QuickTimeModernSpriteTest::bytes32(value));
}

// The colour of a border: three 16 bit numbers
Bytes color(uint16 red, uint16 green, uint16 blue) {
	Bytes data;
	const uint16 channels[3] = {red, green, blue};
	for (int i = 0; i < 3; i++) {
		data.push_back((byte)(channels[i] >> 8));
		data.push_back((byte)channels[i]);
	}

	return QuickTimeModernSpriteTest::leaf(MKTAG('b', 'c', 'l', 'r'), 1, data);
}

// Run a frame of an effect into a picture of a format: the pixels, row after row
QuickTime::ComponentResult render(QuickTimeModern::EffectCodec &codec, Pictures &pictures, QuickTime::OSType effect, const Bytes &data, int width,
		int height, QuickTime::OSType format, uint32 accuracy, Common::Array<uint32> &pixels) {
	QuickTime::SampleDescription description;
	description.kind = QuickTime::kMediaVideo;
	description.format = effect;
	description.video.width = width;
	description.video.height = height;

	Graphics::PixelFormat surfaceFormat;
	QuickTimeModern::pixelFormatOfTag((QuickTimeModern::PixelFormatTag)format, surfaceFormat);
	Graphics::Surface picture;
	picture.create(width, height, surfaceFormat);

	QuickTimeModern::IcmFrame frame;
	frame.description = &description;
	frame.data = data.data();
	frame.size = data.size();
	frame.destination = &picture;
	frame.effect = &pictures;
	frame.accuracy = accuracy;

	uint16 completion = 0;
	const QuickTime::ComponentResult result = codec.bandDecompress(nullptr, frame, completion);
	pixels.clear();
	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			const byte *pixel = static_cast<const byte *>(picture.getBasePtr(x, y));
			pixels.push_back(picture.format.bytesPerPixel == 2 ? READ_UINT16(pixel) : READ_UINT32(pixel));
		}
	}

	picture.free();
	return result;
}

// The formats that an effect asks for a destination
Common::Array<QuickTime::OSType> formatsFor(QuickTimeModern::EffectCodec &codec, QuickTime::OSType destination) {
	QuickTime::SampleDescription description;
	description.kind = QuickTime::kMediaVideo;
	description.video.width = 16;
	description.video.height = 8;

	QuickTimeModern::IcmFrame frame;
	frame.description = &description;
	frame.destinationFormat = (QuickTimeModern::PixelFormatTag)destination;
	QuickTimeModern::CodecWants wants;
	codec.preDecompress(nullptr, frame, wants);
	return wants.pixelFormats;
}

// The zoom for a case of the table
bool zoomMatches(const ZoomCase &test, uint32 accuracy, const void *expected, Common::Array<uint32> &pixels) {
	using namespace QuickTimeModernSpriteTest;

	Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createZoomEffect(QuickTime::kVersion4_12));
	Pictures pictures(test.width, test.height, test.format);
	pictures.fill(false, test.first);
	pictures.fill(true, test.second);

	Common::Array<Bytes> extra;
	extra.push_back(number(MKTAG('p', 'c', 'n', 't'), (uint32)test.percent));
	extra.push_back(number(MKTAG('z', 'v', 'a', 'r'), (uint32)test.variant));
	const QuickTime::ComponentResult result = render(*codec, pictures, MKTAG('z', 'o', 'o', 'm'), sample(MKTAG('z', 'o', 'o', 'm'), extra), test.width,
		test.height, test.format, accuracy, pixels);
	if (result != QuickTime::kNoErr)
		return false;

	const bool wide = test.format == QuickTimeModern::kPixel32BGRA;
	for (uint i = 0; i < pixels.size(); i++) {
		const uint32 want = wide ? static_cast<const uint32 *>(expected)[i] : static_cast<const uint16 *>(expected)[i];
		// The effect makes the alpha byte of a 32 bit picture opaque
		if ((wide ? (want | 0xFF000000u) : want) != pixels[i])
			return false;
	}

	return true;
}

// The pictures of the wipes: each source has one value
const uint32 kFirst32 = 0xFF101010u;
const uint32 kSecond32 = 0xFFF0F0F0u;
const uint32 kFirst16 = 0x1234;
const uint32 kSecond16 = 0x2ABC;
const int kWidth = 16;
const int kHeight = 8;

// The wipe from the left at half of the effect, with the atoms that a test adds
Bytes wipe(const Common::Array<Bytes> &extra, bool half) {
	Common::Array<Bytes> atoms;
	atoms.push_back(number(MKTAG('w', 'p', 'I', 'D'), 1));
	if (half)
		atoms.push_back(number(MKTAG('p', 'c', 'n', 't'), 0x8000));

	for (uint i = 0; i < extra.size(); i++)
		atoms.push_back(extra[i]);

	return sample(MKTAG('s', 'm', 'p', 't'), atoms);
}

// How many pixels of a row come from the second source: the ones that are not of the first one
int secondInRow(const Common::Array<uint32> &pixels, int row, uint32 first) {
	int count = 0;
	for (int x = 0; x < kWidth; x++)
		count += pixels[row * kWidth + x] != first ? 1 : 0;

	return count;
}

// The channels of a 5-5-5 or a 5-6-5 pixel as 5 bit numbers
void channels(uint32 pixel, bool green6, int &red, int &green, int &blue) {
	blue = pixel & 0x1F;
	green = green6 ? (pixel >> 6) & 0x1F : (pixel >> 5) & 0x1F;
	red = green6 ? (pixel >> 11) & 0x1F : (pixel >> 10) & 0x1F;
}

} // End of namespace QuickTimeModernEffectsExtraTest

class QuickTimeModernEffectsExtraTestSuite : public CxxTest::TestSuite {
public:
	void test_the_zoom_interpolates_when_the_accuracy_is_above_normal() {
		using namespace QuickTimeModernEffectsExtraTest;

		for (uint i = 0; i < ARRAYSIZE(kZoomCases); i++) {
			Common::Array<uint32> pixels;
			TSM_ASSERT(kZoomCases[i].name, zoomMatches(kZoomCases[i], kBestAccuracy, kZoomCases[i].smooth, pixels));
		}
	}

	void test_the_zoom_copies_pixels_when_the_accuracy_is_normal() {
		using namespace QuickTimeModernEffectsExtraTest;

		for (uint i = 0; i < ARRAYSIZE(kZoomCases); i++) {
			Common::Array<uint32> pixels;
			TSM_ASSERT(kZoomCases[i].name, zoomMatches(kZoomCases[i], kNormalAccuracy, kZoomCases[i].plain, pixels));
		}
	}

	void test_the_accuracy_that_the_zoom_interpolates_from_is_above_512() {
		using namespace QuickTimeModernEffectsExtraTest;

		Common::Array<uint32> pixels;
		TS_ASSERT(zoomMatches(kZoomCases[1], 513, kZoomCases[1].smooth, pixels));
		TS_ASSERT(zoomMatches(kZoomCases[1], 0, kZoomCases[1].plain, pixels));
	}

	void test_the_formats_that_the_wipe_asks_for_are_the_ones_of_the_display_or_the_fallback_list() {
		using namespace QuickTimeModernEffectsExtraTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createSmpteEffect(QuickTime::kVersion4_12));
		Common::Array<QuickTime::OSType> list = formatsFor(*codec, QuickTimeModern::kPixel16LE555);
		TS_ASSERT_EQUALS(list.size(), 1u);
		TS_ASSERT_EQUALS(list[0], (QuickTime::OSType)QuickTimeModern::kPixel16LE555);
		list = formatsFor(*codec, QuickTimeModern::kPixel16LE565);
		TS_ASSERT_EQUALS(list.size(), 1u);
		TS_ASSERT_EQUALS(list[0], (QuickTime::OSType)QuickTimeModern::kPixel16LE565);
		list = formatsFor(*codec, QuickTimeModern::kPixel32BGRA);
		TS_ASSERT_EQUALS(list.size(), 1u);
		TS_ASSERT_EQUALS(list[0], (QuickTime::OSType)QuickTimeModern::kPixel32BGRA);

		// A picture of 16 bits cannot be drawn into a display of 24 bits: its list starts with the 32 bit formats
		list = formatsFor(*codec, QuickTimeModern::kPixel24BGR);
		TS_ASSERT(list.size() > 0);
		TS_ASSERT_EQUALS(list[0], (QuickTime::OSType)QuickTimeModern::kPixel32BGRA);
		for (uint i = 0; i < list.size(); i++)
			TS_ASSERT(list[i] != (QuickTime::OSType)QuickTimeModern::kPixel16LE555 && list[i] != (QuickTime::OSType)QuickTimeModern::kPixel16LE565);
	}

	void test_the_wipe_selects_pixels_of_16_bits_by_its_mask() {
		using namespace QuickTimeModernEffectsExtraTest;

		const QuickTime::OSType formats[2] = {QuickTimeModern::kPixel16LE555, QuickTimeModern::kPixel16LE565};
		for (int f = 0; f < 2; f++) {
			Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createSmpteEffect(QuickTime::kVersion4_12));
			Pictures pictures(kWidth, kHeight, formats[f]);
			pictures.fillAll(false, kFirst16);
			pictures.fillAll(true, kSecond16);
			Common::Array<Bytes> extra;
			Common::Array<uint32> pixels;

			// The second picture comes from the left: eight columns at half of the percent, none at 0 and all of them at 1
			TS_ASSERT_EQUALS(render(*codec, pictures, MKTAG('s', 'm', 'p', 't'), wipe(extra, true), kWidth, kHeight, formats[f], kNormalAccuracy, pixels),
				QuickTime::kNoErr);
			for (int y = 0; y < kHeight; y++) {
				TS_ASSERT_EQUALS(pixels[y * kWidth], kSecond16);
				TS_ASSERT_EQUALS(pixels[y * kWidth + 7], kSecond16);
				TS_ASSERT_EQUALS(pixels[y * kWidth + 8], kFirst16);
				TS_ASSERT_EQUALS(pixels[y * kWidth + 15], kFirst16);
			}

			extra.push_back(number(MKTAG('p', 'c', 'n', 't'), 0));
			render(*codec, pictures, MKTAG('s', 'm', 'p', 't'), wipe(extra, false), kWidth, kHeight, formats[f], kNormalAccuracy, pixels);
			TS_ASSERT_EQUALS(secondInRow(pixels, 3, kFirst16), 0);
			extra[0] = number(MKTAG('p', 'c', 'n', 't'), 0x10000);
			render(*codec, pictures, MKTAG('s', 'm', 'p', 't'), wipe(extra, false), kWidth, kHeight, formats[f], kNormalAccuracy, pixels);
			TS_ASSERT_EQUALS(secondInRow(pixels, 3, kFirst16), kWidth);
		}
	}

	void test_the_border_is_drawn_in_the_pixels_of_a_display_of_16_bits() {
		using namespace QuickTimeModernEffectsExtraTest;

		// The colour is the pixel of the display: red takes the top five bits of a 5-5-5 pixel and of a 5-6-5 one; the 5-6-5 pixels of the border
		// are written with their two bytes the other way round
		const QuickTime::OSType formats[2] = {QuickTimeModern::kPixel16LE555, QuickTimeModern::kPixel16LE565};
		const uint32 red[2] = {0x7C00, 0x00F8};
		for (int f = 0; f < 2; f++) {
			Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createSmpteEffect(QuickTime::kVersion4_12));
			Pictures pictures(kWidth, kHeight, formats[f]);
			pictures.fillAll(false, kFirst16);
			pictures.fillAll(true, kSecond16);
			Common::Array<Bytes> extra;
			extra.push_back(number(MKTAG('w', 'i', 'd', 't'), 0x20000));
			extra.push_back(color(0xFFFF, 0, 0));
			Common::Array<uint32> pixels;
			TS_ASSERT_EQUALS(render(*codec, pictures, MKTAG('s', 'm', 'p', 't'), wipe(extra, true), kWidth, kHeight, formats[f], kNormalAccuracy, pixels),
				QuickTime::kNoErr);

			// Two pixels wide along the edge at half of the width, the picture as it was elsewhere
			TS_ASSERT_EQUALS(pixels[3 * kWidth + 7], red[f]);
			TS_ASSERT_EQUALS(pixels[3 * kWidth + 8], red[f]);
			TS_ASSERT_EQUALS(pixels[3 * kWidth + 6], kSecond16);
			TS_ASSERT_EQUALS(pixels[3 * kWidth + 9], kFirst16);
		}
	}

	void test_the_soft_pixels_of_the_border_are_mixed_from_the_five_bit_channels() {
		using namespace QuickTimeModernEffectsExtraTest;

		// White over black with a band of one and a half pixels: the pixels at its sides take a part of the colour. The part is the
		// same as for a picture of 32 bits, in 256ths; a channel has 8 bits there and 5 here
		Common::Array<Bytes> extra;
		extra.push_back(number(MKTAG('w', 'i', 'd', 't'), 0x18000));
		extra.push_back(color(0xFFFF, 0xFFFF, 0xFFFF));
		extra.push_back(number(MKTAG('s', 'o', 'f', 't'), 1));

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec32(QuickTimeModern::createSmpteEffect(QuickTime::kVersion4_12));
		Pictures wide(kWidth, kHeight, QuickTimeModern::kPixel32BGRA);
		wide.fillAll(false, 0xFF000000u);
		wide.fillAll(true, 0xFF000000u);
		Common::Array<uint32> wide32;
		TS_ASSERT_EQUALS(render(*codec32, wide, MKTAG('s', 'm', 'p', 't'), wipe(extra, true), kWidth, kHeight, QuickTimeModern::kPixel32BGRA,
			kNormalAccuracy, wide32), QuickTime::kNoErr);

		const QuickTime::OSType formats[2] = {QuickTimeModern::kPixel16LE555, QuickTimeModern::kPixel16LE565};
		int soft = 0;
		for (int f = 0; f < 2; f++) {
			Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createSmpteEffect(QuickTime::kVersion4_12));
			Pictures narrow(kWidth, kHeight, formats[f]);
			narrow.fillAll(false, 0);
			narrow.fillAll(true, 0);
			Common::Array<uint32> pixels;
			TS_ASSERT_EQUALS(render(*codec, narrow, MKTAG('s', 'm', 'p', 't'), wipe(extra, true), kWidth, kHeight, formats[f], kNormalAccuracy, pixels),
				QuickTime::kNoErr);

			for (int y = 0; y < kHeight; y++) {
				for (int x = 0; x < kWidth; x++) {
					const uint32 level = wide32[y * kWidth + x] & 0xFF;
					int red, green, blue;
					uint32 pixel = pixels[y * kWidth + x];
					if (f == 1)
						pixel = ((pixel & 0xFF) << 8) | (pixel >> 8);

					channels(pixel, f == 1, red, green, blue);
					TS_ASSERT_EQUALS(red, green);
					TS_ASSERT_EQUALS(green, blue);

					// A weight w out of 256 gives w * 255 >> 8 in 8 bits and w * 31 / 256 in 5 bits
					bool found = false;
					for (int weight = 0; weight <= 256; weight++) {
						if ((uint32)((weight * 255) >> 8) == level && (weight * 31) / 256 == blue)
							found = true;
					}

					TS_ASSERT(found);
					soft += level != 0 && level != 255 ? 1 : 0;
				}
			}
		}

		// There are soft pixels to compare: two columns of a band in each row, in each of the two displays
		TS_ASSERT(soft >= 2 * kHeight);
	}

	void test_a_source_of_two_fields_takes_a_percent_for_each_field() {
		using namespace QuickTimeModernEffectsExtraTest;

		// The percent goes from 0 to 1 over 1200 ticks. At 600 the first field is at one half and the second one, half a frame (150 ticks) of the
		// source later, at 5/8: the rows of the first field cover 8 columns and the ones of the second field 10
		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createSmpteEffect(QuickTime::kVersion4_12));
		Pictures pictures(kWidth, kHeight, QuickTimeModern::kPixel32BGRA);
		pictures.fillAll(false, kFirst32);
		pictures.fillAll(true, kSecond32);
		pictures.timing.value = 600;
		pictures.fieldsKnown = true;
		pictures.fields.count = 2;
		pictures.fields.detail = 1;
		pictures.fields.duration = 300;
		pictures.fields.scale = 600;
		Common::Array<Bytes> extra;
		Common::Array<uint32> pixels;
		TS_ASSERT_EQUALS(render(*codec, pictures, MKTAG('s', 'm', 'p', 't'), wipe(extra, false), kWidth, kHeight, QuickTimeModern::kPixel32BGRA,
			kNormalAccuracy, pixels), QuickTime::kNoErr);
		for (int y = 0; y < kHeight; y++)
			TS_ASSERT_EQUALS(secondInRow(pixels, y, kFirst32), y % 2 == 0 ? 8 : 10);

		// The details 2 and 6 put the second field first: the even rows then take the later percent
		pictures.fields.detail = 6;
		render(*codec, pictures, MKTAG('s', 'm', 'p', 't'), wipe(extra, false), kWidth, kHeight, QuickTimeModern::kPixel32BGRA, kNormalAccuracy, pixels);
		for (int y = 0; y < kHeight; y++)
			TS_ASSERT_EQUALS(secondInRow(pixels, y, kFirst32), y % 2 == 0 ? 10 : 8);

		// The time of the second field is kept from the first frame: a longer frame does not move it
		pictures.fields.detail = 5;
		pictures.fields.duration = 1200;
		render(*codec, pictures, MKTAG('s', 'm', 'p', 't'), wipe(extra, false), kWidth, kHeight, QuickTimeModern::kPixel32BGRA, kNormalAccuracy, pixels);
		for (int y = 0; y < kHeight; y++)
			TS_ASSERT_EQUALS(secondInRow(pixels, y, kFirst32), y % 2 == 0 ? 8 : 10);
	}

	void test_the_fields_count_only_when_the_picture_has_two_with_a_known_order() {
		using namespace QuickTimeModernEffectsExtraTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createSmpteEffect(QuickTime::kVersion4_12));
		Pictures pictures(kWidth, kHeight, QuickTimeModern::kPixel32BGRA);
		pictures.fillAll(false, kFirst32);
		pictures.fillAll(true, kSecond32);
		pictures.timing.value = 600;
		pictures.fieldsKnown = true;
		pictures.fields.duration = 300;
		pictures.fields.scale = 600;
		Common::Array<Bytes> extra;
		Common::Array<uint32> pixels;

		// One field, an order that the wipe does not know, or a source that says nothing: every row is at the percent of the effect
		const int counts[3] = {1, 2, 2};
		const int details[3] = {1, 9, 14};
		for (int i = 0; i < 3; i++) {
			pictures.fields.count = (byte)counts[i];
			pictures.fields.detail = (byte)details[i];
			render(*codec, pictures, MKTAG('s', 'm', 'p', 't'), wipe(extra, false), kWidth, kHeight, QuickTimeModern::kPixel32BGRA, kNormalAccuracy,
				pixels);
			for (int y = 0; y < kHeight; y++)
				TS_ASSERT_EQUALS(secondInRow(pixels, y, kFirst32), 8);
		}

		pictures.fieldsKnown = false;
		pictures.fields.count = 2;
		pictures.fields.detail = 1;
		render(*codec, pictures, MKTAG('s', 'm', 'p', 't'), wipe(extra, false), kWidth, kHeight, QuickTimeModern::kPixel32BGRA, kNormalAccuracy, pixels);
		for (int y = 0; y < kHeight; y++)
			TS_ASSERT_EQUALS(secondInRow(pixels, y, kFirst32), 8);

		// A percent that does not change with the time gives both fields the same rows, and 3.0 does not look at the fields
		pictures.fieldsKnown = true;
		extra.push_back(number(MKTAG('p', 'c', 'n', 't'), 0x8000));
		render(*codec, pictures, MKTAG('s', 'm', 'p', 't'), wipe(extra, false), kWidth, kHeight, QuickTimeModern::kPixel32BGRA, kNormalAccuracy, pixels);
		for (int y = 0; y < kHeight; y++)
			TS_ASSERT_EQUALS(secondInRow(pixels, y, kFirst32), 8);

		Common::ScopedPtr<QuickTimeModern::EffectCodec> old(QuickTimeModern::createSmpteEffect(QuickTime::kVersion3_0));
		extra.clear();
		render(*old, pictures, MKTAG('s', 'm', 'p', 't'), wipe(extra, false), kWidth, kHeight, QuickTimeModern::kPixel32BGRA, kNormalAccuracy, pixels);
		for (int y = 0; y < kHeight; y++)
			TS_ASSERT_EQUALS(secondInRow(pixels, y, kFirst32), 8);
	}

	void test_the_border_of_an_interlaced_wipe_follows_the_percent_of_each_field() {
		using namespace QuickTimeModernEffectsExtraTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createSmpteEffect(QuickTime::kVersion4_12));
		Pictures pictures(kWidth, kHeight, QuickTimeModern::kPixel32BGRA);
		pictures.fillAll(false, kFirst32);
		pictures.fillAll(true, kSecond32);
		pictures.timing.value = 600;
		pictures.fieldsKnown = true;
		pictures.fields.count = 2;
		pictures.fields.detail = 1;
		pictures.fields.duration = 300;
		pictures.fields.scale = 600;
		Common::Array<Bytes> extra;
		extra.push_back(number(MKTAG('w', 'i', 'd', 't'), 0x20000));
		extra.push_back(color(0xFFFF, 0, 0));
		Common::Array<uint32> pixels;
		TS_ASSERT_EQUALS(render(*codec, pictures, MKTAG('s', 'm', 'p', 't'), wipe(extra, false), kWidth, kHeight, QuickTimeModern::kPixel32BGRA,
			kNormalAccuracy, pixels), QuickTime::kNoErr);

		// A band of two pixels along the edge of each field: columns 7 and 8 on the even rows, 9 and 10 on the odd ones
		const uint32 red = 0xFFFF0000u;
		for (int y = 0; y < kHeight; y++) {
			const int edge = y % 2 == 0 ? 8 : 10;
			TS_ASSERT_EQUALS(pixels[y * kWidth + edge - 1], red);
			TS_ASSERT_EQUALS(pixels[y * kWidth + edge], red);
			TS_ASSERT_EQUALS(pixels[y * kWidth + edge - 2], kSecond32);
			TS_ASSERT_EQUALS(pixels[y * kWidth + edge + 1], kFirst32);
		}
	}
};
