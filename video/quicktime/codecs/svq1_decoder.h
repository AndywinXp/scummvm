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

#ifndef VIDEO_QUICKTIME_CODECS_SVQ1_DECODER_H
#define VIDEO_QUICKTIME_CODECS_SVQ1_DECODER_H

#include "common/array.h"
#include "common/noncopyable.h"
#include "common/scummsys.h"

#include "video/quicktime/codecs/svq1_watermark.h"
#include "video/quicktime/codecs/svq1_tables.h"

namespace QuickTime {

/**
 * The picture a Sorenson Video 1 frame decodes to.
 *
 * The planes are 8 bit samples and belong to the decoder. The chroma planes have
 * one sample for each 4x4 luma samples (4:1:0).
 */
struct Svq1Picture {
	const byte *y;
	const byte *u;
	const byte *v;
	int lumaPitch;
	int chromaPitch;
	uint16 width;         // The size of the picture: the size of the description rounded up to a multiple of 4.
	uint16 height;
	uint16 chromaWidth;   // The samples of a chroma row that the picture uses: (width + 3) / 4.
	uint16 chromaHeight;

	Svq1Picture() : y(nullptr), u(nullptr), v(nullptr), lumaPitch(0), chromaPitch(0), width(0), height(0), chromaWidth(0), chromaHeight(0) {}
};

/**
 * Decoder of Sorenson Video 1, the first video codec of Sorenson Vision.
 *
 * A picture is a grid of macroblocks of 16x16 luma samples and the matching
 * blocks of the two chroma planes, which have a quarter of the width and of the
 * height. A block is coded as a tree: it is split in halves down to 4x2
 * samples, and each leaf is a mean value plus up to six vectors of a codebook,
 * the sum of which is added to the prediction. Key pictures predict nothing;
 * the others predict each macroblock from the previous reference picture with
 * a motion vector of half sample precision (one for the macroblock or one for
 * each of its four quarters), copy it, or code it as in a key picture.
 *
 * Pictures that the stream marks as droppable are predicted from the last
 * reference picture like the others but are not kept as a reference.
 *
 * Streams that carry an access key are refused, as are the pictures whose
 * checksums do not match. The watermark that the sample description may carry
 * is checked (see setWatermark()) but not drawn, and neither are the built-in
 * logos of the free version of the codec.
 */
class Svq1Decoder : public Common::NonCopyable {
public:
	/**
	 * Makes a decoder for streams of one size.
	 *
	 * @param width   The width of the pictures, as the sample description says.
	 * @param height  The height.
	 */
	Svq1Decoder(uint16 width, uint16 height);

	/**
	 * Decodes one frame.
	 *
	 * Damage ends the frame without a result: the pictures that were decoded
	 * stay, and a later frame can predict from the reference.
	 *
	 * @param data  The compressed frame.
	 * @return Whether there is a new picture; see picture().
	 */
	bool decodeFrame(const byte *data, uint32 size);

	/**
	 * Gives the decoder the watermark of the sample description, before the first frame.
	 *
	 * Key frames with the watermark code repeat the checksum of the payload. QuickTime 3.0 draws
	 * the watermark on every frame once the description has one; the later releases draw it on the
	 * frames with the watermark code only, and refuse a predicted frame with that code when the
	 * description has none. The decoder keeps these rules about which frames it accepts, but does
	 * not draw the watermark.
	 *
	 * @param payload    The expanded watermark, see Svq1Watermark::load().
	 * @param size       Its size.
	 * @param everyFrame Whether the original draws the watermark on every frame.
	 * @return Whether the payload is usable.
	 */
	bool setWatermark(const byte *payload, uint32 size, bool everyFrame);

	bool hasPicture() const { return _hasPicture; }

	/** The picture of the last frame that was decoded. */
	Svq1Picture picture() const;

	/** The kind of frame the last one was: 0 key, 1 predicted, 2 droppable. */
	int frameType() const { return _frameType; }

private:
	struct Vector {
		int x;
		int y;
	};

	/**
	 * The vectors of the four quarters of a macroblock: top left, top right,
	 * bottom left, bottom right.
	 */
	struct MotionRecord {
		Vector quarter[4];
	};

	struct Plane {
		int width;    // The area that macroblocks cover.
		int height;
		int columns;  // The macroblocks in a row and in a column.
		int rows;
		Common::Array<MotionRecord> motion;
	};

	struct Frame {
		Common::Array<byte> samples[3];
	};

	struct Header {
		uint32 frameCode;
		int frameType;
		bool planeChecksum;
		uint32 width;
		uint32 height;
	};

	bool readHeader(Svq1BitReader &bits, Header &header);
	bool decodePlane(int index, int frameType, Svq1BitReader &bits);
	bool decodeMacroblock(int index, int column, int row, Svq1BitReader &bits);
	bool decodeVectors(byte *block, int pitch, bool intra, Svq1BitReader &bits);
	bool readMotionVector(Svq1BitReader &bits, const Vector &predicted, Vector &vector) const;
	void predictBlock(int index, int x, int y, int width, int height, const Vector &vector, byte *destination, int pitch) const;
	void copyBlock(int index, int x, int y, byte *destination, int pitch) const;
	Vector predictVector(const Plane &plane, int column, int row) const;
	bool readQuarterVectors(Plane &plane, int column, int row, Svq1BitReader &bits);
	uint32 planeChecksum(int index, int width, int height, uint32 crc) const;

	Svq1Tables _tables;
	uint16 _width;
	uint16 _height;
	Plane _planes[3];
	Frame _frames[2];
	int _current;        // The frame that is decoded into; the other one is the reference.
	int _output;         // The frame that the last good picture is in.
	bool _hasPicture;
	int _frameType;
	Svq1Watermark _watermark;
	bool _watermarkUsable;   // The watermark is there and no key frame has contradicted it.
	bool _watermarkEveryFrame;
	Common::Array<byte> _stream;
};

} // End of namespace QuickTime

#endif
