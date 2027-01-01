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

#ifndef VIDEO_QUICKTIME_CODECS_H263_DECODER_H
#define VIDEO_QUICKTIME_CODECS_H263_DECODER_H

#include "common/array.h"
#include "common/noncopyable.h"
#include "common/scummsys.h"

#include "video/quicktime/codecs/h263_bits.h"
#include "video/quicktime/codecs/h263_tables.h"

namespace QuickTime {

/**
 * What the decoder of a release of QuickTime does differently from the others.
 *
 * The releases decode the pictures of a stream alike, but for edge cases.
 */
struct H263Behaviour {
	int border;                         // The samples of border around the luma plane: 32 or 16; the chroma planes have half.
	bool extendForAdvancedPrediction;   // The border of the reference is also extended for advanced prediction, not only for unrestricted vectors.
	int edgeVectorLimit;                // The macroblocks at the edge of a picture keep their vectors within this many half samples; 0 for no limit.
	bool fourVectorsAlways;             // A macroblock of four vectors is accepted in a picture without advanced prediction.
	bool quarterSampleChroma;           // The chroma of a picture with advanced prediction is predicted in quarter samples.
	bool wholeMacroblockPrediction;     // A picture without advanced prediction predicts a vector from the vectors of whole macroblocks.
	bool strictHeader;                  // The headers are checked: the marker bits, the format against the size, the extra bits of the group of blocks.
	bool wideVectorWrap;                // The vectors of a picture with unrestricted vectors are brought into range with the rule of the later releases.
	bool keepsQuantizers;               // The quantizers of the macroblocks are kept for the filter of the picture.
	bool sixteenBitBlocks;              // The samples of a block are kept in 16 bits.
	bool transposedTransform;           // The transform of a block whose coefficients reach farther down than across begins with the columns.
	bool byteScanResync;                // After a damaged group the search for the next one goes by bytes and ends behind the start code.
	bool extendsWorkFrame;              // The border for unrestricted vectors is filled in the frame that is decoded into.
	bool repeatsGroups;                 // A group of blocks decodes the row that its header names, even when that row is done.

	H263Behaviour() : border(32), extendForAdvancedPrediction(false), edgeVectorLimit(0), fourVectorsAlways(true), quarterSampleChroma(false),
		wholeMacroblockPrediction(false), strictHeader(false), wideVectorWrap(false), keepsQuantizers(false), sixteenBitBlocks(false),
		transposedTransform(false), byteScanResync(false), extendsWorkFrame(false), repeatsGroups(false) {}
};

/**
 * A plane of 8 bit samples with a border around the picture.
 *
 * The border is what the prediction reads when a vector points out of the
 * picture. It holds the edge of the picture when a picture needs it, and what
 * it had before when not.
 */
class H263Plane {
public:
	H263Plane() : _width(0), _height(0), _border(0), _stride(0), _origin(0) {}

	/**
	 * Makes the plane.
	 *
	 * @param width   The picture.
	 * @param height  The picture.
	 * @param border  The samples around it.
	 * @param fill    The value of every sample.
	 */
	void create(int width, int height, int border, byte fill);

	int stride() const { return _stride; }
	int width() const { return _width; }
	int height() const { return _height; }
	int border() const { return _border; }

	/** The sample at a place of the picture; the place may be in the border. */
	byte *at(int x, int y) { return _data.data() + _origin + y * _stride + x; }
	const byte *at(int x, int y) const { return _data.data() + _origin + y * _stride + x; }

	/**
	 * Whether a rectangle lies in the memory of the plane.
	 *
	 * @param x       The corner of the rectangle, from the corner of the picture.
	 * @param y       The corner of the rectangle, from the corner of the picture.
	 * @param width   The size of the rectangle.
	 * @param height  The size of the rectangle.
	 */
	bool holds(int x, int y, int width, int height) const;

