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

#ifndef VIDEO_QUICKTIME_LEGACY_PICTURE_SOURCE_H
#define VIDEO_QUICKTIME_LEGACY_PICTURE_SOURCE_H

#include "video/quicktime/legacy/picture_nodes.h"

namespace QuickTimeLegacy {

class FixMath;

/** The errors of the picture calls, whose numbers depend on the release. */
enum PictureErrorKind {
	kPictureNoPictureInFile,
	kPictureInvalidFileHandle,
	kPictureInvalidPictureHandle,
	kPictureBadDisplayContext,
	kPictureOutOfMemory
};

/** Return the number that a release gives to an error of the picture calls. */
int32 pictureErrorCode(Version version, PictureErrorKind kind);

/**
 * Put the rectangle of an image through a matrix: its corners are the first two rows of a matrix
 * that is multiplied by it, and the result is cut to 16 bits, unsigned in 2.12 and signed in the 16
 * bit releases.
 *
 * @param matrix  The nine numbers of the matrix, row by row
 */
void transformPictureRect(Version version, const FixMath &math, PictureRect &rect, const QuickTime::Matrix &matrix);

/**
 * Reads a picture: its header, the opcodes that hold images and the images.
 *
 * A picture is the data of a picture file (512 bytes of header, then the
 * picture) or the bytes of a picture in memory, or a JPEG file. The reader
 * keeps the error of the picture calls, which the opcodes it skips and the
 * images it builds can set.
 *
 * Opcodes that draw shapes, text or patterns are skipped; only images are kept.
 */
class PictureSource {
public:
	/**
	 * @param data   The bytes of the source; they must outlive the reader.
	 * @param size   Their number.
	 */
	PictureSource(Version version, const FixMath &math, const byte *data, uint32 size);

	Version version() const { return _version; }
	int32 error() const { return _error; }
	void setError(int32 error) { _error = error; }

	/**
	 * Read the header of a picture file: the JPEG signature, or the frame and
	 * the version of the picture after the 512 bytes of header.
	 *
	 * @return 0, or the error of a source that is no picture
	 */
	int32 initFile(PictureNode &context);

	/** The same for a picture in memory, which has no header of 512 bytes. */
	int32 initMemory(PictureNode &context);

	/**
	 * Find the first image of the picture and read what its header says
	 * without building the image.
	 *
	 * @return false when the picture holds no image
	 */
	bool parseFirst(PictureNode &context);

	/**
	 * Read the picture into its images.
	 *
	 * @param context  The state after the header, made by initFile() or
	 *                 initMemory()
	 * @param nodes    Receives one node for every image, in the order of the
	 *                 picture
	 * @return 0, or the error that the picture calls report
	 */
	int32 buildNodes(const PictureNode &context, Common::Array<PictureNode> &nodes);

	/**
	 * Read the picture of a JPEG file into its node.
	 *
	 * @return 0, or the error that the picture calls report
	 */
	int32 buildJpegNode(const PictureNode &context, PictureNode &node);

	/** Read the frame and the description that a JPEG file declares. */
	int32 parseJpegHeader(PictureNode &context);

	/** Make the node of a solid rectangle of the 2.x releases. */
	void buildSolidRect(PictureNode &context);

private:
	bool isAtEnd(const PictureNode &c) const;
	uint8 readByte(PictureNode &c);
	uint32 readBytes(PictureNode &c, byte *buffer, uint32 size);
	uint16 readBE16(PictureNode &c);
	uint32 readBE32(PictureNode &c);
	void readRect(PictureNode &c, PictureRect &rect);
	void advance(PictureNode &c, int32 delta) const { c.readOffset += (uint32)delta; }
	uint32 readAt(uint32 offset, byte *buffer, uint32 size) const;

	int32 readVersion(PictureNode &c);
	bool isBitmapOpcode(uint16 opcode) const;
	uint8 adjustLengthByte(uint16 opcode) const;
	void skipPayload(PictureNode &c, uint16 opcode);
	void skipShape(PictureNode &c, uint16 opcode);
	void skipSameShape(PictureNode &c, uint16 opcode);
	void skipPolyOrRegion(PictureNode &c, uint16 opcode);
	void skipRect(PictureNode &c, uint16 opcode);
	void skipLengthPrefixed(PictureNode &c);
	void parseHeaderOpcode(PictureNode &c, uint16 opcode);
	uint16 readNextOpcode(PictureNode &c);
	int16 findJpegMarker(PictureNode &c);

	void readColorTable(PictureNode &c);
	void normalizeBitmap(PictureBitmap &bitmap) const;
	void readBitmap(PictureNode &c);
	uint16 paddedRowBytes(const PictureNode &c) const;
	void buildDescription(PictureNode &c);
	void parseBitmapOpcode(PictureNode &c, uint16 opcode);
	bool decodeRows(PictureNode &c, uint16 rowCount);
	bool buildBitmapNode(PictureNode &c, uint16 opcode);
	void parseQuickTimeHeader(PictureNode &c, uint16 opcode);
	bool buildQuickTimeNode(PictureNode &c);

	Version _version;
	const FixMath &_math;
	const byte *_data;
	uint32 _size;
	int32 _error;
	byte _lastByte;
};

} // End of namespace QuickTimeLegacy

#endif
