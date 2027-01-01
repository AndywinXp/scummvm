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

#include "video/quicktime/legacy/picture.h"

#include "common/endian.h"
#include "common/util.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/common/pixel/converter.h"
#include "video/quicktime/component/negotiation.h"
#include "video/quicktime/legacy/errors.h"
#include "video/quicktime/legacy/picture_decode.h"
#include "video/quicktime/legacy/picture_source.h"
#include "video/quicktime/legacy/video_description.h"

namespace QuickTimeLegacy {

namespace {

const OSType kCodecJpeg = MKTAG('j', 'p', 'e', 'g');
const OSType kCodecCinepak = MKTAG('c', 'v', 'i', 'd');
const uint kDibHeaderBytes = 40;

// The system palette that QuickTime gives a picture of more than 256 colors or of one color: the
// 256 colors of the color cube and the ramps of its own.
const byte kDefaultPalette[256 * 3] = {
	0xFF, 0xFF, 0xFF, 0xCC, 0xFF, 0xFF, 0x99, 0xFF, 0xFF, 0x66, 0xFF, 0xFF,
	0x33, 0xFF, 0xFF, 0x00, 0xFF, 0xFF, 0xFF, 0xCC, 0xFF, 0xCC, 0xCC, 0xFF,
	0x66, 0xCC, 0xFF, 0x33, 0xCC, 0xFF, 0x00, 0xCC, 0xFF, 0xFF, 0x99, 0xFF,
	0xCC, 0x99, 0xFF, 0x99, 0x99, 0xFF, 0x66, 0x99, 0xFF, 0x33, 0x99, 0xFF,
	0x00, 0x99, 0xFF, 0xFF, 0x66, 0xFF, 0xCC, 0x66, 0xFF, 0x99, 0x66, 0xFF,
	0x66, 0x66, 0xFF, 0x33, 0x66, 0xFF, 0x00, 0x66, 0xFF, 0xFF, 0x33, 0xFF,
	0xCC, 0x33, 0xFF, 0x99, 0x33, 0xFF, 0x66, 0x33, 0xFF, 0x33, 0x33, 0xFF,
	0x00, 0x33, 0xFF, 0xFF, 0x00, 0xFF, 0xCC, 0x00, 0xFF, 0x99, 0x00, 0xFF,
	0x66, 0x00, 0xFF, 0x33, 0x00, 0xFF, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xCC,
	0xCC, 0xFF, 0xCC, 0x99, 0xFF, 0xCC, 0x66, 0xFF, 0xCC, 0x33, 0xFF, 0xCC,
	0x00, 0xFF, 0xCC, 0xFF, 0xCC, 0xCC, 0x99, 0xCC, 0xCC, 0x66, 0xCC, 0xCC,
	0x33, 0xCC, 0xCC, 0xFF, 0x99, 0xCC, 0xCC, 0x99, 0xCC, 0x99, 0x99, 0xCC,
	0x66, 0x99, 0xCC, 0x33, 0x99, 0xCC, 0x00, 0x99, 0xCC, 0xFF, 0x66, 0xCC,
	0xCC, 0x66, 0xCC, 0x99, 0x66, 0xCC, 0x66, 0x66, 0xCC, 0x33, 0x66, 0xCC,
	0x00, 0x66, 0xCC, 0xFF, 0x33, 0xCC, 0xCC, 0x33, 0xCC, 0x99, 0x33, 0xCC,
	0x66, 0x33, 0xCC, 0x33, 0x33, 0xCC, 0x00, 0x33, 0xCC, 0xFF, 0x00, 0xCC,
	0x99, 0x00, 0xCC, 0x66, 0x00, 0xCC, 0x33, 0x00, 0xCC, 0x00, 0x00, 0xCC,
	0xFF, 0xFF, 0x99, 0xCC, 0xFF, 0x99, 0x99, 0xFF, 0x99, 0x66, 0xFF, 0x99,
	0x33, 0xFF, 0x99, 0x00, 0xFF, 0x99, 0xFF, 0xCC, 0x99, 0xCC, 0xCC, 0x99,
	0x99, 0xCC, 0x99, 0x66, 0xCC, 0x99, 0x33, 0xCC, 0x99, 0x00, 0xCC, 0x99,
	0xFF, 0x99, 0x99, 0xCC, 0x99, 0x99, 0x99, 0x99, 0x99, 0x66, 0x99, 0x99,
	0x33, 0x99, 0x99, 0x00, 0x99, 0x99, 0xFF, 0x66, 0x99, 0xCC, 0x66, 0x99,
	0x99, 0x66, 0x99, 0x66, 0x66, 0x99, 0x33, 0x66, 0x99, 0x00, 0x66, 0x99,
	0xFF, 0x33, 0x99, 0xCC, 0x33, 0x99, 0x99, 0x33, 0x99, 0x66, 0x33, 0x99,
	0x33, 0x33, 0x99, 0x00, 0x33, 0x99, 0xFF, 0x00, 0x99, 0xCC, 0x00, 0x99,
	0x99, 0x00, 0x99, 0x66, 0x00, 0x99, 0x33, 0x00, 0x99, 0x00, 0x00, 0x99,
	0xFF, 0xFF, 0x66, 0xCC, 0xFF, 0x66, 0x99, 0xFF, 0x66, 0x66, 0xFF, 0x66,
	0x33, 0xFF, 0x66, 0x00, 0xFF, 0x66, 0xFF, 0xCC, 0x66, 0xCC, 0xCC, 0x66,
	0x99, 0xCC, 0x66, 0x66, 0xCC, 0x66, 0x33, 0xCC, 0x66, 0x00, 0xCC, 0x66,
	0xFF, 0x99, 0x66, 0xCC, 0x99, 0x66, 0x99, 0x99, 0x66, 0x66, 0x99, 0x66,
	0x33, 0x99, 0x66, 0x00, 0x99, 0x66, 0xFF, 0x66, 0x66, 0xCC, 0x66, 0x66,
	0x99, 0x66, 0x66, 0x66, 0x66, 0x66, 0x33, 0x66, 0x66, 0x00, 0x66, 0x66,
	0xFF, 0x33, 0x66, 0xCC, 0x33, 0x66, 0x99, 0x33, 0x66, 0x66, 0x33, 0x66,
	0x33, 0x33, 0x66, 0x00, 0x33, 0x66, 0xFF, 0x00, 0x66, 0xCC, 0x00, 0x66,
	0x99, 0x00, 0x66, 0x66, 0x00, 0x66, 0x33, 0x00, 0x66, 0x00, 0x00, 0x66,
	0xFF, 0xFF, 0x33, 0xCC, 0xFF, 0x33, 0x99, 0xFF, 0x33, 0x66, 0xFF, 0x33,
	0x33, 0xFF, 0x33, 0x00, 0xFF, 0x33, 0xFF, 0xCC, 0x33, 0xCC, 0xCC, 0x33,
	0x99, 0xCC, 0x33, 0x66, 0xCC, 0x33, 0x33, 0xCC, 0x33, 0x00, 0xCC, 0x33,
	0xFF, 0x99, 0x33, 0xCC, 0x99, 0x33, 0x99, 0x99, 0x33, 0x33, 0x99, 0x33,
	0x00, 0x99, 0x33, 0xFF, 0x66, 0x33, 0xCC, 0x66, 0x33, 0x99, 0x66, 0x33,
	0x66, 0x66, 0x33, 0x33, 0x66, 0x33, 0x00, 0x66, 0x33, 0xFF, 0x33, 0x33,
	0xCC, 0x33, 0x33, 0x99, 0x33, 0x33, 0x66, 0x33, 0x33, 0x33, 0x33, 0x33,
	0x00, 0x33, 0x33, 0xFF, 0x00, 0x33, 0xCC, 0x00, 0x33, 0x99, 0x00, 0x33,
	0x66, 0x00, 0x33, 0x33, 0x00, 0x33, 0x00, 0x00, 0x33, 0xFF, 0xFF, 0x00,
	0xCC, 0xFF, 0x00, 0x99, 0xFF, 0x00, 0x66, 0xFF, 0x00, 0x33, 0xFF, 0x00,
	0x00, 0xFF, 0x00, 0xFF, 0xCC, 0x00, 0x99, 0xCC, 0x00, 0x66, 0xCC, 0x00,
	0x33, 0xCC, 0x00, 0x00, 0xCC, 0x00, 0xFF, 0x99, 0x00, 0xCC, 0x99, 0x00,
	0x99, 0x99, 0x00, 0x66, 0x99, 0x00, 0x33, 0x99, 0x00, 0x00, 0x99, 0x00,
	0xFF, 0x66, 0x00, 0xCC, 0x66, 0x00, 0x99, 0x66, 0x00, 0x66, 0x66, 0x00,
	0x33, 0x66, 0x00, 0x00, 0x66, 0x00, 0xFF, 0x33, 0x00, 0xCC, 0x33, 0x00,
	0x99, 0x33, 0x00, 0x66, 0x33, 0x00, 0x33, 0x33, 0x00, 0x00, 0x33, 0x00,
	0xFF, 0x00, 0x00, 0xCC, 0x00, 0x00, 0x99, 0x00, 0x00, 0x66, 0x00, 0x00,
	0x33, 0x00, 0x00, 0x00, 0x00, 0xEE, 0x00, 0x00, 0xDD, 0x00, 0x00, 0xAA,
	0x00, 0x00, 0x88, 0x00, 0x00, 0x77, 0x00, 0x00, 0x55, 0x00, 0x00, 0x44,
	0x00, 0x00, 0x22, 0x00, 0x00, 0x11, 0x00, 0xEE, 0x00, 0x00, 0xDD, 0x00,
	0x00, 0xAA, 0x00, 0x00, 0x88, 0x00, 0x00, 0x77, 0x00, 0x00, 0x55, 0x00,
	0x00, 0x44, 0x00, 0x00, 0x22, 0x00, 0x00, 0x11, 0x00, 0xEE, 0x00, 0x00,
	0xDD, 0x00, 0x00, 0xAA, 0x00, 0x00, 0x88, 0x00, 0x00, 0x77, 0x00, 0x00,
	0x55, 0x00, 0x00, 0x44, 0x00, 0x00, 0x22, 0x00, 0x00, 0x11, 0x00, 0x00,
	0xEE, 0xEE, 0xEE, 0xDD, 0xDD, 0xDD, 0x77, 0x77, 0x77, 0x55, 0x55, 0x55,
	0x44, 0x44, 0x44, 0x22, 0x22, 0x22, 0x11, 0x11, 0x11, 0x00, 0x00, 0x00,
	0xBB, 0x00, 0x00, 0x00, 0x00, 0xBB, 0xBB, 0xBB, 0xBB, 0x00, 0xBB, 0x00,
	0xCC, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xAA, 0xAA, 0xAA, 0xCC, 0xCC, 0x00,
	0x00, 0xCC, 0xCC, 0x99, 0xCC, 0xFF, 0x88, 0x88, 0x88, 0x66, 0x99, 0x33
};

// A picture of the original needs one DIB for all the images that are stacked in its frame: the DIB
// of the releases 2.01 and 2.12 is the size of the first image, the one of 1.1 the size of the
// frame.
struct DibLayout {
	int32 width;
	int32 height;
	uint16 bitCount;
	uint32 colors;
	uint32 rowBytes;
};

// The color table of an image as 256 entries of blue, green, red and zero.
typedef byte Lookup[256 * 4];

void putLe32(Common::Array<byte> &bytes, uint offset, uint32 value) {
	WRITE_LE_UINT32(bytes.data() + offset, value);
}

void putLe16(Common::Array<byte> &bytes, uint offset, uint16 value) {
	WRITE_LE_UINT16(bytes.data() + offset, value);
}

// The Macintosh color table of an image as its entries for a DIB: an entry goes where its value
// says, or in order for a table whose flags say it is indexed.
void expandColorTable(const QuickTime::ColorTable &table, bool sequential, Lookup lookup) {
	memset(lookup, 0, sizeof(Lookup));
	for (uint i = 0; i < table.entries.size() && i < 0x10000; i++) {
		const uint index = sequential ? i : table.entries[i].value;
		if (index <= 0xFF) {
			lookup[4 * index] = (byte)(table.entries[i].blue >> 8);
			lookup[4 * index + 1] = (byte)(table.entries[i].green >> 8);
			lookup[4 * index + 2] = (byte)(table.entries[i].red >> 8);
		}
	}
}

// The colors of the color table that the standard resources give a clut id (1, 2, 4, 8 and the grey
// levels 34, 36 and 40), found through the description of a video track that holds them.
bool defaultClut(PictureHost &host, int clutId, Lookup lookup, uint &count) {
	QuickTime::SampleDescription entry;
	entry.kind = QuickTime::kMediaVideo;
	entry.video.depth = clutId > 32 ? (uint16)clutId : 2;
	entry.video.clutId = clutId > 32 ? 0 : (int16)clutId;
	VideoDescription description(host.components(), entry, nullptr);
	if (!description.isValid() || !description.palette())
		return false;

	memset(lookup, 0, sizeof(Lookup));
	count = MIN<uint>(description.paletteSize(), 256);
	for (uint i = 0; i < description.paletteSize() && i < 256; i++) {
		lookup[4 * i] = description.palette()[3 * i + 2];
		lookup[4 * i + 1] = description.palette()[3 * i + 1];
		lookup[4 * i + 2] = description.palette()[3 * i];
	}

	return true;
}

// The color table of a node for a DIB: the standard table that its description names, or the one it
// carries.
bool buildLookup(PictureHost &host, const PictureNode &node, Lookup lookup) {
	const bool sequential = (node.colorTable.flags & 0x8000) == 0x8000;
	bool valid = true;
	int clutId = 0;

	switch (node.depth) {
	case 2:
	case 4:
	case 8:
		clutId = node.clutId;
		break;
	case 34:
	case 36:
	case 40:
		clutId = node.depth;
		break;
	default:
		valid = false;
		break;
	}

	if (clutId > 0) {
		uint count;
		if (!defaultClut(host, clutId, lookup, count))
			return false;

		return valid;
	}

	if (!valid)
		return false;

	expandColorTable(node.colorTable, sequential, lookup);
	return true;
}

/**
 * The decoded image of a node: the node is decompressed whole, to the layout that its decompressor
 * wants (raw output).
 */
struct DecodedImage {
	Common::SharedPtr<RawNodeDecoder> decoder;
	uint16 wantedDepth;
	uint16 width;
	uint16 height;

