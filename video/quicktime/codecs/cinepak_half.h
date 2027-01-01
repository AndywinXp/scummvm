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

#ifndef VIDEO_QUICKTIME_CODECS_CINEPAK_HALF_H
#define VIDEO_QUICKTIME_CODECS_CINEPAK_HALF_H

#include "common/array.h"
#include "graphics/surface.h"

#include "video/quicktime/codecs/qt_codecs.h"

namespace QuickTime {

enum {
	kCinepakMaxStrips = 3,
	kCinepakFrameHeaderSize = 10,
	kCinepakStripHeaderSize = 12,
	kCinepakChunkHeaderSize = 4
};

/**
 * A strip of a Cinepak frame that the decompressor accepted.
 */
struct CinepakStrip {
	byte id;       // 0x10, or 0x11 for a strip that starts from the codebooks of the strip before it.
	uint rows;     // The rows of the picture that the strip covers.
	uint32 chunks; // Where the chunks of the strip start in the frame.
	uint32 size;   // The size of the chunks in bytes.
};

/**
 * Cut a sample into the frame that the decompressor accepts.
 *
 * The blocks that are not frames are skipped, the strips of other kinds and the
 * chunks of unknown kinds are left out, and a sample that the decompressor
 * refuses is refused. The frame that results has the header of the frame, then
 * every strip that was kept: its header, with the rows that it covers and the
 * width of the picture, and its chunks.
 *
 * @param data     The sample.
 * @param frame    Receives the frame.
 * @param strips   Receives the strips that were kept, when it is not 0.
 * @param rows     Receives the rows that the strips cover.
 * @return True when the sample is a frame that the decompressor accepts.
 */
bool cutCinepakFrame(const byte *data, uint32 size, uint16 width, uint16 height, Common::Array<byte> &frame, Common::Array<CinepakStrip> *strips,
	uint &rows);

/**
 * Cinepak that writes the picture at half the size.
 *
 * The decompressor of 2.12 does it for the displays whose layout it knows.
 * Every block of 4 by 4 pixels becomes 2 by 2 pixels, made straight from the
 * codebook entries: a vector of the larger codebook takes one pixel from each
 * of the four luminance values of its entry, a vector of the smaller codebook
 * one pixel from the average of the four luminance values of each of its
 * entries. The pictures are written in the layout of the display, as the
 * original does it, and the rows of the picture have the stride that it uses.
 * A display of 256 colours gets the entries of the dither table of the display.
 */
class CinepakHalfCodec : public QtCodec {
public:
	CinepakHalfCodec(uint16 width, uint16 height);

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	Graphics::PixelFormat getPixelFormat() const override;
	void setOutput(OutputType type, uint8 bitmapType) override;

	/**
	 * Give the table that the pictures of an indexed display are dithered with.
	 *
	 * It is looked at while the codebooks are built.
	 */
	void setDitherTable(const DitherTable *table) { _dither = table; }

private:
	struct Entry {
		byte pixels[16]; // The pixels of the entry, in the layout of the display.
	};

	struct Codebook {
		Entry v4[256]; // The smaller codebook: one pixel for each entry.
		Entry v1[256]; // The larger codebook: four pixels for each entry.
	};

	struct Source;
	struct MaskReader;

	enum Layout {
		kLayoutNone,          // A layout that has no writer at half size.
		kLayoutIndex8,        // Indices of the palette of the display.
		kLayoutRgb555,        // Words of 5-5-5 bits.
		kLayoutRgb565,        // Words of 5-6-5 bits.
		kLayoutRgb565Swapped, // Words of 5-6-5 bits with their bytes exchanged.
		kLayoutRgb888,        // The bytes red, green and blue.
		kLayoutBgr888         // The bytes blue, green and red.
	};

	void setUpPicture();
	uint pixelBytes() const;
	void buildEntry(Entry &entry, const Source &source, uint32 at, bool v1, bool grey) const;
	void buildEntries(Codebook &book, const Source &source, uint32 chunk, uint32 size);
	void drawVectors(const Source &source, uint32 chunk, uint32 firstRow, uint rows, const Codebook &book);
	void putV4(uint32 block, const byte index[4], uint plane, const Codebook &book);
	void putV1(uint32 block, byte index, uint plane, const Codebook &book);
	void drawStrip(const Source &source, const CinepakStrip &strip, uint32 firstRow, Codebook &book);

	uint16 _width;                 // The size of the picture before it is halved.
	uint16 _height;
	Layout _layout;
	const DitherTable *_dither;
	uint _rowBytes;                // The stride with which the module writes the rows.
	uint _rows;                    // The rows of the picture of half size.
	bool _drawn;
	Common::Array<byte> _picture;  // The rows of the picture, with room for what the last blocks write past it.
	Graphics::Surface _surface;    // The picture, which the surface reads with the stride of a bitmap.
	Codebook _books[kCinepakMaxStrips];
};

} // End of namespace QuickTime

#endif
