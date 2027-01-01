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

#ifndef VIDEO_QUICKTIME_CODECS_SVQ3_DECODER_H
#define VIDEO_QUICKTIME_CODECS_SVQ3_DECODER_H

#include "common/array.h"
#include "common/noncopyable.h"
#include "common/scummsys.h"

#include "video/quicktime/codecs/svq3_bitreader.h"
#include "video/quicktime/codecs/svq3_dsp.h"
#include "video/quicktime/codecs/svq3_tables.h"

namespace QuickTime {

/**
 * The picture a Sorenson Video 3 frame decodes to.
 *
 * The planes are 8 bit samples, planar 4:2:0, and belong to the decoder.
 */
struct Svq3Frame {
	const byte *y;
	const byte *cb;
	const byte *cr;
	int lumaStride;
	int chromaStride;
	uint16 width;   // The visible size: the chroma planes are (width + 1) / 2 by (height + 1) / 2.
	uint16 height;

	Svq3Frame() : y(nullptr), cb(nullptr), cr(nullptr), lumaStride(0), chromaStride(0), width(0), height(0) {}
};

/** The kinds of picture of a frame. The values are the codes of the stream. */
enum Svq3PictureType {
	kSvq3Predicted = 0,
	kSvq3Bidirectional = 1,
	kSvq3Intra = 2
};

/**
 * Decoder of Sorenson Video 3, the video codec of QuickTime 5.
 *
 * The codec is a block transform codec of the family of H.264: 16x16
 * macroblocks, intra prediction of 4x4 and 16x16 blocks, motion compensation
 * with vectors of full, half or third pixel precision, B pictures, and entropy
 * coding with interleaved Exp-Golomb codes. It differs from H.264 in the
 * transform, the interpolation filters and the layout of the stream.
 *
 * A stream is described by the "SEQH" record of the sample description: it
 * tells the decoder which precisions of motion vectors the stream uses and
 * whether pictures are reordered. The decoder refuses streams that carry an
 * alpha channel or an overlay, and slices that are encrypted.
 *
 * With reordered pictures a call shows the picture before the one that it
 * decodes, as the codec of QuickTime does: the first call shows its own
 * picture, and the time stamps of the movie put the pictures in order.
 */
class Svq3Decoder : public Common::NonCopyable {
public:
	/**
	 * Makes a decoder for streams of one size.
	 *
	 * @param width   The width of the pictures, as the sample description says.
	 * @param height  The height.
	 */
	Svq3Decoder(uint16 width, uint16 height);
	~Svq3Decoder();

	/**
	 * Reads the sequence header of the sample description.
	 *
	 * @param record  The data of the extension atom of the description that starts with
	 *                "SEQH": the tag, the size of the header as a 32 bit number, and the header.
	 * @return Whether the stream can be decoded.
	 */
	bool setSequenceHeader(const byte *record, uint32 size);

	/** Whether a sequence header was accepted. */
	bool isReady() const { return _ready; }

	/**
	 * Decodes one frame.
	 *
	 * Damage ends the frame without a result: the pictures that were decoded
	 * stay, and a later frame can predict from them.
	 *
	 * @param data  The compressed frame: a sequence of slice units.
	 * @return Whether there is a picture to show; see output().
	 */
	bool decodeFrame(const byte *data, uint32 size);

	/** The picture to show after the last frame that was decoded. */
	Svq3Frame output() const;

	/**
	 * The kind of picture of a frame, without decoding it.
	 *
	 * @return A Svq3PictureType, or -1 if the frame has no slice.
	 */
	int pictureType(const byte *data, uint32 size) const;

	/** How many frames were given to decodeFrame. */
	uint32 frameCount() const { return _frameCount; }

private:
	/** A motion vector in sixths of a pixel. */
	struct Motion {
		int32 x;
		int32 y;
	};

	enum Precision {
		kFullPixel = 0,
		kHalfPixel = 1,
		kThirdPixel = 2
	};

	enum UnitKind {
		kUnitEnd,
		kUnitSlice,
		kUnitSkipped,
		kUnitBad
	};

	enum SliceResult {
		kSliceDone,
		kSliceFailed,
		kSliceStop    // The frame is over and shows what it showed.
	};

	struct Unit {
		UnitKind kind;
		int type;                     // 1 is a slice, 2 a slice that tells where it starts.
		uint32 next;                  // The offset of the byte after the unit.
		Common::Array<byte> payload;  // The bits of a slice, with the last bytes moved to the front.
		Unit() : kind(kUnitBad), type(0), next(0) {}
	};

	/**
	 * A grid with one entry for every 4x4 block of a picture.
	 *
	 * It has a border of one entry above, to the left and to the right whose
	 * entries stay 0, so that the neighbours of a block can be read without
	 * looking at the edges.
	 */
	template<class T>
	class BlockGrid {
	public:
		BlockGrid() : _stride(0) {}

		void resize(int columns, int rows) {
			_stride = columns + 2;
			_cells.resize(_stride * (rows + 1));
			clear();
		}

		void clear() { memset(_cells.data(), 0, _cells.size() * sizeof(T)); }
		T &at(int column, int row) { return _cells[(row + 1) * _stride + column + 1]; }
		const T &at(int column, int row) const { return _cells[(row + 1) * _stride + column + 1]; }

	private:
		int _stride;
		Common::Array<T> _cells;
	};

	struct Picture {
		Common::Array<byte> plane[3];
	};

	/**
	 * Pixels that were predicted from a reference picture, with rows as wide as
	 * the block.
	 */
	struct Prediction {
		byte luma[256];
		byte cb[64];
		byte cr[64];
	};

