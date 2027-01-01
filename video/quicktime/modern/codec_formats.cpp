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

#include "video/quicktime/modern/codec_formats.h"

#include "common/util.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The formats that every release registers with their depth.
struct FormatDepth {
	OSType tag;
	uint depth;
};

const FormatDepth kCommonFormats[] = {
	{kPixel1Mono, 1}, {kPixel2Indexed, 2}, {kPixel4Indexed, 4}, {kPixel8Indexed, 8},
	{kPixel1Gray, 1}, {kPixel2Gray, 2}, {kPixel4Gray, 4}, {kPixel8Gray, 8},
	{kPixel16BE555, 16}, {kPixel24RGB, 24}, {kPixel32ARGB, 32},
	{kPixelYuvs, 16}, {kPixelYuvu, 16},
	{kPixel16LE555, 16}, {kPixel16BE565, 16}, {kPixel16LE565, 16},
	{kPixel24BGR, 24}, {kPixel32BGRA, 32}, {kPixel32ABGR, 32}, {kPixel32RGBA, 32}
};

// The formats that only the table of 3.0 has, and the ones that 4.1.2 added.
const FormatDepth kFirstTableOnly[] = {{kPixel32Cmyk, 32}};
const FormatDepth kSecondTableOnly[] = {{kPixel2vuy, 16}, {kPixel16BE5551, 16}};

/**
 * The shifts of a format whose channels sit at the given bytes of a pixel in
 * memory (-1 for a channel that the format has not), so that the same name
 * means the same bytes on a host of either byte order.
 */
Graphics::PixelFormat inMemoryOrder(uint bytes, int red, int green, int blue, int alpha) {
#ifdef SCUMM_BIG_ENDIAN
	const int unit = -8;
	const int base = ((int)bytes - 1) * 8;
#else
	const int unit = 8;
	const int base = 0;
#endif
	const int redShift = red >= 0 ? base + unit * red : 0;
	const int greenShift = green >= 0 ? base + unit * green : 0;
	const int blueShift = blue >= 0 ? base + unit * blue : 0;
	const int alphaShift = alpha >= 0 ? base + unit * alpha : 0;
	return Graphics::PixelFormat(bytes, 8, 8, 8, alpha >= 0 ? 8 : 0, redShift, greenShift, blueShift, alphaShift);
}

bool hostIsBigEndian() {
#ifdef SCUMM_BIG_ENDIAN
	return true;
#else
	return false;
#endif
}

// The default colour tables of the Macintosh: the ones that 'clut' resources 1, 2, 4, 8 and the
// grey ones 33, 34, 36 and 40 hold.
const byte kMacColors16[16][3] = {
	{0xFF, 0xFF, 0xFF}, {0xFC, 0xF3, 0x05}, {0xFF, 0x64, 0x02}, {0xDD, 0x08, 0x06}, {0xF2, 0x08, 0x84}, {0x46, 0x00, 0xA5},
	{0x00, 0x00, 0xD4}, {0x02, 0xAB, 0xEA}, {0x1F, 0xB7, 0x14}, {0x00, 0x64, 0x11}, {0x56, 0x2C, 0x05}, {0x90, 0x71, 0x3A},
	{0xC0, 0xC0, 0xC0}, {0x80, 0x80, 0x80}, {0x40, 0x40, 0x40}, {0x00, 0x00, 0x00}
};

// The ramps after the cube of 215 colours of the table of 256: red, green, blue and grey in these
// levels.
const byte kRampLevels[10] = {0xEE, 0xDD, 0xBB, 0xAA, 0x88, 0x77, 0x55, 0x44, 0x22, 0x11};

void setColor(byte *rgb, uint index, byte red, byte green, byte blue) {
	rgb[index * 3] = red;
	rgb[index * 3 + 1] = green;
	rgb[index * 3 + 2] = blue;
}

