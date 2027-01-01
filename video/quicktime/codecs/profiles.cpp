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

#include "video/quicktime/codecs/codec_component.h"

#include "common/textconsole.h"
#include "common/util.h"

#include "video/quicktime/codecs/qt_codecs.h"
#include "video/quicktime/component/builtin.h"
#include "video/quicktime/runtime.h"

namespace QuickTime {

namespace {

#define BITMAP_TYPE(type) (1u << (type))

const uint32 kDirectAndIndexedTypes = BITMAP_TYPE(kBitmapIndex8) | BITMAP_TYPE(kBitmapRgb555) | BITMAP_TYPE(kBitmapRgb565) |
	BITMAP_TYPE(kBitmapRgb888) | BITMAP_TYPE(kBitmapBgr888) | BITMAP_TYPE(kBitmapRgb565Swapped);
const uint32 kCinepak32BitTypes = BITMAP_TYPE(kBitmapArgb32) | BITMAP_TYPE(kBitmapRgba32) | BITMAP_TYPE(kBitmapAbgr32) |
	BITMAP_TYPE(kBitmapBgra32) | BITMAP_TYPE(kBitmapUyvy);

const uint64 kDepth8Or40 = (1ull << 8) | (1ull << 40);
const uint64 kRawOnlyDepths = (1ull << 1) | (1ull << 2) | (1ull << 4) | (1ull << 32);

enum {
	kRelease1_1 = 0,
	kRelease2_01 = 1,
	kRelease2_12 = 2,
	kRelease5_02 = 3  // after the legacy releases: the rows with it are not registered for them
};

struct BuiltinEntry {
	CodecProfile profile;
	CodecFactory factory;
};

// The five decompressors that every legacy release has, with the values of their modules. The two
// releases of 16 bit modules, 1.1 and 2.01, answer alike. The 32 bit modules of 2.12 differ in the
// component flags of Cinepak and raw, in the Cinepak formats (32 bit pixels, half size) and in the
// behaviour of some decoders.
const BuiltinEntry kBuiltinCodecs[] = {
	{{MKTAG('c', 'v', 'i', 'd'), "Apple Cinepak", 1, kRelease1_1, kRelease2_12, 3, kScaleHalf | kScaleDouble, 186, 8, 4,
	  Graphics::PixelFormat::createFormatRGBA32(), kProfileWrapped | kProfileCinepakBands, 0x2420, {0x0C5C, 0x2C5C}, 24, 0, 0, 0, 0, 8, 4, 4,
	  kDirectAndIndexedTypes, kCinepak32BitTypes, true, false},
	 createCinepakCodec},
	{{MKTAG('r', 'p', 'z', 'a'), "Apple RPZA", 1, kRelease1_1, kRelease2_12, 3, kScaleDouble, 117, 8, 4,
	  Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0), kProfileWrapped | kProfileRpzaRawRuns, 16, {0x0C5C, 0x0C5C}, 16, 0, 0, 0, 0, 8, 4, 4,
	  kDirectAndIndexedTypes, 0, false, false},
	 createRpzaCodec},
	{{MKTAG('r', 'l', 'e', ' '), "Apple RLE", 2, kRelease1_1, kRelease2_12, 3, kScaleDouble, 269, 2, 1,
	  Graphics::PixelFormat::createFormatRGB24(), kProfileWrapped | kProfileRle32RawRuns, 6015, {0x0C5C, 0x0C5C}, 0, 0, kRawOnlyDepths, 8, 1, 8, 4, 1,
	  kDirectAndIndexedTypes, 0, false, false},
	 createRleCodec},
	{{MKTAG('s', 'm', 'c', ' '), "Apple SMC", 1, kRelease1_1, kRelease2_12, 3, kScaleDouble, 72, 8, 4,
	  Graphics::PixelFormat::createFormatCLUT8(), kProfileWrapped | kProfileSmcSizeFactor, 0x1408, {0x0C5C, 0x0C5C}, 0, kDepth8Or40, 0, 0, 0, 8, 4, 4,
	  kDirectAndIndexedTypes, 0, false, false},
	 createSmcCodec},
	{{MKTAG('r', 'a', 'w', ' '), "Apple Raw", 3, kRelease1_1, kRelease2_12, 1, 0, 392, 3, 1,
	  Graphics::PixelFormat::createFormatRGB24(), kProfileWrapped | kProfileRawCopyLimit, 6015, {0, 0x1C}, 0, 0, 0, 0, 0, 0, 0, 0,
	  0, 0, false, true},
	 createRawCodec},
	// Sorenson Video 3 first shipped with QuickTime 5. The modern engine takes its settings from
	// this row, and registerBuiltinCodecs, which serves the legacy releases only, never registers
	// it.
	{{MKTAG('S', 'V', 'Q', '3'), "Sorenson Video 3", 3, kRelease5_02, kRelease5_02, 1, 0, 350, 8, 2,
	  Graphics::PixelFormat::createFormatARGB32(), kProfileWrapped, 0x2060, {0x400, 0x400}, 32, 0, 0, 0, 0, 0, 0, 0,
	  0, 0, false, true},
	 createSvq3Codec},
	// The codecs that only the modern releases have, which registerBuiltinCodecs never registers
	// either. Microsoft Video 1 writes 8 bit indices or 15 bit colours in the size of its picture
	// rounded up to whole blocks of 4 pixels.
	{{MKTAG('m', 's', 'v', 'c'), "Microsoft Video 1", 3, kRelease5_02, kRelease5_02, 1, 0, 199, 4, 4,
	  Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0), kProfileWrapped, 0x18, {0x18, 0x18}, 0, (1ull << 8) | (1ull << 16), 0, 0, 0, 0, 0, 0,
	  0, 0, false, true},
	 createMsvcCodec},
	// Autodesk Animator (FLI and FLC) writes the pixel format of its destination, from a picture
	// that is 24 bits deep in its description.
	{{MKTAG('f', 'l', 'i', 'c'), "Apple FLC", 3, kRelease5_02, kRelease5_02, 1, 0, 200, 0, 0,
	  Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0), kProfileWrapped, 0x40, {0x30, 0x30}, 0, 1ull << 24, 0, 0, 0, 0, 0, 0,
	  0, 0, false, true},
	 createFlicCodec},
	// Component video: packed 4:2:2 pictures of 16 or 24 bits in their description, which leave as
	// red, green and blue.
	{{MKTAG('y', 'u', 'v', '2'), "Apple Component Video - YUV", 3, kRelease5_02, kRelease5_02, 1, 0, 200, 0, 0,
	  Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0), kProfileWrapped, 0x40, {0x4379F8, 0x4379F8}, 0, (1ull << 16) | (1ull << 24), 0, 0, 0, 0, 0, 0,
	  0, 0, false, true},
	 createYuv2Codec},
	// Photo-JPEG of the modern releases: pictures of 24 bits (colour), 32 bits (colour with an
	// alpha plane) or 40 bits (grey) in their description.
	{{MKTAG('j', 'p', 'e', 'g'), "Apple Photo - JPEG", 3, kRelease5_02, kRelease5_02, 1, 0, 400, 0, 0,
	  Graphics::PixelFormat::createFormatRGB24(), kProfileWrapped, 0x440, {0x400028, 0x400028}, 0, (1ull << 24) | (1ull << 32) | (1ull << 40), 0, 0, 0, 0, 0, 0,
	  0, 0, false, true},
	 createJpegCodec},
	// Motion-JPEG A and B of the modern releases: pictures of two interlaced fields, 24 bits
	// (colour), 32 bits (colour with an alpha plane) or 40 bits (grey) in their description,
	// decoded as Photo-JPEG is.
	{{MKTAG('m', 'j', 'p', 'a'), "Apple Motion JPEG A", 3, kRelease5_02, kRelease5_02, 1, 0, 400, 0, 0,
	  Graphics::PixelFormat::createFormatRGB24(), kProfileWrapped, 0x440, {0x28, 0x28}, 0, (1ull << 24) | (1ull << 32) | (1ull << 40), 0, 0, 0, 0, 0, 0,
	  0, 0, false, true},
	 createMjpaCodec},
	{{MKTAG('m', 'j', 'p', 'b'), "Apple Motion JPEG B", 3, kRelease5_02, kRelease5_02, 1, 0, 400, 0, 0,
	  Graphics::PixelFormat::createFormatRGB24(), kProfileWrapped, 0x440, {0x28, 0x28}, 0, (1ull << 24) | (1ull << 32) | (1ull << 40), 0, 0, 0, 0, 0, 0,
	  0, 0, false, true},
	 createMjpbCodec},
	// The Motion-JPEG of AVI files and the AVR format, which the same decoder serves: their
	// description has the same depths and their pictures are made as those of Motion-JPEG A are.
	{{MKTAG('a', 'v', 'r', ' '), "Apple AVR JPEG", 3, kRelease5_02, kRelease5_02, 1, 0, 400, 0, 0,
	  Graphics::PixelFormat::createFormatRGB24(), kProfileWrapped, 0x440, {0x28, 0x28}, 0, (1ull << 24) | (1ull << 32) | (1ull << 40), 0, 0, 0, 0, 0, 0,
	  0, 0, false, true},
	 createAvrCodec},
	{{MKTAG('d', 'm', 'b', '1'), "Apple OpenDML JPEG", 3, kRelease5_02, kRelease5_02, 1, 0, 400, 0, 0,
	  Graphics::PixelFormat::createFormatRGB24(), kProfileWrapped, 0x440, {0x28, 0x28}, 0, (1ull << 24) | (1ull << 32) | (1ull << 40), 0, 0, 0, 0, 0, 0,
	  0, 0, false, true},
	 createDmb1Codec},
	// Indeo 3 of the modern releases, in each of the spellings of its format: 7 bit planes that
	// leave as red, green and blue.
	{{MKTAG('I', 'V', '3', '2'), "Intel Indeo(TM) Video R3.2", 3, kRelease5_02, kRelease5_02, 1, 0, 0, 0, 0,
	  Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0), kProfileWrapped, 0x2040, {0x838, 0x838}, 32, 0, 0, 0, 0, 0, 0, 0,
	  0, 0, false, true},
	 createIndeo3Codec},
	{{MKTAG('I', 'V', '3', '1'), "Intel Indeo(TM) Video R3.2", 3, kRelease5_02, kRelease5_02, 1, 0, 0, 0, 0,
	  Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0), kProfileWrapped, 0x2040, {0x838, 0x838}, 32, 0, 0, 0, 0, 0, 0, 0,
	  0, 0, false, true},
	 createIndeo3Codec},
	{{MKTAG('i', 'v', '3', '2'), "Intel Indeo(TM) Video R3.2", 3, kRelease5_02, kRelease5_02, 1, 0, 0, 0, 0,
	  Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0), kProfileWrapped, 0x2040, {0x838, 0x838}, 32, 0, 0, 0, 0, 0, 0, 0,
	  0, 0, false, true},
	 createIndeo3Codec},
	{{MKTAG('i', 'v', '3', '1'), "Intel Indeo(TM) Video R3.2", 3, kRelease5_02, kRelease5_02, 1, 0, 0, 0, 0,
	  Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0), kProfileWrapped, 0x2040, {0x838, 0x838}, 32, 0, 0, 0, 0, 0, 0, 0,
	  0, 0, false, true},
	 createIndeo3Codec},
	// Intel Indeo Video 4: pictures of any depth in their description, written as red, green and
	// blue in the format of the display.
	{{MKTAG('I', 'V', '4', '1'), "Intel Indeo(R) Video 4.4", 3, kRelease5_02, kRelease5_02, 1, 0, 100, 0, 0,
	  Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0), kProfileWrapped, 0x20, {0x2C78, 0x2C78}, 32, 0, 0, 0, 0, 0, 0, 0,
	  0, 0, false, true},
	 createIndeo4Codec},
	// Windows bitmaps, plain or run length coded: pictures of 1 to 32 bits in their description,
	// of which each release takes some.
	{{MKTAG('W', 'R', 'L', 'E'), "Apple BMP", 3, kRelease5_02, kRelease5_02, 1, 0, 200, 0, 0,
	  Graphics::PixelFormat::createFormatARGB32(), kProfileWrapped, 0x2D, {0x2D, 0x2D}, 0, 0, 0, 0, 0, 0, 0, 0,
	  0, 0, false, true},
	 createBmpCodec},
	// GIF pictures, of any depth in their description: the decoder writes the pixel size of its destination (8, 16 or 32 bits)
	// and 8 bits for the others
	{{MKTAG('g', 'i', 'f', ' '), "Apple GIF", 3, kRelease5_02, kRelease5_02, 1, 0, 200, 0, 0,
	  Graphics::PixelFormat::createFormatARGB32(), kProfileWrapped, 0x8, {0x400038, 0x400038}, 0, 0, 0, 0, 0, 0, 0, 0,
	  0, 0, false, true},
	 createGifCodec},
	// Sorenson Video 1: it decodes whatever depth the description says to 4:1:0 pictures, which
	// leave as red, green and blue.
	{{MKTAG('S', 'V', 'Q', '1'), "Sorenson Video", 3, kRelease5_02, kRelease5_02, 1, 0, 350, 0, 0,
	  Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0), kProfileWrapped, 0x2040, {0x400, 0x400}, 32, 0, 0, 0, 0, 0, 0, 0,
	  0, 0, false, true},
	 createSvq1Codec},
	// H.263: pictures of the three sizes of the standard, whatever the depth in their description.
	// The decoder writes 32 bit pixels; 3.0 shows them the way its component video does.
	{{MKTAG('h', '2', '6', '3'), "H.263", 3, kRelease5_02, kRelease5_02, 1, 0, 50, 0, 0,
	  Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0), kProfileWrapped, 0x2040, {0x420, 0x420}, 32, 0, 0, 0, 0, 0, 0, 0,
	  0, 0, false, true},
	 createH263Codec}
};