	struct SliceHeader {
		int type;
		int frameNumber;
		int quantizer;
		bool adaptiveQuantizer;
	};

	// The units of a frame (svq3_header.cpp)
	bool readUnit(const byte *data, uint32 size, uint32 pos, Unit &unit) const;

	// The frame and its slices (svq3_decoder.cpp)
	bool decodeUnits(const byte *data, uint32 size);
	SliceResult decodeSlice(const Unit &unit);
	bool readSliceHeader(int unitType, SliceHeader &header);
	bool decodeIntraSlice();
	bool decodePredictedSlice();
	bool isBidirectionalDue() const;
	bool decodeBidirectionalSlice();
	void finishFrame();
	void advanceBuffers(int pictureType);
	int referenceSlot(int which) const;
	void selectPictures(bool bidirectional);
	void computeTemporalDistances();
	void copyMacroblock(int x, int y, const Picture &from);
	void copySkippedIntra(int last, int end);
	void copySkippedPredicted(int last, int end);
	void copySkippedBidirectional(int last, int end);

	// The macroblocks (svq3_macroblock.cpp)
	bool decodeMacroblocks(int first);
	bool sliceFinished();
	void markDecoded(int x, int y);
	bool readIntra4x4Modes(uint8 *modes);
	bool predictIntra4x4Block(int x, int y, int rank);
	bool decodeIntra4x4(int x, int y, const uint8 *modes, int codedBlocks);
	bool decodeIntra16x16(int x, int y, const Svq3Intra16x16Type &type);
	bool decodeGray(int x, int y, int codedBlocks);
	bool decodeIntraMacroblock(int x, int y);
	bool readPrecision(int &precision);
	bool decodePredictedMacroblock(int x, int y);
	bool decodeBidirectionalMacroblock(int x, int y);

	// The coefficients (svq3_residual.cpp)
	bool readQuantizerDelta();
	int readZigzagBlock(int start, int quantizer, int32 *block);
	void readSplitBlock(int quantizer, int32 *block);
	void readChromaDc(int32 *dc);
	void addLumaBlock(int x, int y, int32 *block, int scanned);
	bool decodeChromaResidual(int x, int y, bool withAc);
	void decodeLumaGroup(int x, int y, bool splitScan);
	bool decodeInterResidual(int x, int y);
	bool decodeIntraResidual(int x, int y, bool coded);

	// The motion vectors and the prediction from other pictures (svq3_motion.cpp)
	static int sixthsToPixels(int vector);
	static int eighthsToPixels(int vector);
	static int toPrecision(int sixths, int precision);
	static int divideOrZero(int value, int divisor);
	void predictMotion(const BlockGrid<uint8> &refs, const BlockGrid<Motion> &motion, int x, int y, int width, int height, int &mvx, int &mvy) const;
	void fillMotion(BlockGrid<Motion> &motion, BlockGrid<uint8> &refs, int x, int y, int width, int height, int mvx, int mvy, int ref);
	void fillBlock(int x, int y, int width, int height, int ref);
	void compensate(const Picture &reference, int x, int y, int width, int height, int mvx, int mvy, int precision, byte *luma, int lumaPitch,
		byte *cb, byte *cr, int chromaPitch) const;
	void compensateFull(const Picture &reference, int x, int y, int width, int height, int mvx, int mvy);
	bool decodeMotionBlocks(int x, int y, int width, int height, int precision);
	void averageInto(int x, int y, int width, int height, const Prediction &first, const Prediction &second);
	void predictDirect(int x, int y);
	void predictSingle(int x, int y, int deltaX, int deltaY, int precision, bool backward);
	void predictBoth(int x, int y, int forwardX, int forwardY, int backwardX, int backwardY, int precision);

	byte *currentPlane(int plane) { return _pictures[_currentSlot].plane[plane].data(); }

	// The size of the pictures
	uint16 _width;
	uint16 _height;
	int _alignedWidth;
	int _alignedHeight;
	int _columns;      // Macroblocks in a row.
	int _rows;
	int _lumaStride;
	int _chromaStride;

	// The sequence header
	bool _ready;
	int _headerWidth;
	int _headerHeight;
	int _precisionCount;
	uint8 _precisionCodes[3];
	bool _reordered;

	// The pictures: two for the references, one for the pictures that are not kept
	Picture _pictures[3];
	int _currentSlot;
	int _outputSlot;
	int _previousSlot;
	int _lastReferenceSlot;
	bool _referenceValid;

	// The frame being decoded
	uint32 _frameCount;
	bool _firstSlice;
	bool _positionedSlices;
	int _startMacroblock;
	int _lastMacroblock;
	bool _skipBidirectional;
	bool _pictureValid;
	int _sliceType;
	int _newestNumber;       // The frame number of the newest reference picture.
	int _olderNumber;        // The one before.
	int _distanceBetween;    // Frames between the two references.
	int _distanceToCurrent;  // Frames from the older reference to the picture.
	const Picture *_past;
	const Picture *_future;

	// The slice being decoded
	Svq3BitReader _bits;
	int _frameNumber;
	int _quantizer;
	int _chromaQuantizer;
	bool _adaptiveQuantizer;
	BlockGrid<uint8> _intraModes;
	BlockGrid<uint8> _decoded;
	BlockGrid<uint8> _refs;
	BlockGrid<uint8> _forwardRefs;
	BlockGrid<uint8> _backwardRefs;
	BlockGrid<Motion> _motion;
	BlockGrid<Motion> _forwardMotion;
	BlockGrid<Motion> _backwardMotion;
	Common::Array<uint8> _partitions;
};

} // End of namespace QuickTime

#endif