	DecodedImage() : wantedDepth(0), width(0), height(0) {}
	Graphics::ManagedSurface &surface() { return decoder->surface(); }
};

// Ask for the decompressor of a node and decode the node to its own layout, without the display
// being asked anything. 1.1 and 2.01 record the error 'invalid track' (the number of 1.1) when the
// decompressor cannot be configured.
int32 decodeNode(PictureHost &host, PictureNode &node, DecodedImage &image, bool decode) {
	if ((node.codec == kCodecJpeg || node.codec == kCodecCinepak) && node.depth == 32)
		node.depth = 24;

	image.decoder.reset(new RawNodeDecoder(host));
	int32 error = image.decoder->open(node);
	if (error != 0)
		return error;

	image.wantedDepth = image.decoder->wantedDepth();
	image.width = node.width;
	image.height = node.height;
	if (!decode)
		return 0;

	return image.decoder->decode(node.data.empty() ? nullptr : node.data.data(), node.dataSize, 1);
}

// A pixel of a decoded direct image as blue, green and red.
void bgrOf(const Graphics::Surface &surface, int x, int y, byte *out) {
	const byte *p = static_cast<const byte *>(surface.getBasePtr(x, y));
	uint32 pixel;
	switch (surface.format.bytesPerPixel) {
	case 2:
		pixel = READ_UINT16(p);
		break;
	case 3:
		pixel = READ_UINT24(p);
		break;
	default:
		pixel = READ_UINT32(p);
		break;
	}

	byte red, green, blue;
	surface.format.colorToRGB(pixel, red, green, blue);
	out[0] = blue;
	out[1] = green;
	out[2] = red;
}

uint32 rowBytesOf(uint32 bits, int32 width) {
	return 4 * (((uint32)width * bits + 31) / 32);
}

// The image of a node, stretched to the size of the DIB when it has another size.
class SizedImage {
public:
	SizedImage(QuickTime::FrameConverter &converter, DecodedImage &decoded, int width, int height) {
		const Graphics::Surface whole = decoded.surface().getSubArea(Common::Rect(decoded.width, decoded.height));
		if (decoded.width == width && decoded.height == height) {
			_view = whole;
			return;
		}

		_stretched.create(width, height, whole.format);
		converter.stretch(whole, Common::Rect(decoded.width, decoded.height), *_stretched.surfacePtr(), Common::Rect(width, height));
		_view = _stretched.getSubArea(Common::Rect(width, height));
	}