struct ComponentEntry {
	CodecProfile profile;
	Component *(*create)(const CodecProfile &profile, Version version);
};

// The Photo-JPEG and Indeo modules. Their negotiation is not the data driven one of the first five:
// Photo-JPEG answers raw output with the band sizes of its module, and the Indeo modules answer for
// every display from their own rules, so the rows keep what the descriptor and the codec info of
// the module say and the component does the rest.
const ComponentEntry kIndeoJpegCodecs[] = {
	{{MKTAG('j', 'p', 'e', 'g'), "Apple JPEG", 3, kRelease1_1, kRelease2_12, 1, 0, 397, 8, 4,
	  Graphics::PixelFormat::createFormatRGB24(), kProfileWrapped, 0x2420, {0, 0x10}, 24, 0, 0, 0, 0, 0, 0, 0,
	  0, 0, false, true},
	 createJpegComponent},
	{{MKTAG('i', 'v', '3', '1'), "Intel Indeo R3.2", 3, kRelease1_1, kRelease2_12, 3, kScaleDouble, 62, 9, 4,
	  Graphics::PixelFormat::createFormatRGB24(), 0, 0x2038, {0x0C5C, 0x0C5C}, 24, 0, 0, 0, 0, 0, 0, 0,
	  0, 0, false, false},
	 createIndeo3Component},
	{{MKTAG('I', 'V', '3', '1'), "Intel Indeo R3.2", 3, kRelease1_1, kRelease2_12, 3, kScaleDouble, 62, 9, 4,
	  Graphics::PixelFormat::createFormatRGB24(), 0, 0x2038, {0x0C5C, 0x0C5C}, 24, 0, 0, 0, 0, 0, 0, 0,
	  0, 0, false, false},
	 createIndeo3Component},
	{{MKTAG('i', 'v', '3', '2'), "Intel Indeo R3.2", 3, kRelease1_1, kRelease2_12, 3, kScaleDouble, 62, 9, 4,
	  Graphics::PixelFormat::createFormatRGB24(), 0, 0x2038, {0x0C5C, 0x0C5C}, 24, 0, 0, 0, 0, 0, 0, 0,
	  0, 0, false, false},
	 createIndeo3Component},
	{{MKTAG('I', 'V', '3', '2'), "Intel Indeo R3.2", 3, kRelease1_1, kRelease2_12, 3, kScaleDouble, 62, 9, 4,
	  Graphics::PixelFormat::createFormatRGB24(), 0, 0x2038, {0x0C5C, 0x0C5C}, 24, 0, 0, 0, 0, 0, 0, 0,
	  0, 0, false, false},
	 createIndeo3Component},
	{{MKTAG('Y', 'V', 'U', '9'), "Intel Indeo Raw", 3, kRelease1_1, kRelease2_01, 3, kScaleDouble, 124, 9, 4,
	  Graphics::PixelFormat::createFormatRGB24(), 0, 0x2038, {0x0C5C, 0}, 24, 0, 0, 0, 0, 0, 0, 0,
	  0, 0, false, false},
	 createYvu9Component}
};

