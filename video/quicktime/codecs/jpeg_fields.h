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

#ifndef VIDEO_QUICKTIME_CODECS_JPEG_FIELDS_H
#define VIDEO_QUICKTIME_CODECS_JPEG_FIELDS_H

#include "common/scummsys.h"
#include "graphics/surface.h"

#include "video/quicktime/types.h"

namespace QuickTime {

/**
 * The header that Motion-JPEG puts in front of every field of a picture.
 *
 * Motion-JPEG A keeps it in an APP1 segment of the JPEG stream of the field,
 * Motion-JPEG B at the very start of the field. The offsets count from the
 * first byte of the field. The fields of the Motion-JPEG of AVI files have
 * only the sizes: an APP0 segment says how large the field is, which is where
 * the next field starts.
 */
struct MjpegFieldHeader {
	uint32 fieldSize;          // The bytes of the field.
	uint32 paddedFieldSize;    // The same, rounded up to a multiple of 16.
	uint32 nextFieldOffset;    // The next field of the sample; 0 for none.
	uint32 quantTableOffset;   // The quantisation tables; 0 for none.
	uint32 huffmanTableOffset; // The Huffman tables; 0 for none.
	uint32 imageOffset;        // The frame header.
	uint32 scanOffset;         // The scan header.
	uint32 dataOffset;         // The entropy coded data.

	MjpegFieldHeader() : fieldSize(0), paddedFieldSize(0), nextFieldOffset(0), quantTableOffset(0), huffmanTableOffset(0), imageOffset(0),
		scanOffset(0), dataOffset(0) {}
};

/**
 * The baseline JPEG decoder of Photo-JPEG, driven one field of a Motion-JPEG
 * picture at a time.
 *
 * The rows of a field go to every row or to every other row of the picture,
 * so that the two fields of a sample make the interleaved picture. What the
 * decoder keeps from one field to the next, the quantisation and Huffman
 * tables and the pixels it did not write, it keeps from one sample to the
 * next too.
 */
class MjpegFieldDecoder {
public:
	/** How a field tells where its parts are. */
	enum Layout {
		kMarkers,     // Motion-JPEG A: a JPEG stream, the header in an APP1 segment.
		kOffsets,     // Motion-JPEG B: the header, then segments without markers.
		kOpenMarkers, // Motion-JPEG of AVI files: a JPEG stream whose APP0 segment gives the size of the field.
		kHeaderless   // The AVR format: the entropy coded data only, the tables and the picture come from the description.
	};

	enum Result {
		kRefused, // The header is not understood: nothing was drawn.
		kBroken,  // A block could not be read: the rows before it are drawn.
		kDecoded
	};

	/** Where the rows of a field go in the picture. */
	struct Place {
		int firstRow;    // The row of the picture that the first row of the field is.
		int rowStep;     // 1 for a picture of one field, 2 for every other line.
		int rows;        // How many rows to decode.
		bool twoFields;  // The description says that a sample has two fields.

		Place() : firstRow(0), rowStep(1), rows(0), twoFields(false) {}
	};

	virtual ~MjpegFieldDecoder() {}

	/**
	 * Gives the tables of the description of the track, for the fields that
	 * bring none of their own.
	 *
	 * @param quant        A quantisation table segment, 0 for none.
	 * @param huffman      A Huffman table segment, 0 for none.
	 */
	virtual void setTables(const byte *quant, uint32 quantSize, const byte *huffman, uint32 huffmanSize) = 0;

	/**
	 * Tells the decoder which display the picture goes to.
	 *
	 * @param sixteenBits  The display has words of 16 bits: the colours of the
	 *                     pictures that sample their chroma are made another
	 *                     way for it.
	 */
	virtual void setDisplay(bool sixteenBits) = 0;

	/**
	 * Takes the bytes of a sample, which the decoder keeps a copy of until the
	 * next call.
	 */
	virtual void setSample(const byte *data, uint32 size) = 0;

	/**
	 * Decodes a field of the sample into the picture.
	 *
	 * @param start   The first byte of the field in the sample.
	 * @param header  Receives the header of the field when it has one.
	 */
	virtual Result decodeField(uint32 start, Layout layout, const Place &place, MjpegFieldHeader &header) = 0;

	/**
	 * Where the data that the last field took in ends: the bytes that the bit
	 * reader fetched count as taken, which is a few more than the scan used.
	 */
	virtual uint32 endOfScan() const = 0;

	/** The picture that the fields are drawn into. */
	virtual const Graphics::Surface &picture() const = 0;
};

/**
 * Makes a decoder of fields for a picture.
 *
 * @param height  The height of the picture, both fields together.
 */
MjpegFieldDecoder *createMjpegFieldDecoder(uint16 width, uint16 height, Version version);

} // End of namespace QuickTime

#endif