	const Graphics::Surface &surface() const { return _view; }

private:
	Graphics::ManagedSurface _stretched;
	Graphics::Surface _view;
};

// Write the rows of a direct image as the rows of a 24 bit DIB, which run from the bottom up.
//
// The conversion of 16 bit pixels stores every pixel with a store of four bytes, so the byte after
// the last pixel of a row is a fourth byte that is made of the pixels before it; for the first
// pixel it comes from the offset of the last row of the source.
void writeDirectRows(const Graphics::Surface &image, int width, int height, byte *out, uint32 stride, bool sixteenBit) {
	const uint32 sourceStride = ((uint32)width * 2 + 3) & ~3u;
	uint32 accumulator = (uint32)(height - 1) * sourceStride >> 16;
	for (int r = 0; r < height; r++) {
		const int y = height - 1 - r;
		byte *row = out + (uint32)r * stride;
		for (int x = 0; x < width; x++) {
			bgrOf(image, x, y, row + 3 * x);
			if (sixteenBit) {
				const uint32 fourth = (accumulator >> 5) & 0xFF;
				if (row + 3 * x + 3 < out + (uint32)height * stride)
					row[3 * x + 3] = (byte)fourth;

				accumulator = (fourth << 8) | row[3 * x + 2];
			}
		}
	}
}

// Write the rows of an indexed image (one byte per pixel) as DIB rows of @p bits bits, from the
// bottom up. An image of 2 bits goes to 4 bit rows.
void writeIndexedRows(const Graphics::Surface &image, int width, int height, uint bits, byte *out, uint32 stride) {
	for (int y = 0; y < height; y++) {
		byte *row = out + (uint32)(height - 1 - y) * stride;
		const byte *source = static_cast<const byte *>(image.getBasePtr(0, y));
		for (int x = 0; x < width; x++) {
			switch (bits) {
			case 8:
				row[x] = source[x];
				break;
			case 4:
				row[x / 2] |= (x & 1) ? (source[x] & 0x0F) : (byte)(source[x] << 4);
				break;
			default:
				row[x / 8] |= (byte)((source[x] & 1) << (7 - x % 8));
				break;
			}
		}
	}
}

void writeHeader(Common::Array<byte> &dib, int32 width, int32 height, uint16 bitCount, uint32 sizeImage, uint32 colors) {
	putLe32(dib, 0, kDibHeaderBytes);
	putLe32(dib, 4, (uint32)width);
	putLe32(dib, 8, (uint32)height);
	putLe16(dib, 12, 1);
	putLe16(dib, 14, bitCount);
	putLe32(dib, 16, 0);
	putLe32(dib, 20, sizeImage);
	putLe32(dib, 24, 0);
	putLe32(dib, 28, 0);
	putLe32(dib, 32, colors);
	putLe32(dib, 36, 0);
}

// The 16 bit releases compute a row of the DIB in words: the bits of a row and 31 added, bits 3 and
// 4 of the low byte cleared, and shifted by 3.
uint32 rowBytes16(uint32 width, uint32 depth) {
	return (uint16)((uint16)((uint16)(width * depth) + 31) & 0xFFE7u) >> 3;
}

/**
 * Builds the DIB of a picture for the release.
 *
 * 2.01 and 2.12 make one DIB for every image, the size of its rectangle (several images are put
 * together in the picture frame afterwards); 1.1 makes one DIB of the picture frame and puts every
 * image that continues the one before into it.
 */
class DibMaker {
public:
	DibMaker(PictureHost &host)
		: _host(host), _version(host.version()), _display(QuickTime::DisplayModel::forDepth(32)), _converter(_display, host.version()) {}