uint releaseIndex(Version version) {
	if (version >= kVersion2_12)
		return kRelease2_12;

	return version == kVersion2_01 ? kRelease2_01 : kRelease1_1;
}

ComponentDescription describe(const CodecProfile &profile, OSType manufacturer, Version version) {
	const uint32 flags = profile.componentFlags[version >= kVersion2_12 ? kModule32Bit : kModule16Bit];
	return ComponentDescription(MKTAG('d', 'c', 'm', 'p'), profile.fourcc, manufacturer, flags, 0);
}

} // End of anonymous namespace

const CodecProfile *findBuiltinProfile(OSType fourcc) {
	for (uint i = 0; i < ARRAYSIZE(kBuiltinCodecs); i++) {
		if (kBuiltinCodecs[i].profile.fourcc == fourcc)
			return &kBuiltinCodecs[i].profile;
	}

	for (uint i = 0; i < ARRAYSIZE(kIndeoJpegCodecs); i++) {
		if (kIndeoJpegCodecs[i].profile.fourcc == fourcc)
			return &kIndeoJpegCodecs[i].profile;
	}

	return 0;
}

ComponentID registerImageCodec(ComponentManager &manager, Version version, const CodecProfile &profile, Image::Codec *codec, OSType manufacturer) {
	CodecAdapter *adapter = new CodecAdapter(profile, codec, version);
	ComponentInfo info;
	info.name = profile.name;
	const ComponentID id = manager.registerComponent(describe(profile, manufacturer, version), info, adapter, kRegisterOwned);
	if (!id)
		delete adapter;

	return id;
}