bool defaultTable(int id, DescriptionPalette &palette) {
	memset(palette.rgb, 0, sizeof(palette.rgb));

	switch (id) {
	case 1:
	case 33:
		setColor(palette.rgb, 0, 0xFF, 0xFF, 0xFF);
		palette.colors = 2;
		return true;
	case 2: {
		const byte level[4] = {0xFF, 0xAC, 0x55, 0x00};
		for (uint i = 0; i < 4; i++)
			setColor(palette.rgb, i, level[i], level[i], level[i]);

		palette.colors = 4;
		return true;
	}
	case 34: {
		const byte level[4] = {0xFF, 0xAA, 0x55, 0x00};
		for (uint i = 0; i < 4; i++)
			setColor(palette.rgb, i, level[i], level[i], level[i]);

		palette.colors = 4;
		return true;
	}
	case 4:
		for (uint i = 0; i < 16; i++)
			setColor(palette.rgb, i, kMacColors16[i][0], kMacColors16[i][1], kMacColors16[i][2]);

		palette.colors = 16;
		return true;
	case 36:
		for (uint i = 0; i < 16; i++)
			setColor(palette.rgb, i, (byte)(0xFF - 0x11 * i), (byte)(0xFF - 0x11 * i), (byte)(0xFF - 0x11 * i));

		palette.colors = 16;
		return true;
	case 8:
		for (uint i = 0; i < 215; i++)
			setColor(palette.rgb, i, (byte)(0x33 * (5 - i / 36)), (byte)(0x33 * (5 - (i / 6) % 6)), (byte)(0x33 * (5 - i % 6)));

		for (uint i = 0; i < 10; i++) {
			const byte level = kRampLevels[i];
			setColor(palette.rgb, 215 + i, level, 0, 0);
			setColor(palette.rgb, 225 + i, 0, level, 0);
			setColor(palette.rgb, 235 + i, 0, 0, level);
			setColor(palette.rgb, 245 + i, level, level, level);
		}

		setColor(palette.rgb, 255, 0, 0, 0);
		palette.colors = 256;
		return true;
	case 40:
		for (uint i = 0; i < 256; i++)
			setColor(palette.rgb, i, (byte)(255 - i), (byte)(255 - i), (byte)(255 - i));

		palette.colors = 256;
		return true;
	default:
		return false;
	}
}

// The table that the description carries: an entry goes where its value says, or in order when the
// table is indexed.
void tableOfDescription(const ColorTable &table, DescriptionPalette &palette) {
	const bool indexed = (table.flags & 0x8000) != 0;

	memset(palette.rgb, 0, sizeof(palette.rgb));
	for (uint i = 0; i < table.entries.size(); i++) {
		const uint index = indexed ? i : table.entries[i].value;
		if (index <= 0xFF)
			setColor(palette.rgb, index, table.entries[i].red >> 8, table.entries[i].green >> 8, table.entries[i].blue >> 8);
	}

	palette.colors = MIN<uint>(table.entries.size(), 256);
}

bool isRegistered(const FormatDepth *table, uint count, OSType tag, uint &depth) {
	for (uint i = 0; i < count; i++) {
		if (table[i].tag == tag) {
			depth = table[i].depth;
			return true;
		}
	}

	return false;
}

} // End of anonymous namespace

bool pixelFormatOfTag(PixelFormatTag tag, Graphics::PixelFormat &format) {
	switch (tag) {
	case kPixel1Mono:
	case kPixel2Indexed:
	case kPixel4Indexed:
	case kPixel8Indexed:
	case kPixel1Gray:
	case kPixel2Gray:
	case kPixel4Gray:
	case kPixel8Gray:
		format = Graphics::PixelFormat::createFormatCLUT8();
		return true;
	case kPixel16BE555:
	case kPixel16LE555:
		// the words of a surface are in the order of the host: the other order has no format
		if ((tag == kPixel16BE555) != hostIsBigEndian())
			return false;

		format = Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
		return true;
	case kPixel16BE565:
	case kPixel16LE565:
		if ((tag == kPixel16BE565) != hostIsBigEndian())
			return false;

		format = Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0);
		return true;
	case kPixel16BE5551:
		if (!hostIsBigEndian())
			return false;

		format = Graphics::PixelFormat(2, 5, 5, 5, 1, 11, 6, 1, 0);
		return true;
	case kPixel24RGB:
		format = inMemoryOrder(3, 0, 1, 2, -1);
		return true;
	case kPixel24BGR:
		format = inMemoryOrder(3, 2, 1, 0, -1);
		return true;
	case kPixel32ARGB:
		format = inMemoryOrder(4, 1, 2, 3, 0);
		return true;
	case kPixel32BGRA:
		format = inMemoryOrder(4, 2, 1, 0, 3);
		return true;
	case kPixel32ABGR:
		format = inMemoryOrder(4, 3, 2, 1, 0);
		return true;
	case kPixel32RGBA:
		format = inMemoryOrder(4, 0, 1, 2, 3);
		return true;
	default:
		return false;
	}
}