	/**
	 * Reads a sample by its place in the memory of the plane, the same way for
	 * every place: what is out of the plane is the nearest sample of it.
	 */
	byte sample(int64 index) const;

	/**
	 * Fills the border with the edge of the picture: the rows and columns
	 * repeat the nearest ones, the corners the corner sample.
	 */
	void extendBorder();

	/**
	 * The number of the sample at a place of the picture in the memory of the
	 * plane.
	 */
	int index(int x, int y) const { return _origin + y * _stride + x; }

	/** The number of samples that the memory holds. */
	int size() const { return (int)_data.size(); }

private:
	int _width;
	int _height;
	int _border;
	int _stride;
	int _origin;
	Common::Array<byte> _data;
};

struct H263Frame {
	H263Plane plane[3];
};

/**
 * Decoder of H.263 as QuickTime does it.
 *
 * The pictures are of one of the three sizes that the standard names first,
 * sub-QCIF, QCIF and CIF, chosen by the size of the video; the size that the
 * stream gives only counts for the later releases.
 *
 * Streams with arithmetic coding are not decoded. The second picture of a pair
 * of pictures is read and left out.
 *
 * A group of blocks that is damaged is replaced by the same group of the
 * previous picture, and decoding goes on at the next group.
 */
class H263Decoder : public Common::NonCopyable {
public:
	/**
	 * Makes a decoder.
	 *
	 * @param width      The width of the video, from which the size of the
	 *                   pictures follows.
	 * @param height     The height of the video.
	 */
	H263Decoder(int width, int height, const H263Behaviour &behaviour);

	/** The size of the pictures: 128x96, 176x144 or 352x288. */
	int pictureWidth() const { return _width; }
	int pictureHeight() const { return _height; }

	/** The macroblocks of a row and of a column of a picture. */
	int columns() const { return _columns; }
	int rows() const { return _rows; }

	/**
	 * Decodes one frame.
	 *
	 * @param data  The compressed picture.
	 * @return false for a frame that gave no picture: what was decoded of it
	 *         stays in the picture.
	 */
	bool decodeFrame(const byte *data, uint32 size);

	bool hasPicture() const { return _hasPicture; }

	/** The picture that was decoded last. */
	const H263Frame &picture() const { return _frames[_work]; }

	/**
	 * Whether a block of 8x8 luma samples of the last picture belongs to a
	 * macroblock that the picture did not code.
	 */
	bool unchangedBlock(int blockRow, int blockColumn) const {
		return _flags[(blockRow >> 1) * kFlagsPerRow + (blockRow & 1) * kFlagsPerHalfRow + blockColumn] != 0;
	}

	/** The quantizer of the macroblock that was coded last at a place. */
	int quantizerAt(int row, int column) const { return _quantizers[row * 22 + column]; }

	/**
	 * Whether the macroblock at a place of the last picture is not predicted.
	 */
	bool intraAt(int row, int column) const { return _types[row + 1][column + 1] >= kH263Intra; }

private:
	enum {
		kMaxRows = 18,
		kMaxColumns = 22,
		kFlagsPerHalfRow = 2 * kMaxColumns,
		kFlagsPerRow = 2 * kFlagsPerHalfRow,
		kGridRows = kMaxRows + 1,
		kGridColumns = kMaxColumns + 2
	};

	/**
	 * What a group of blocks, a macroblock or a block answers: 0 or what is
	 * wrong with the stream.
	 */
	enum Status {
		kOk = 0,
		kBadType = 5,
		kBadPattern = 6,
		kBadVector = 7,
		kBadIntraDc = 8,
		kBadCoefficient = 9,
		kUnusedGroup = 12,
		kBadGroupQuantizer = 13,
		kBadMacroblockType = -8960,
		kBadQuantizer = -8969
	};

	struct Vector {
		int8 x;
		int8 y;
	};