ComponentID registerImageCodec(Runtime &runtime, const CodecProfile &profile, Image::Codec *codec, OSType manufacturer) {
	return registerImageCodec(runtime.components(), runtime.version(), profile, codec, manufacturer);
}

uint registerBuiltinCodecs(ComponentManager &manager, Version version) {
	// The modern releases decode through 'imdc' components, not through these.
	if (!isLegacy(version))
		return 0;

	uint registered = 0;
	const uint release = releaseIndex(version);
	for (uint i = 0; i < ARRAYSIZE(kBuiltinCodecs); i++) {
		const CodecProfile &profile = kBuiltinCodecs[i].profile;
		if (release < profile.minVersion || release > profile.maxVersion)
			continue;

		CodecAdapter *adapter = new CodecAdapter(profile, kBuiltinCodecs[i].factory, version);
		ComponentInfo info;
		info.name = profile.name;
		info.version = version >= kVersion2_12 ? 0x2102 : (version == kVersion2_01 ? 0x2001 : 0x0110);
		if (manager.registerComponent(describe(profile, MKTAG('a', 'p', 'p', 'l'), version), info, adapter, kRegisterGlobal | kRegisterOwned)) {
			registered++;
		} else {
			warning("QuickTime: the decompressor '%s' was not registered", tag2str(profile.fourcc));
			delete adapter;
		}
	}

	return registered;
}