OSType pixelFormatTagOf(const Graphics::PixelFormat &format, uint indexedBits) {
	if (format.bytesPerPixel == 1) {
		switch (indexedBits) {
		case 1:
		case 2:
		case 4:
			return indexedBits;
		default:
			return kPixel8Indexed;
		}
	}

	static const PixelFormatTag kDirectTags[] = {
		kPixel16LE555, kPixel16BE555, kPixel16LE565, kPixel16BE565, kPixel16BE5551, kPixel24RGB, kPixel24BGR, kPixel32ARGB, kPixel32BGRA, kPixel32ABGR,
		kPixel32RGBA
	};

	for (uint i = 0; i < ARRAYSIZE(kDirectTags); i++) {
		Graphics::PixelFormat candidate;
		if (pixelFormatOfTag(kDirectTags[i], candidate) && candidate == format)
			return kDirectTags[i];
	}

	return 0;
}

uint pixelFormatDepth(OSType tag, Version version) {
	uint depth = 0;
	if (isRegistered(kCommonFormats, ARRAYSIZE(kCommonFormats), tag, depth))
		return depth;

	// the tables of 3.0 and of 4.1.2 and 5.02 are the same but for three formats
	if (version < kVersion4_12) {
		if (isRegistered(kFirstTableOnly, ARRAYSIZE(kFirstTableOnly), tag, depth))
			return depth;
	} else if (isRegistered(kSecondTableOnly, ARRAYSIZE(kSecondTableOnly), tag, depth)) {
		return depth;
	}

	return 0;
}

void buildRgbFormatList(uint bitsPerPixel, OSType preferred, Common::Array<OSType> &list) {
	switch (bitsPerPixel) {
	case 8:
		list.push_back(preferred ? preferred : (OSType)kPixel8Indexed);
		break;
	case 16:
		if (preferred)
			list.push_back(preferred);

		if (preferred == 0) {
			list.push_back(kPixel16LE555);
			list.push_back(kPixel16LE565);
			list.push_back(kPixel16BE555);
		} else if (preferred == kPixel16BE555) {
			list.push_back(kPixel16LE555);
			list.push_back(kPixel16LE565);
		} else if (preferred == kPixel16LE555) {
			list.push_back(kPixel16LE565);
			list.push_back(kPixel16BE555);
		} else if (preferred == kPixel16LE565) {
			list.push_back(kPixel16LE555);
			list.push_back(kPixel16BE555);
		}
		break;
	case 24:
		if (preferred) {
			list.push_back(preferred);
			if (preferred == kPixel24RGB)
				list.push_back(kPixel24BGR);
			else if (preferred == kPixel24BGR)
				list.push_back(kPixel24RGB);
		} else {
			list.push_back(kPixel24RGB);
			list.push_back(kPixel24BGR);
		}
		break;
	case 32:
		if (preferred)
			list.push_back(preferred);

		switch (preferred) {
		case 0:
			list.push_back(kPixel32BGRA);
			list.push_back(kPixel32ARGB);
			list.push_back(kPixel32ABGR);
			list.push_back(kPixel32RGBA);
			break;
		case kPixel32ARGB:
			list.push_back(kPixel32BGRA);
			list.push_back(kPixel32ABGR);
			list.push_back(kPixel32RGBA);
			break;
		case kPixel32ABGR:
			list.push_back(kPixel32BGRA);
			list.push_back(kPixel32ARGB);
			list.push_back(kPixel32RGBA);
			break;
		case kPixel32BGRA:
			list.push_back(kPixel32ARGB);
			list.push_back(kPixel32ABGR);
			list.push_back(kPixel32RGBA);
			break;
		case kPixel32RGBA:
			list.push_back(kPixel32BGRA);
			list.push_back(kPixel32ARGB);
			list.push_back(kPixel32ABGR);
			break;
		default:
			break;
		}
		break;
	default:
		break;
	}
}

