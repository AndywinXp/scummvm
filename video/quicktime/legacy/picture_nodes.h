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

#ifndef VIDEO_QUICKTIME_LEGACY_PICTURE_NODES_H
#define VIDEO_QUICKTIME_LEGACY_PICTURE_NODES_H

#include "common/array.h"
#include "common/str.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/types.h"

namespace QuickTimeLegacy {

using QuickTime::Fixed;
using QuickTime::OSType;
using QuickTime::Version;

/**
 * A rectangle of a picture.
 *
 * Every release keeps the four coordinates in 32 bits; 1.1 and 2.01 only hold
 * values of 16 bits in them, and the rules of the release say how a value is
 * widened or cut.
 */
struct PictureRect {
	int32 left;
	int32 top;
	int32 right;
	int32 bottom;

	PictureRect() : left(0), top(0), right(0), bottom(0) {}
	PictureRect(int32 l, int32 t, int32 r, int32 b) : left(l), top(t), right(r), bottom(b) {}

	bool isEmpty() const { return right <= left || bottom <= top; }
	void offset(int32 dx, int32 dy) {
		left += dx;
		right += dx;
		top += dy;
		bottom += dy;
	}
	void inflate(int32 dx, int32 dy) {
		left -= dx;
		right += dx;
		top -= dy;
		bottom += dy;
	}
};

/**
 * The format of the data that a picture source holds, as the pixel map
 * version of its nodes says.
 */
enum PictureFormat {
	kPictureFormatNone = 0,
	kPictureFormatV1 = 17,    // A picture of the original format: one byte opcodes.
	kPictureFormatV2 = 767,   // A picture with two byte opcodes and the header opcode.
	kPictureFormatJpeg = 0xFFD8
};

/** The pixel map or bitmap that an opcode of a picture carries. */
struct PictureBitmap {
	uint16 rowBytes;
	PictureRect bounds;
	uint16 version;       // The format of the source until a pixel map is read into it.
	uint16 packType;
	uint32 packSize;
	int32 hRes;           // 16.16
	int32 vRes;
	uint16 pixelType;
	uint16 pixelSize;
	uint16 componentCount;
	uint16 componentSize;
	uint32 planeBytes;
	uint32 reserved;
	int16 originDeltaH;   // 2.01 and 2.12: the origin opcode.
	int16 originDeltaV;

	PictureBitmap()
		: rowBytes(0), version(0), packType(0), packSize(0), hRes(0), vRes(0), pixelType(0), pixelSize(0), componentCount(0), componentSize(0),
		planeBytes(0), reserved(0), originDeltaH(0), originDeltaV(0) {}
};

/**
 * One image of a picture and the state of the reading that made it.
 *
 * The description is the ImageDescription of QuickTime with its numbers in
 * native form. The image of a node is the data of its codec: bytes of a
 * decoded bitmap for the opcodes of bitmaps, the compressed data of a
 * QuickTime opcode or of a JPEG file.
 *
 * The state of the first node is the starting point of every node that is read
 * after it: what an opcode does not set stays as the first node left it.
 */
struct PictureNode {
	// The file or the stream
	uint32 readOffset;
	uint32 sourceSize;       // The bytes of the source; 0 for a node with no image.

	// The place
	PictureRect pictureFrame;
	PictureRect sourceRect;
	PictureRect backgroundRect;   // 2.01 and 2.12: a solid rectangle behind the image.
	uint32 backgroundColor;       // Red in the low byte, then green and blue.
	int16 headerRect[4];          // The source rectangle of the extended header: left, top, right, bottom.
	int32 headerHRes;             // The resolution of the extended header, 16.16.
	int32 headerVRes;
	uint16 headerVersionOpcode;   // 0xFFFE with an extended header, 0x200 for a JPEG file, 0x100 for a node of a movie.
	uint16 headerVersion;
	uint32 headerReserved;
	PictureBitmap bitmap;
	uint32 sourceKind;            // 0 for the picture that still has to be read into nodes, 1 for a node.

	// The description of the image
	uint32 descriptionSize;
	OSType codec;
	uint32 reserved1;
	uint16 reserved2;
	uint16 descriptionVersion;
	uint16 descriptionRevision;
	OSType vendor;
	uint32 temporalQuality;
	uint32 spatialQuality;
	uint16 width;
	uint16 height;
	int32 hRes;                   // 16.16, or -1 for a JPEG file without a resolution.
	int32 vRes;
	uint32 dataSize;
	uint16 depth;                 // 33, 34, 36 and 40 are grey levels of the depth less 32.
	int16 clutId;
	Common::String compressorName;
	QuickTime::ColorTable colorTable;
	bool hasColorTable;
	uint16 colorTableLastIndex;   // The last index that the table declares; its entries may not be kept.

	// The color table of the movie that a picture of a movie was taken from (2.12).
	bool hasMovieColorTable;
	QuickTime::ColorTable movieColorTable;

	Common::Array<byte> data;     // The image.

	PictureNode();
};

} // End of namespace QuickTimeLegacy

#endif