Component *createIndeoJpegComponent(OSType format, Version version) {
	for (uint i = 0; i < ARRAYSIZE(kIndeoJpegCodecs); i++) {
		if (kIndeoJpegCodecs[i].profile.fourcc == format)
			return kIndeoJpegCodecs[i].create(kIndeoJpegCodecs[i].profile, version);
	}

	return 0;
}

namespace {

// The hook of the built-in rows of these modules: the component is created for the format of the
// row
ComponentID registerIndeoJpegRow(ComponentManager &manager, const BuiltinComponent &component, void *context) {
	const Version version = (Version)reinterpret_cast<uintptr>(context);
	Component *implementation = createIndeoJpegComponent(component.description.subType, version);
	if (!implementation)
		return 0;

	const ComponentID id = registerBuiltinComponent(manager, component, implementation, kRegisterOwned);
	if (!id)
		delete implementation;

	return id;
}

} // End of anonymous namespace

uint registerIndeoJpegCodecs(ComponentManager &manager, Version version) {
	BuiltinHooks hooks;
	hooks.context = reinterpret_cast<void *>((uintptr)version);
	hooks.hooks[kBuiltinJpeg] = registerIndeoJpegRow;
	hooks.hooks[kBuiltinIndeo3] = registerIndeoJpegRow;
	hooks.hooks[kBuiltinIndeoYvu9] = registerIndeoJpegRow;
	return registerBuiltinComponents(manager, version, hooks);
}

} // End of namespace QuickTime