	struct PictureHeader {
		int sourceFormat;
		int extendedFormat;
		bool predicted;
		bool unrestrictedVectors;
		bool arithmeticCoding;
		bool advancedPrediction;
		bool pairedPictures;
		bool continuousPresence;
		int quantizer;

		PictureHeader() : sourceFormat(0), extendedFormat(0), predicted(false), unrestrictedVectors(false), arithmeticCoding(false),
			advancedPrediction(false), pairedPictures(false), continuousPresence(false), quantizer(8) {}
	};

	struct Macroblock {
		int type;
		int pairMode;                  // The code that tells which part of a pair of pictures the macroblock has.
		bool coded[6];                 // The blocks that have coefficients.
		bool codedPair[6];             // The same for the second picture of a pair.
		int vectorX[5];                // The vector of the macroblock, then the ones of its four blocks.
		int vectorY[5];
		int16 levels[64];              // The levels of the block that is read, in the order of its rows.
		int32 samples[6][64];
	};

	// the pictures
	bool parseHeader();
	bool parsePlusHeader();
	void extendReference();
	int decodeRows();
	int decodeRowsByNumber();
	int readGroupHeader(int &row);
	void concealRow(int row);
	bool skipToGroupStart();
	bool skipToGroupStartByBytes();
	bool resynchronize();

	// the macroblocks
	int decodeRow(int row, bool advanced);
	int decodeMacroblock(int row, int column, int slot, bool advanced, bool &stuffing);
	void markMacroblock(int row, int slot, uint8 mark);
	int readMacroblockFields(Macroblock &mb, bool &intra);
	int readVectors(Macroblock &mb, int row, int column, bool advanced);
	int readBlocks(Macroblock &mb, bool pairPart);
	int readBlock(bool intra, bool coded, int quantizer, int32 *samples);
	void copyMacroblock(int row, int column, bool luma);
	void clearVectors(int row, int column);

	// the vectors
	int predictVector(int component, int which, int row, int column) const;
	int predictWholeVector(int component, int row, int column) const;
	int combineVector(int predicted, int difference) const;
	int limitVector(int component, int index, int count) const;

	// the reconstruction
	void reconstructPlain(Macroblock &mb, int row, int column);
	void reconstructAdvanced(Macroblock &mb, int row, int column);
	void reconstructIntra(Macroblock &mb, int row, int column);
	void overlapRow(int row);
	void predictBlock(int plane, int x, int y, int vectorX, int vectorY, int unitBits, const int32 *samples);
	void predictSixteenth(int plane, int x, int y, int sumX, int sumY, const int32 *samples);
	void storeSamples(int plane, int x, int y, const int32 *samples);
	void predictWeighted(int x, int y, int vectorX, int vectorY, const int *weights, int rows, int columns, bool accumulate);
	Vector neighbourVector(bool edge, int gridRow, int gridColumn, int whichOfFour, const Vector &own) const;

	H263Behaviour _behaviour;
	H263Tables _tables;
	H263Bits _bits;
	int _width;
	int _height;
	int _rows;
	int _columns;
	int _pictureSize;
	H263Frame _frames[2];
	int _work;                 // The frame that is decoded into; the other one is the reference.
	bool _hasPicture;
	PictureHeader _header;
	int _quantizer;            // The quantizer of the macroblock that is decoded.
	int _groupHeader;          // Whether the group of blocks that is decoded had a header, as the vectors need it.
	Vector _motion[5][kGridRows][kGridColumns];
	int8 _types[kGridRows][kGridColumns];
	uint8 _flags[kMaxRows * kFlagsPerRow];   // Two flags for each pair of blocks of a macroblock row, in two halves of a row.
	uint8 _quantizers[kMaxRows * kMaxColumns];
	Common::Array<int32> _residual;    // The samples of the luma blocks of the macroblocks that are predicted with advanced prediction.
	Common::Array<int32> _prediction;  // The weighted predictions of their samples.
	Macroblock _mb;
};

} // End of namespace QuickTime

#endif