	int32 convertNode(PictureNode node, Common::Array<byte> &dib);
	int32 convertChain(Common::Array<PictureNode> &nodes, Common::Array<byte> &dib);
	int32 composite(Common::Array<PictureNode> &nodes, Common::Array<byte> &dib);

private:
	uint16 countMatching(const Common::Array<PictureNode> &nodes) const;
	int32 buildIndexed2(PictureNode &node, uint16 depth, const Lookup lookup, Common::Array<byte> &dib);
	int32 buildDirect2(PictureNode &node, uint16 depth, Common::Array<byte> &dib);
	int32 buildIndexed1(Common::Array<PictureNode> &nodes, uint16 count, const Lookup lookup, Common::Array<byte> &dib);
	int32 buildDirect1(Common::Array<PictureNode> &nodes, uint16 count, Common::Array<byte> &dib);

	PictureHost &_host;
	Version _version;
	QuickTime::DisplayModel _display;
	QuickTime::FrameConverter _converter;
};

// The number of images from the first that are one over the other with the same left and right
// edges (and, in 1.1, the same depth); 0 when one does not continue the one before.
uint16 DibMaker::countMatching(const Common::Array<PictureNode> &nodes) const {
	if (nodes.empty())
		return 0;

	uint16 count = 1;
	PictureRect previous = nodes[0].sourceRect;
	for (uint i = 1; i < nodes.size(); i++) {
		if (_version < QuickTime::kVersion2_01 && nodes[i].depth != nodes[0].depth)
			return 0;

		const PictureRect &rect = nodes[i].sourceRect;
		if (rect.right != previous.right || rect.left != previous.left || rect.top != previous.bottom)
			return 0;

		count++;
		previous = rect;
	}

	return count;
}

// 2.01 and 2.12: an indexed image of one node.
int32 DibMaker::buildIndexed2(PictureNode &node, uint16 depth, const Lookup lookup, Common::Array<byte> &dib) {
	const int32 width = (uint16)(node.sourceRect.right - node.sourceRect.left);
	const int32 height = (uint16)(node.sourceRect.bottom - node.sourceRect.top);
	const uint16 imageDepth = depth <= 32 ? depth : (uint16)(depth - 32);
	uint16 bits = imageDepth;

	if (imageDepth > 8)
		return kInternalQuickTimeError;

	const uint32 colors = 1u << imageDepth;
	if (bits == 2)
		bits = 4;

	uint32 sizeImage;
	uint32 stride;
	if (_version == QuickTime::kVersion2_01) {
		stride = rowBytes16(width, bits);
		sizeImage = (uint32)height * stride;
	} else {
		stride = rowBytesOf(bits, width);
		sizeImage = stride * height;
	}

	DecodedImage decoded;
	const int32 error = decodeNode(_host, node, decoded, true);
	if (error != 0) {
		_host.setError(error);
		return error;
	}

	SizedImage sized(_converter, decoded, width, height);
	dib.clear();
	dib.resize(kDibHeaderBytes + 4 * colors + stride * height);
	writeHeader(dib, width, height, bits, sizeImage, colors);
	memcpy(dib.data() + kDibHeaderBytes, lookup, 4 * colors);
	writeIndexedRows(sized.surface(), width, height, bits, dib.data() + kDibHeaderBytes + 4 * colors, stride);
	return 0;
}

// 2.01 and 2.12: a direct color image of one node, as a 24 bit DIB.
int32 DibMaker::buildDirect2(PictureNode &node, uint16 depth, Common::Array<byte> &dib) {
	if (depth < 16 || depth > 32)
		return kInternalQuickTimeError;

	const int32 width = node.sourceRect.right - node.sourceRect.left;
	const int32 height = node.sourceRect.bottom - node.sourceRect.top;
	if (width <= 0 || height <= 0 || width > 32000 || height > 32000)
		return kInternalQuickTimeError;

	DecodedImage decoded;
	const int32 error = decodeNode(_host, node, decoded, true);
	if (error != 0) {
		_host.setError(error);
		return error;
	}

	SizedImage sized(_converter, decoded, width, height);
	const uint32 stride = rowBytesOf(24, width);
	dib.clear();
	dib.resize(kDibHeaderBytes + stride * height);
	writeHeader(dib, width, height, 24, stride * height, 0);
	writeDirectRows(sized.surface(), width, height, dib.data() + kDibHeaderBytes, stride, decoded.wantedDepth == 16);
	return 0;
}

// The DIB of one image of 2.01 and 2.12. 2.12 asks the decompressor which pixel size it writes and
// builds with that; 2.01 builds with the depth of the description.
int32 DibMaker::convertNode(PictureNode node, Common::Array<byte> &dib) {
	const bool is201 = _version == QuickTime::kVersion2_01;
	uint16 depth = node.depth;

	if (!is201) {
		DecodedImage negotiated;
		PictureNode probe = node;
		if (decodeNode(_host, probe, negotiated, false) == 0)
			depth = negotiated.wantedDepth;

		if ((node.codec == kCodecJpeg || node.codec == kCodecCinepak) && node.depth == 32)
			node.depth = 24;
	}

	switch (depth) {
	case 1:
	case 2:
	case 4:
	case 8:
	case 34:
	case 36:
	case 40: {
		Lookup lookup;
		if (depth == 1) {
			memset(lookup, 0, sizeof(lookup));
			memset(lookup, 0xFF, 3);
		} else if (!buildLookup(_host, node, lookup)) {
			_host.setError(kInternalQuickTimeError);
			return kInternalQuickTimeError;
		}

		return buildIndexed2(node, depth, lookup, dib);
	}
	case 16:
	case 24:
	case 32:
		return buildDirect2(node, depth, dib);
	default:
		return 0;
	}
}

// 1.1: the DIB is the size of the picture frame and the images that continue each other are put in
// it.
int32 DibMaker::buildIndexed1(Common::Array<PictureNode> &nodes, uint16 count, const Lookup lookup, Common::Array<byte> &dib) {
	const PictureNode &first = nodes[0];
	const int32 width = (uint16)(first.pictureFrame.right - first.pictureFrame.left);
	const int32 height = (uint16)(first.pictureFrame.bottom - first.pictureFrame.top);
	uint16 depth = first.depth > 32 ? (uint16)(first.depth - 32) : first.depth;
	uint16 bits = depth;

	if (depth == 0 || depth > 8)
		return kInternalQuickTimeError;

	const uint32 colors = 1u << depth;
	if (bits == 2)
		bits = 4;

	const uint32 stride = rowBytes16(width, bits);
	dib.clear();
	dib.resize(kDibHeaderBytes + 4 * colors + stride * height);
	for (uint16 i = 0; i < count; i++) {
		PictureNode node = nodes[i];
		DecodedImage decoded;
		const int32 error = decodeNode(_host, node, decoded, true);
		if (error != 0) {
			_host.setError(error);
			return error;
		}

		const int32 rows = (uint16)(node.sourceRect.bottom - node.sourceRect.top);
		const int32 below = (int16)(first.pictureFrame.bottom - node.sourceRect.bottom);
		const Graphics::Surface whole = decoded.surface().getSubArea(Common::Rect(decoded.width, decoded.height));
		Common::Array<byte> part;
		part.resize(stride * MAX(rows, 1));
		writeIndexedRows(whole, MIN<int32>(width, decoded.width), MIN<int32>(rows, decoded.height), bits, part.data(), stride);
		// The rows of the image go to the bottom of the DIB under the ones that follow it.
		const uint32 offset = kDibHeaderBytes + 4 * colors + (uint32)below * stride;
		const uint32 bytes = MIN<uint32>(stride * rows, dib.size() - offset);
		if (offset < dib.size())
			memcpy(dib.data() + offset, part.data(), bytes);
	}

	writeHeader(dib, width, height, bits, (uint32)height * stride, colors);
	memcpy(dib.data() + kDibHeaderBytes, lookup, 4 * colors);
	return 0;
}

int32 DibMaker::buildDirect1(Common::Array<PictureNode> &nodes, uint16 count, Common::Array<byte> &dib) {
	const PictureNode &first = nodes[0];
	const int32 width = first.pictureFrame.right - first.pictureFrame.left;
	const int32 height = first.pictureFrame.bottom - first.pictureFrame.top;
	if (width <= 0 || height <= 0 || width > 32000 || height > 32000)
		return kInternalQuickTimeError;

	const uint32 stride = rowBytesOf(24, width);
	dib.clear();
	dib.resize(kDibHeaderBytes + stride * height);
	writeHeader(dib, width, height, 24, stride * height, 0);
	for (uint16 i = 0; i < count; i++) {
		PictureNode node = nodes[i];
		DecodedImage decoded;
		const int32 error = decodeNode(_host, node, decoded, true);
		if (error != 0) {
			_host.setError(error);
			return error;
		}

		const int32 rows = MIN<int32>((uint16)(node.sourceRect.bottom - node.sourceRect.top), decoded.height);
		const Graphics::Surface whole = decoded.surface().getSubArea(Common::Rect(decoded.width, decoded.height));

		// The rows are made as wide as the image is, whatever the width of the DIB.
		const uint32 imageStride = rowBytesOf(24, decoded.width);
		Common::Array<byte> part;
		part.resize(imageStride * MAX(rows, 1));
		writeDirectRows(whole, decoded.width, rows, part.data(), imageStride, decoded.wantedDepth == 16);

		// The image of the node i goes (count - i - 1) rows from the top of the DIB.
		const uint32 offset = kDibHeaderBytes + (uint32)(count - i - 1) * stride;
		if (offset < dib.size())
			memcpy(dib.data() + offset, part.data(), MIN<uint32>(imageStride * rows, dib.size() - offset));
	}

	return 0;
}

// 1.1: one DIB for the images that are stacked in the frame.
int32 DibMaker::convertChain(Common::Array<PictureNode> &nodes, Common::Array<byte> &dib) {
	const uint16 count = countMatching(nodes);
	if (count == 0) {
		const int32 error = pictureErrorCode(_version, kPictureInvalidPictureHandle);
		_host.setError(error);
		return error;
	}

	const PictureNode &first = nodes[0];
	switch (first.depth) {
	case 1:
	case 2:
	case 4:
	case 8:
	case 34:
	case 36:
	case 40: {
		Lookup lookup;
		if (first.depth == 1) {
			memset(lookup, 0, sizeof(lookup));
			memset(lookup, 0xFF, 3);
		} else if (!buildLookup(_host, first, lookup)) {
			_host.setError(kInternalQuickTimeError);
			return kInternalQuickTimeError;
		}

		return buildIndexed1(nodes, count, lookup, dib);
	}
	case 16:
	case 24:
	case 32:
		return buildDirect1(nodes, count, dib);
	default:
		return 0;
	}
}

// Several images of 2.01 and 2.12 are put together in a DIB of the picture frame, which is white
// where no image is. Every image has the DIB of its own first; those that are not of the depth of
// the result are converted to it. Only the 24 and 8 bit stacks are made.
int32 DibMaker::composite(Common::Array<PictureNode> &nodes, Common::Array<byte> &dib) {
	uint16 depth = nodes[0].depth;
	for (uint i = 1; i < nodes.size(); i++)
		depth = MAX(depth, nodes[i].depth);

	if (depth == 16 || depth == 32)
		depth = 24;

	if (depth != 24 && depth != 8) {
		_host.setError(kFeatureUnsupported);
		return kFeatureUnsupported;
	}

	Common::Array<Common::Array<byte> > dibs;
	dibs.resize(nodes.size());
	for (uint i = 0; i < nodes.size(); i++) {
		const int32 error = convertNode(nodes[i], dibs[i]);
		if (error != 0)
			return error;

		if (dibs[i].empty())
			return 0;
	}

	const PictureRect &frame = nodes[0].pictureFrame;
	const int32 width = frame.right - frame.left;
	const int32 height = frame.bottom - frame.top;
	if (width <= 0 || height <= 0 || width > 32000 || height > 32000)
		return kInternalQuickTimeError;

	const uint32 colors = depth == 8 ? 256 : 0;
	const uint32 stride = rowBytesOf(depth, width);
	dib.clear();
	dib.resize(kDibHeaderBytes + 4 * colors + stride * height);
	writeHeader(dib, width, height, depth, 0, 0);

	// 24 bit rows start white; 8 bit rows start as index 0
	if (depth == 24)
		memset(dib.data() + kDibHeaderBytes, 0xFF, stride * height);

	for (uint i = 0; i < nodes.size(); i++) {
		Common::Array<byte> &source = dibs[i];
		const uint16 sourceBits = READ_LE_UINT16(source.data() + 14);
		const int32 sourceWidth = (int32)READ_LE_UINT32(source.data() + 4);
		const int32 sourceHeight = (int32)READ_LE_UINT32(source.data() + 8);
		const uint32 sourceColors = sourceBits == 8 ? 256 : sourceBits == 4 ? 16 : sourceBits == 1 ? 2 : 0;
		const uint32 sourceStride = rowBytesOf(sourceBits, sourceWidth);
		const byte *sourceRows = source.data() + kDibHeaderBytes + 4 * sourceColors;
		const int32 x = nodes[i].sourceRect.left - frame.left;
		const int32 y = nodes[i].sourceRect.top - frame.top;

		for (int32 row = 0; row < sourceHeight; row++) {
			const int32 destinationRow = height - sourceHeight - y + row;
			if (destinationRow < 0 || destinationRow >= height)
				continue;

			byte *out = dib.data() + kDibHeaderBytes + 4 * colors + (uint32)destinationRow * stride;
			const byte *in = sourceRows + (uint32)row * sourceStride;
			for (int32 column = 0; column < sourceWidth; column++) {
				const int32 target = x + column;
				if (target < 0 || target >= width)
					continue;

				if (depth == 24 && sourceBits == 24) {
					memcpy(out + 3 * target, in + 3 * column, 3);
				} else if (depth == 24 && sourceBits == 8) {
					memcpy(out + 3 * target, source.data() + kDibHeaderBytes + 4 * in[column], 3);
				} else if (depth == 8 && sourceBits == 8) {
					out[target] = in[column];
				}
			}
		}
	}

	return 0;
}

} // End of anonymous namespace

int32 Picture::toDib(Common::Array<byte> &dib) const {
	Common::Array<PictureNode> nodes;
	DibMaker maker(_host);
	int32 error = buildNodes(nodes);

	dib.clear();
	if (error == 0) {
		if (_host.version() >= QuickTime::kVersion2_01)
			error = nodes.size() == 1 ? maker.convertNode(nodes[0], dib) : maker.composite(nodes, dib);
		else
			error = maker.convertChain(nodes, dib);
	}

	_host.setError(error);
	return error;
}

int32 Picture::palette(byte *rgb, uint &count) const {
	const PictureNode &node = _first;
	const Version version = _host.version();
	Lookup lookup;
	const QuickTime::ColorTable *table = nullptr;
	uint fetchedCount = 0;
	bool fetched = false;
	bool sequential = (node.colorTable.flags & 0x8000) != 0;

	memset(rgb, 0, 768);
	if (version >= QuickTime::kVersion2_12 && node.hasMovieColorTable) {
		table = &node.movieColorTable;
		sequential = (table->flags & 0x8000) != 0;
	} else {
		bool valid = true;
		int clutId = 0;
		switch (node.depth) {
		case 16:
		case 24:
		case 32:
		case 1:
			memcpy(rgb, kDefaultPalette, 768);
			count = 256;
			_host.setError(0);
			return 0;
		case 2:
		case 4:
		case 8:
			clutId = node.clutId;
			break;
		case 34:
		case 36:
		case 40:
			clutId = node.depth;
			break;
		default:
			valid = false;
			break;
		}

		if (clutId > 0) {
			fetched = defaultClut(_host, clutId, lookup, fetchedCount);
			if (!fetched)
				valid = false;
		}

		if (version < QuickTime::kVersion2_01 && !valid) {
			_host.setError(kInternalQuickTimeError);
			return kInternalQuickTimeError;
		}

		table = &node.colorTable;
	}

	// A table of the picture or of a movie goes where its entries say; a standard table is in
	// order.
	int last = -1;
	if (fetched) {
		for (uint i = 0; i < fetchedCount; i++) {
			rgb[3 * i] = lookup[4 * i + 2];
			rgb[3 * i + 1] = lookup[4 * i + 1];
			rgb[3 * i + 2] = lookup[4 * i];
		}

		last = (int)fetchedCount - 1;
	} else {
		for (uint i = 0; i < table->entries.size(); i++) {
			const uint index = sequential ? i : table->entries[i].value;
			if (index >= 256) {
				_host.setError(kInternalQuickTimeError);
				return kInternalQuickTimeError;
			}

			rgb[3 * index] = (byte)(table->entries[i].red >> 8);
			rgb[3 * index + 1] = (byte)(table->entries[i].green >> 8);
			rgb[3 * index + 2] = (byte)(table->entries[i].blue >> 8);
			last = MAX<int>(last, (int)index);
		}
	}

	count = (uint)(last + 1);
	_host.setError(0);
	return 0;
}

} // End of namespace QuickTimeLegacy
