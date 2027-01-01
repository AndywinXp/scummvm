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
	kRelease2_12 = 2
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
	 createRawCodec}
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

} // End of namespace QuickTime