uint descriptionDataDepth(uint16 depth) {
	switch (depth) {
	case 1:
	case 2:
	case 4:
	case 8:
	case 16:
	case 24:
	case 32:
		return depth;
	case 33:
	case 34:
	case 36:
	case 40:
		return depth - 32u;
	default:
		return 0;
	}
}

bool descriptionPalette(const SampleDescription &description, DescriptionPalette &palette) {
	const uint16 depth = description.video.depth;
	const uint dataDepth = descriptionDataDepth(depth);
	if (dataDepth == 0 || dataDepth > 8)
		return false;

	// the grey depths name their table themselves; a colour depth looks at the id of the
	// description
	const int clutId = description.video.clutId;
	if (depth > 32)
		return defaultTable(depth, palette);

	if (clutId > 0 || clutId == -1)
		return defaultTable(clutId == -1 ? depth : clutId, palette);

	if (description.video.hasColorTable) {
		tableOfDescription(description.video.colorTable, palette);
		return true;
	}

	return false;
}

bool moviePalette(const MovieInfo &movie, DescriptionPalette &palette) {
	if (movie.hasColorTable && !movie.colorTable.entries.empty()) {
		tableOfDescription(movie.colorTable, palette);
		return true;
	}

	for (uint i = 0; i < movie.tracks.size(); i++) {
		const Common::Array<SampleDescription> &descriptions = movie.tracks[i].media.samples.descriptions;
		for (uint j = 0; j < descriptions.size(); j++) {
			if (descriptions[j].kind == kMediaVideo && descriptionPalette(descriptions[j], palette))
				return true;
		}
	}

	return false;
}

bool displayPalette(uint depth, DescriptionPalette &palette) {
	return (depth == 1 || depth == 2 || depth == 4 || depth == 8) && defaultTable((int)depth, palette);
}

bool layerPalette(const SampleDescription &description, OSType format, DescriptionPalette &palette) {
	// a table of its own, or one that it names, is the table of the data in whatever format the
	// codec writes it
	if (description.video.clutId != -1)
		return descriptionPalette(description, palette);

	// the default table of the format: the plain depth has the colour table of the depth, the grey
	// one the ramp
	return defaultTable((int)format, palette);
}

uint32 rgb555Truncated(byte red, byte green, byte blue) {
	return ((uint32)(red >> 3) << 10) | ((uint32)(green >> 3) << 5) | (uint32)(blue >> 3);
}

uint32 rgb555Rounded(byte red, byte green, byte blue) {
	const uint32 r = (MIN<uint32>(red, 251) + 4) >> 3;
	const uint32 g = (MIN<uint32>(green, 251) + 4) >> 3;
	const uint32 b = (MIN<uint32>(blue, 251) + 4) >> 3;
	return (r << 10) | (g << 5) | b;
}

uint32 rgb565From555(uint32 word) {
	return (word & 0x003F) | ((word & 0x7FE0) << 1);
}

bool pixelFormatConvertible(OSType tag, Version version) {
	Graphics::PixelFormat format;
	return pixelFormatDepth(tag, version) != 0 && pixelFormatOfTag((PixelFormatTag)tag, format);
}

void sortFormatsBySpeed(Common::Array<OSType> &formats, Version version) {
	// A format with a converter has the speed of the raw codec, the others the slowest: the order
	// of the codec is kept inside each class
	Common::Array<OSType> sorted;
	for (uint i = 0; i < formats.size(); i++) {
		if (pixelFormatConvertible(formats[i], version))
			sorted.push_back(formats[i]);
	}

	for (uint i = 0; i < formats.size(); i++) {
		if (!pixelFormatConvertible(formats[i], version))
			sorted.push_back(formats[i]);
	}

	formats = sorted;
}

void collectFormats(const CodecWants &wants, Common::Array<OSType> &formats) {
	formats = wants.pixelFormats;
	if (wants.wantedPixelSize)
		formats.push_back(wants.wantedPixelSize);
}

int findFormat(const Common::Array<OSType> &formats, OSType destination) {
	for (uint i = 0; i < formats.size(); i++) {
		const OSType listed = formats[i];
		if (listed == destination)
			return (int)i;

		// a plain depth stands for the grey ramp of the same depth: 40 lists the data of 8
		if ((listed & 0xFF000000u) == 0 && (destination & 0xFF000000u) == 0 && listed == destination + 32)
			return (int)i;
	}

	return -1;
}

} // End of namespace QuickTimeModern
