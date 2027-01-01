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

#include <cxxtest/TestSuite.h>

#include "common/array.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/ptr.h"
#include "common/stream.h"

#include "video/quicktime/codecs/h263_bits.h"
#include "video/quicktime/codecs/h263_decoder.h"
#include "video/quicktime/codecs/h263_idct.h"
#include "video/quicktime/codecs/h263_output.h"
#include "video/quicktime/codecs/h263_tables.h"
#include "video/quicktime/codecs/qt_codecs.h"

// H.263: the bit reader, the tables of codes, the transform, and six pictures of 128 by 96 pixels
// written with the codes of the standard, one bit at a time. The pictures were given to the
// original engine of each release, and what it made of them is what these tests expect: the md5 of
// its planes of luma and chroma, the samples that can be worked out by hand, and the md5 of the
// picture as red, green and blue when it is drawn whole and when it is drawn after a picture that
// was drawn too. The releases differ in the pictures with a damaged group, in the macroblocks at
// the edge of the picture, in the macroblocks of four vectors, in the transform of some blocks, in
// the chroma of the advanced prediction and in the colours of the conversion.

namespace QuickTimeCodec6H263Test {

/** Writes bits, the most significant bit of a byte first. */
class BitWriter {
public:
	BitWriter() : _used(0) {}

	void put(uint32 value, uint count) {
		for (int i = (int)count - 1; i >= 0; i--) {
			if (_used == 0)
				_bytes.push_back(0);

			if ((value >> i) & 1)
				_bytes.back() |= (byte)(0x80 >> _used);

			_used = (_used + 1) & 7;
		}
	}

	/** The bits of a code written as text. */
	void code(const char *bits) {
		for (; *bits; bits++)
			put(*bits == '1' ? 1 : 0, 1);
	}

	void align() {
		while (_used != 0)
			put(0, 1);
	}

	const Common::Array<byte> &bytes() const { return _bytes; }

private:
	Common::Array<byte> _bytes;
	uint _used;
};

struct Event {
	int run;
	int level;
};

struct Block {
	int dc;              // The 8 bit code of the DC level of a block that is not predicted.
	const Event *events;
	uint count;
};

// The codes of the coefficients that the pictures use, without the sign bit; the others are written
// with the escape code.
struct EventCode {
	int last;
	int run;
	int level;
	const char *bits;
};

const EventCode kEventCodes[] = {
	{0, 0, 5, "00011111"}, {0, 2, 3, "0000001110"}, {1, 0, 1, "0111"}, {0, 0, 3, "010101"}, {1, 1, 2, "00000000100"}, {1, 0, 2, "000011001"}
};

// The codes of the differences of a vector component that the pictures use, by the difference
// modulo 64
struct VectorCode {
	int difference;
	const char *bits;
};

const VectorCode kVectorCodes[] = {
	{0, "1"}, {1, "010"}, {2, "0010"}, {3, "00010"}, {4, "0000110"}, {30, "000000000100"}, {31, "0000000000110"}, {33, "0000000000111"},
	{44, "00000010001"}, {60, "0000111"}, {61, "00011"}, {62, "0011"}, {63, "011"}
};

void writeEvents(BitWriter &writer, const Event *events, uint count) {
	for (uint i = 0; i < count; i++) {
		const int last = i + 1 == count ? 1 : 0;
		const int size = events[i].level < 0 ? -events[i].level : events[i].level;
		const char *bits = nullptr;
		for (uint c = 0; c < ARRAYSIZE(kEventCodes); c++) {
			if (kEventCodes[c].last == last && kEventCodes[c].run == events[i].run && kEventCodes[c].level == size)
				bits = kEventCodes[c].bits;
		}

		if (bits) {
			writer.code(bits);
			writer.put(events[i].level < 0 ? 1 : 0, 1);
		} else {
			writer.code("0000011");
			writer.put(last, 1);
			writer.put(events[i].run, 6);
			writer.put(events[i].level & 0xFF, 8);
		}
	}
}

void writeVector(BitWriter &writer, int x, int y) {
	const int differences[2] = {x & 63, y & 63};
	for (uint i = 0; i < 2; i++) {
		for (uint c = 0; c < ARRAYSIZE(kVectorCodes); c++) {
			if (kVectorCodes[c].difference == differences[i])
				writer.code(kVectorCodes[c].bits);
		}
	}
}

/**
 * The header of a picture: the format is 1 for 128 by 96 pixels, 2 for 176 by
 * 144 and 3 for 352 by 288.
 */
void writeHeader(BitWriter &writer, bool predicted, bool advanced, uint quantizer, uint reference, uint format) {
	writer.put(32, 22);                   // the start code
	writer.put(reference, 8);
	writer.put(2, 2);                     // two bits that are always 10
	writer.put(0, 3);                     // split screen, document camera, freeze
	writer.put(format, 3);
	writer.put(predicted ? 1 : 0, 1);
	writer.put(0, 1);                     // unrestricted vectors
	writer.put(0, 1);                     // arithmetic coding
	writer.put(advanced ? 1 : 0, 1);
	writer.put(0, 1);                     // pairs of pictures
	writer.put(quantizer, 5);
	writer.put(0, 1);                     // continuous presence
	writer.put(0, 1);                     // no extra information
}

/**
 * A macroblock of a picture that is not predicted: its type with the chroma
 * pattern, the luma pattern and the six blocks.
 */
void writeIntra(BitWriter &writer, const char *type, const char *pattern, const Block *blocks) {
	writer.code(type);
	writer.code(pattern);
	for (uint i = 0; i < 6; i++) {
		writer.put(blocks[i].dc, 8);
		writeEvents(writer, blocks[i].events, blocks[i].count);
	}
}

/**
 * A macroblock of a predicted picture that has a vector, or four, and the
 * events of the coded blocks.
 */
void writeInter(BitWriter &writer, const char *type, const char *pattern, int change, const int (*vectors)[2], uint vectorCount, const Block *blocks,
		uint blockCount) {
	writer.put(0, 1);                     // coded
	writer.code(type);
	writer.code(pattern);
	if (change)
		writer.put(change == -1 ? 0 : change == -2 ? 1 : change == 1 ? 2 : 3, 2);

	for (uint i = 0; i < vectorCount; i++)
		writeVector(writer, vectors[i][0], vectors[i][1]);

	for (uint i = 0; i < blockCount; i++)
		writeEvents(writer, blocks[i].events, blocks[i].count);
}

/**
 * A picture that predicts every macroblock from the one before and codes none.
 */
Common::Array<byte> skippedPicture(uint format, int macroblocks) {
	BitWriter writer;
	writeHeader(writer, true, false, 8, 1, format);
	for (int i = 0; i < macroblocks; i++)
		writer.put(1, 1);

	return writer.bytes();
}

const Event kEventsA0[] = {{0, 5}, {2, -3}, {0, 1}};
const Event kEventsA1[] = {{0, 20}};
const Event kEventsA2[] = {{7, 3}, {1, -4}};
const Event kEventsA3[] = {{62, 1}};
const Event kEventsA4[] = {{0, -7}};
const Event kEventsB1[] = {{0, 3}, {1, -2}};
const Event kEventsB2[] = {{0, 1}};
const Event kEventsE[] = {{0, 2}};

/**
 * The first picture: every macroblock of the sub-QCIF picture has the six levels of its blocks and
 * nothing else, but the first one: its luma blocks and its blue chroma block have coefficients, and
 * the transform of the third one runs differently in the later releases.
 */
Common::Array<byte> pictureA() {
	BitWriter writer;
	writeHeader(writer, false, false, 8, 0, 1);

	const Block first[6] = {{100, kEventsA0, 3}, {128, kEventsA1, 1}, {61, kEventsA2, 2}, {255, kEventsA3, 1}, {200, kEventsA4, 1}, {30, nullptr, 0}};
	writeIntra(writer, "010", "11", first);

	for (int index = 1; index < 48; index++) {
		const int luma = 40 + 3 * index;
		const Block flat[6] = {{luma, nullptr, 0}, {luma + 10, nullptr, 0}, {luma + 20, nullptr, 0}, {luma + 30, nullptr, 0}, {100 + 2 * index, nullptr, 0},
			{160 - 2 * index, nullptr, 0}};
		writeIntra(writer, "1", "0011", flat);
	}

	return writer.bytes();
}

/**
 * A predicted picture where a few macroblocks have a vector of half samples, a
 * vector and coefficients, or a change of the quantizer.
 */
Common::Array<byte> pictureB() {
	BitWriter writer;
	writeHeader(writer, true, false, 8, 1, 1);

	for (int row = 0; row < 6; row++) {
		for (int column = 0; column < 8; column++) {
			if (row == 1 && column == 1) {
				const int vectors[1][2] = {{3, -2}};
				writeInter(writer, "1", "11", 0, vectors, 1, nullptr, 0);
			} else if (row == 2 && column == 3) {
				const int vectors[1][2] = {{-1, 1}};
				writeInter(writer, "1", "11", 0, vectors, 1, nullptr, 0);
			} else if (row == 3 && column == 5) {
				const int vectors[1][2] = {{4, 0}};
				const Block blocks[1] = {{0, kEventsB1, 2}};
				writeInter(writer, "1", "1010", 0, vectors, 1, blocks, 1);
			} else if (row == 4 && column == 2) {
				const int vectors[1][2] = {{0, 0}};
				const Block blocks[1] = {{0, kEventsB2, 1}};
				writeInter(writer, "011", "0110", 2, vectors, 1, blocks, 1);
			} else {
				writer.put(1, 1);
			}
		}
	}

	return writer.bytes();
}

/**
 * A picture with advanced prediction: a macroblock with a vector and one with
 * four, the differences of which are taken from the vectors around.
 */
Common::Array<byte> pictureC() {
	BitWriter writer;
	writeHeader(writer, true, true, 8, 1, 1);

	for (int row = 0; row < 6; row++) {
		for (int column = 0; column < 8; column++) {
			if (row == 1 && column == 1) {
				const int vectors[1][2] = {{3, -2}};
				writeInter(writer, "1", "11", 0, vectors, 1, nullptr, 0);
			} else if (row == 2 && column == 3) {
				const int vectors[4][2] = {{2, 0}, {4, 2}, {1, -1}, {2, 1}};
				writeInter(writer, "010", "11", 0, vectors, 4, nullptr, 0);
			} else {
				writer.put(1, 1);
			}
		}
	}

	return writer.bytes();
}

/** Vectors that point out of the picture at its edges. */
Common::Array<byte> pictureD1() {
	BitWriter writer;
	writeHeader(writer, true, false, 8, 1, 1);

	for (int row = 0; row < 6; row++) {
		for (int column = 0; column < 8; column++) {
			if (row == 0 && column == 0) {
				const int vectors[1][2] = {{-31, 0}};
				writeInter(writer, "1", "11", 0, vectors, 1, nullptr, 0);
			} else if (row == 0 && column == 7) {
				const int vectors[1][2] = {{30, -31}};
				writeInter(writer, "1", "11", 0, vectors, 1, nullptr, 0);
			} else if (row == 5 && column == 0) {
				const int vectors[1][2] = {{-20, 31}};
				writeInter(writer, "1", "11", 0, vectors, 1, nullptr, 0);
			} else {
				writer.put(1, 1);
			}
		}
	}

	return writer.bytes();
}

/**
 * A macroblock of four vectors in a picture without advanced prediction, and a
 * macroblock with a vector after it.
 */
Common::Array<byte> pictureD2() {
	BitWriter writer;
	writeHeader(writer, true, false, 8, 1, 1);

	for (int row = 0; row < 6; row++) {
		for (int column = 0; column < 8; column++) {
			if (row == 2 && column == 3) {
				const int vectors[4][2] = {{2, 0}, {4, 2}, {1, -1}, {2, 1}};
				writeInter(writer, "010", "11", 0, vectors, 4, nullptr, 0);
			} else if (row == 4 && column == 6) {
				const int vectors[1][2] = {{-3, 2}};
				writeInter(writer, "1", "11", 0, vectors, 1, nullptr, 0);
			} else {
				writer.put(1, 1);
			}
		}
	}

	return writer.bytes();
}

/**
 * The start code of a group of blocks, the number of the group, two bits that
 * say which picture it belongs to, the quantizer.
 */
void writeGroupHeader(BitWriter &writer, uint number) {
	writer.align();
	writer.put(1, 17);
	writer.put(number, 5);
	writer.put(0, 2);
	writer.put(8, 5);
}

/**
 * A macroblock of the second row that is not a code, and the header of the
 * third group of blocks that has content after it.
 */
Common::Array<byte> pictureE() {
	BitWriter writer;
	writeHeader(writer, true, false, 8, 1, 1);

	for (int column = 0; column < 8; column++)
		writer.put(1, 1);

	writer.put(0, 1);
	writer.code("000000000");
	writer.align();

	writeGroupHeader(writer, 2);
	for (int row = 2; row < 6; row++) {
		for (int column = 0; column < 8; column++) {
			if (row == 2 && column == 1) {
				const int vectors[1][2] = {{2, 1}};
				writeInter(writer, "1", "11", 0, vectors, 1, nullptr, 0);
			} else if (row == 3 && column == 6) {
				const int vectors[1][2] = {{-2, 3}};
				const Block blocks[1] = {{0, kEventsE, 1}};
				writeInter(writer, "1", "1011", 0, vectors, 1, blocks, 1);
			} else {
				writer.put(1, 1);
			}
		}
	}

	return writer.bytes();
}

/**
 * The second row is named by two groups, one after the other, and the third one
 * by the next.
 */
Common::Array<byte> pictureF() {
	BitWriter writer;
	writeHeader(writer, true, false, 8, 1, 1);

	for (int column = 0; column < 8; column++)
		writer.put(1, 1);

	writeGroupHeader(writer, 1);
	for (int column = 0; column < 8; column++) {
		if (column == 2) {
			const int vectors[1][2] = {{3, -2}};
			writeInter(writer, "1", "11", 0, vectors, 1, nullptr, 0);
		} else {
			writer.put(1, 1);
		}
	}

	writeGroupHeader(writer, 1);
	for (int column = 0; column < 8; column++) {
		if (column == 5) {
			const int vectors[1][2] = {{-4, 2}};
			writeInter(writer, "1", "11", 0, vectors, 1, nullptr, 0);
		} else {
			writer.put(1, 1);
		}
	}

	writeGroupHeader(writer, 2);
	for (int row = 2; row < 6; row++) {
		for (int column = 0; column < 8; column++) {
			if (row == 2 && column == 4) {
				const int vectors[1][2] = {{2, 2}};
				writeInter(writer, "1", "11", 0, vectors, 1, nullptr, 0);
			} else if (row == 4 && column == 1) {
				const int vectors[1][2] = {{-2, 3}};
				writeInter(writer, "1", "11", 0, vectors, 1, nullptr, 0);
			} else {
				writer.put(1, 1);
			}
		}
	}

	return writer.bytes();
}

/**
 * A code that only fills a row, with the bit that says that it is coded before
 * it, then macroblocks that are not coded and ones that are.
 */
Common::Array<byte> pictureG() {
	BitWriter writer;
	writeHeader(writer, true, false, 8, 1, 1);

	for (int row = 0; row < 6; row++) {
		for (int column = 0; column < 8; column++) {
			if ((row == 0 && column == 1) || (row == 3 && column == 4)) {
				writer.put(0, 1);
				writer.code("000000001");
				writer.put(1, 1);
			} else if (row == 0 && column == 2) {
				const int vectors[1][2] = {{3, -2}};
				writeInter(writer, "1", "11", 0, vectors, 1, nullptr, 0);
			} else if (row == 3 && column == 5) {
				const int vectors[1][2] = {{-4, 2}};
				writeInter(writer, "1", "11", 0, vectors, 1, nullptr, 0);
			} else {
				writer.put(1, 1);
			}
		}
	}

	return writer.bytes();
}

Common::String digestOf(const Common::Array<byte> &bytes) {
	Common::MemoryReadStream stream(bytes.data(), bytes.size());
	return Common::computeStreamMD5AsString(stream);
}

Common::String planeDigest(const QuickTime::H263Plane &plane) {
	Common::Array<byte> bytes;
	for (int y = 0; y < plane.height(); y++) {
		for (int x = 0; x < plane.width(); x++)
			bytes.push_back(*plane.at(x, y));
	}

	return digestOf(bytes);
}

/**
 * The md5 of a picture as a PPM, which is how the original engine was asked for
 * its pictures.
 */
Common::String ppmDigest(const Graphics::Surface &surface) {
	Common::Array<byte> bytes;
	const Common::String header = Common::String::format("P6\n%d %d\n255\n", surface.w, surface.h);
	for (uint i = 0; i < header.size(); i++)
		bytes.push_back((byte)header[i]);

	for (int y = 0; y < surface.h; y++) {
		for (int x = 0; x < surface.w; x++) {
			byte red, green, blue;
			surface.format.colorToRGB(surface.getPixel(x, y), red, green, blue);
			bytes.push_back(red);
			bytes.push_back(green);
			bytes.push_back(blue);
		}
	}

	return digestOf(bytes);
}

const QuickTime::Version kReleases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

QuickTime::H263Behaviour behaviourOf(QuickTime::Version version) {
	QuickTime::H263Behaviour behaviour;
	behaviour.border = version >= QuickTime::kVersion4_12 ? 16 : 32;
	behaviour.extendForAdvancedPrediction = version >= QuickTime::kVersion4_12;
	behaviour.edgeVectorLimit = version >= QuickTime::kVersion5_02 ? 32 : (version >= QuickTime::kVersion4_12 ? 30 : 0);
	behaviour.fourVectorsAlways = version != QuickTime::kVersion4_12;
	behaviour.quarterSampleChroma = version >= QuickTime::kVersion5_02;
	behaviour.wholeMacroblockPrediction = version >= QuickTime::kVersion4_12;
	behaviour.strictHeader = version >= QuickTime::kVersion4_12;
	behaviour.wideVectorWrap = version >= QuickTime::kVersion4_12;
	behaviour.keepsQuantizers = version >= QuickTime::kVersion4_12;
	behaviour.sixteenBitBlocks = version >= QuickTime::kVersion5_02;
	behaviour.transposedTransform = version >= QuickTime::kVersion4_12;
	behaviour.byteScanResync = version >= QuickTime::kVersion4_12;
	behaviour.extendsWorkFrame = version < QuickTime::kVersion4_12;
	behaviour.repeatsGroups = version < QuickTime::kVersion4_12;
	return behaviour;
}

QuickTime::H263OutputStyle styleOf(QuickTime::Version version) {
	const uint8 style = version >= QuickTime::kVersion5_02 ? 2 : (version >= QuickTime::kVersion4_12 ? 1 : 0);
	return style == 2 ? QuickTime::kH263Filtered : style == 1 ? QuickTime::kH263Deblocked : QuickTime::kH263ComponentVideo;
}

/**
 * What a picture looks like to the original: the md5 of its three planes, in
 * the order of the releases 3.0, 4.1.2 and 5.02.
 */
struct Planes {
	const char *y[3];
	const char *u[3];
	const char *v[3];
};

const char *const kLumaA3 = "175bc676a70433d4074a9d13b035e55d";
const char *const kLumaA4 = "fa73c37f4f8e4bc6ed4114deaed6c155";
const char *const kChromaUA = "3598bfdc527257b223ea98cc9582c4f1";
const char *const kChromaVA = "fffa25d940693a0ac74de653dcdd6081";

const Planes kPlanesA = {{kLumaA3, kLumaA4, kLumaA4}, {kChromaUA, kChromaUA, kChromaUA}, {kChromaVA, kChromaVA, kChromaVA}};

const Planes kPlanesB = {
	{"7a34c64dcc0ea51523dd9900c322a562", "da7323d07954e2717e5a7c0a5e8a2892", "da7323d07954e2717e5a7c0a5e8a2892"},
	{"32ad1aaad163553b90020aaf47bbee8a", "32ad1aaad163553b90020aaf47bbee8a", "32ad1aaad163553b90020aaf47bbee8a"},
	{"dcd54976b7deb04ce60b09edd37eca9c", "dcd54976b7deb04ce60b09edd37eca9c", "dcd54976b7deb04ce60b09edd37eca9c"}
};

// advanced prediction: 5.02 predicts the chroma with a quarter of the displacement
const Planes kPlanesC = {
	{"69706579dfba2ebce825bb954591f738", "316642f522f0ef5943246668b61e59bb", "316642f522f0ef5943246668b61e59bb"},
	{"6a04c25716e9dc23b0da5abc4ca219ee", "6a04c25716e9dc23b0da5abc4ca219ee", "55cab3906252c78d83f9fd2c530bd2bb"},
	{"8ed398cc52b9e17b056958355bdae5a4", "8ed398cc52b9e17b056958355bdae5a4", "0d14a289a5a0436f39691501565b4a2d"}
};

// vectors out of the picture: 4.1.2 keeps the macroblocks at the edges to 30 half samples
const Planes kPlanesD1 = {
	{"e791a40a6bd662506a0be1114d33ec68", "8b90a4a7f440c01a89a27d4ab1b5d199", "e791a40a6bd662506a0be1114d33ec68"},
	{"c69314a63e7ce236057efc19ec510114", "c69314a63e7ce236057efc19ec510114", "c69314a63e7ce236057efc19ec510114"},
	{"229305b1bece429b448f22f48422a474", "229305b1bece429b448f22f48422a474", "229305b1bece429b448f22f48422a474"}
};

// four vectors without advanced prediction: 4.1.2 refuses the macroblock and takes the rest of the
// picture from the one before
const Planes kPlanesD2 = {
	{"12701e1be89888d5bfa80d071f95cc25", kLumaA4, "7fe207946d95639f7f2a1fc0e87d182b"},
	{"b6a74213f4bef3d562cf91065c466be6", kChromaUA, "b6a74213f4bef3d562cf91065c466be6"},
	{"3ebde887bda4529bd32a3306a3b9562a", kChromaVA, "3ebde887bda4529bd32a3306a3b9562a"}
};

// a damaged group: 3.0 finds the next one, 4.1.2 and 5.02 look for it where its code is not
const Planes kPlanesE = {
	{"75c54dbffdeb2164d17142e1c1a7f602", kLumaA4, kLumaA4},
	{"898ed8077727a8cdb25413b4288f8f19", kChromaUA, kChromaUA},
	{"961e91f4ebd046afaf32d85e1c890b97", kChromaVA, kChromaVA}
};

// a group that names a row that is done: 3.0 decodes the row again, the later releases look for the
// next group where it is not
const Planes kPlanesF = {
	{"621d37e8fc67316cec321d0045294078", "10c4ba8b92e975312737898b2478429b", "10c4ba8b92e975312737898b2478429b"},
	{"e69d09f21bf65dc2bbae14e6625d26f8", "5522cb2efeb00905bf17933e36ab481e", "5522cb2efeb00905bf17933e36ab481e"},
	{"3858a1e765fc3f98af848d2c60e1eba5", "0bec4f3c2b23c7445fa1b86c99998d45", "0bec4f3c2b23c7445fa1b86c99998d45"}
};

// a code that fills a row: the flags of the macroblocks behind it are one place further on, which
// the later releases show
const Planes kPlanesG = {
	{"592c829ae0b3f7fd8393b2555e821d00", "137c5e847699546317ae90b1ef07ea0f", "137c5e847699546317ae90b1ef07ea0f"},
	{"b2a72fab4ef6e6438151d6a2f8bb47a8", "b2a72fab4ef6e6438151d6a2f8bb47a8", "b2a72fab4ef6e6438151d6a2f8bb47a8"},
	{"2fc045da399d31ce7c4643ccd98ffd4e", "2fc045da399d31ce7c4643ccd98ffd4e", "2fc045da399d31ce7c4643ccd98ffd4e"}
};

/**
 * The md5 of the picture as red, green and blue: drawn whole, and drawn after a
 * picture that was drawn too.
 */
struct Converted {
	const char *whole[3];
	const char *after[3];
};

const char *const kRgbA3 = "92dbd03e5966c7d91bbf2aff0340b557";
const char *const kRgbA4 = "f71246f895d52b2cf39358c0c8a7286a";

const Converted kRgbB = {
	{"af699ebb4084335931644f542c734e2b", "ad0828f49f8264bc1c44e6f3655e4d6d", "ad0828f49f8264bc1c44e6f3655e4d6d"},
	{"af699ebb4084335931644f542c734e2b", "30de9ff028bdcaa3440bc98e5448e815", "30de9ff028bdcaa3440bc98e5448e815"}
};

const Converted kRgbC = {
	{"17056e99b45bd08b2c1c2230b1a08c2e", "311a937640814cd5a07945320c34ef59", "9428e197e328a929f6c90c2b2f3690a2"},
	{"17056e99b45bd08b2c1c2230b1a08c2e", "326ee0f40945cd2e76abdc53d028bf78", "dd1fff2e2829044b42fc2d9e77696569"}
};

const Converted kRgbD1 = {
	{"c591377b80f578e244db451bd2b42b0c", "94304b81b39ef9b19177d11a6f9d9918", "c74d10db9cc17129647527fcbcf94748"},
	{"c591377b80f578e244db451bd2b42b0c", "8a765c0e9de1bd22a062731fe468fc16", "7334236459b96e4bda4d0244c9980a83"}
};

const Converted kRgbD2 = {
	{"29f8d7087e2e1d1e07be062f1676683e", kRgbA4, "72a4ee03035829670b3c8d4363891b93"},
	{"29f8d7087e2e1d1e07be062f1676683e", kRgbA4, "00547c84a4c23991a31dceb662ee499e"}
};

const Converted kRgbE = {
	{"6b6ff2d2a98287354e7fa9c081149042", kRgbA4, kRgbA4},
	{"6b6ff2d2a98287354e7fa9c081149042", kRgbA4, kRgbA4}
};

const Converted kRgbF = {
	{"870687051850deb430ddca0190a6b98a", "04d80b19e52b4273ce47dea98fd38239", "04d80b19e52b4273ce47dea98fd38239"},
	{"870687051850deb430ddca0190a6b98a", "d52f614f20a189ef6d63b3cb92b3082f", "d52f614f20a189ef6d63b3cb92b3082f"}
};

const Converted kRgbG = {
	{"1656e7aba39a39fd82965fb1e5e6cd60", "026ecc27cbdaa9a80bdbc6f935b2bdfa", "026ecc27cbdaa9a80bdbc6f935b2bdfa"},
	{"1656e7aba39a39fd82965fb1e5e6cd60", "a4e6d705ec5bca68530de5c1f932f82f", "a4e6d705ec5bca68530de5c1f932f82f"}
};

/**
 * The pictures of the original for the sequence of the pictures A, B, G, C and F: when every frame
 * is drawn in turn, as a player does, and the picture of each frame when only that one is drawn and
 * the ones before it are only decoded, as after a seek. The later releases differ: a picture that
 * follows a picture that was drawn converts only the blocks that it changed.
 */
struct Sequence {
	const char *playback[5];
	const char *seek[5];
};

const Sequence kSequences[3] = {
	{{"92dbd03e5966c7d91bbf2aff0340b557", "af699ebb4084335931644f542c734e2b", "166892f5fe3f9809eb1b5f83db1992dc", "cf0aee78ece31f0886e6090d28b4e1eb",
		"67ec27e18501a3f9d97dc365f12f631c"},
	 {"92dbd03e5966c7d91bbf2aff0340b557", "af699ebb4084335931644f542c734e2b", "166892f5fe3f9809eb1b5f83db1992dc", "cf0aee78ece31f0886e6090d28b4e1eb",
		"67ec27e18501a3f9d97dc365f12f631c"}},
	{{"f71246f895d52b2cf39358c0c8a7286a", "30de9ff028bdcaa3440bc98e5448e815", "7ff05dc7ea769b3db4e7077c65635bb0", "131e8d2f9ec95a6262277df23cde4fbb",
		"d3376f3d1e329b22a2bf8c6cf1c00566"},
	 {"f71246f895d52b2cf39358c0c8a7286a", "ad0828f49f8264bc1c44e6f3655e4d6d", "2cd853c0bf383ce81baef25f8097ae86", "2d4b8e919febf1029d3ab9b5fa6024e8",
		"22aa49ce1fc5c5f117c7d896f6a1e7de"}},
	{{"f71246f895d52b2cf39358c0c8a7286a", "30de9ff028bdcaa3440bc98e5448e815", "7ff05dc7ea769b3db4e7077c65635bb0", "315c0692a9b42752bed12d2236dca41e",
		"c8e0d1bdd0fab6bdf080039f8e7ac7eb"},
	 {"f71246f895d52b2cf39358c0c8a7286a", "ad0828f49f8264bc1c44e6f3655e4d6d", "2cd853c0bf383ce81baef25f8097ae86", "94c8a8815c265498ca99f1b18ad7362c",
		"783f57227b979482202689ff26cf4fc7"}}
};

/**
 * The pictures of the original for the frames that follow a seek that showed the frame 2 of the
 * sequence (the frames 3 and 4) or the frame 3 (the frame 4). The frame that the seek shows is
 * converted whole and the ones after it change what they changed, so they depend on how the seek
 * began: the later releases show another picture of the frame 4 after a seek to the frame 3 than
 * after a seek to the frame 2.
 */
struct SeekAndPlay {
	const char *afterSecond[2];
	const char *afterThird;
};

const SeekAndPlay kSeeksAndPlays[3] = {
	{{"cf0aee78ece31f0886e6090d28b4e1eb", "67ec27e18501a3f9d97dc365f12f631c"}, "67ec27e18501a3f9d97dc365f12f631c"},
	{{"35666a28a027d533653f2a97e751fb5e", "e4dd0d4a81e70ee398b8b00a99841c0c"}, "c0da354662640e6666f58455d1ddc5ea"},
	{{"d02f1a54bc4a57dae128456984fe8f71", "a40a818db5c79d87f3ee520c3c222288"}, "32cdc9dd1e8195b55f45d7511704eebd"}
};

/**
 * The pictures of the sequence through a codec, as a player asks for them: a frame that is drawn
 * has a bitmap type, one that is only decoded has none. The picture of every frame that is drawn
 * goes to the list, an empty text stands for the others.
 */
inline void playSequence(QuickTime::Version version, const char *drawn, Common::Array<Common::String> &digests) {
	const Common::Array<byte> frames[5] = {pictureA(), pictureB(), pictureG(), pictureC(), pictureF()};
	QuickTime::CodecProfile profile;
	memset(&profile, 0, sizeof(profile));
	Common::ScopedPtr<Image::Codec> codec(QuickTime::createH263Codec(profile, 128, 96, 24, version));
	QuickTime::QtCodec *qt = static_cast<QuickTime::QtCodec *>(codec.get());
	for (uint i = 0; i < 5; i++) {
		qt->setOutput(QuickTime::kOutputRaw, drawn[i] == '1' ? (uint8)QuickTime::kBitmapArgb32 : 0);
		Common::MemoryReadStream stream(frames[i].data(), frames[i].size());
		const Graphics::Surface *surface = codec->decodeFrame(stream);
		digests.push_back(surface && drawn[i] == '1' ? ppmDigest(*surface) : Common::String());
	}
}

/**
 * A stream of the bits that a text names, for the tables of codes: the code,
 * then zeros.
 */
Common::Array<byte> bitsOf(const char *text) {
	BitWriter writer;
	writer.code(text);
	writer.put(0, 32);
	return writer.bytes();
}


// The samples that the original made of the blocks of the first macroblock of the first picture, a
// row after the other. The third block is the one that the later releases transform column first.
const int kBlock0[64] = {
	106, 103,  99,  97,  96,  97, 100, 102,
	108, 105, 101,  97,  95,  96,  98, 100,
	111, 108, 103,  98,  95,  94,  95,  96,
	116, 112, 105,  99,  94,  91,  91,  91,
	121, 117, 108, 100,  93,  88,  87,  86,
	126, 121, 111, 101,  92,  86,  82,  81,
	130, 124, 113, 101,  91,  84,  79,  77,
	132, 126, 114, 102,  91,  82,  78,  75
};

const int kBlock1Row[8] = {185, 176, 160, 139, 117, 96, 80, 71};

const int kBlock2RowsFirst[64] = {
	 65,  63,  59,  55,  50,  45,  42,  40,
	 75,  74,  73,  71,  69,  67,  66,  65,
	 65,  65,  67,  69,  71,  73,  74,  75,
	 40,  42,  45,  50,  55,  59,  63,  65,
	 40,  42,  45,  50,  55,  59,  63,  65,
	 65,  65,  67,  69,  71,  73,  74,  75,
	 75,  74,  73,  71,  69,  67,  66,  65,
	 65,  63,  59,  55,  50,  45,  42,  40
};

const int kBlock2ColumnsFirst[64] = {
	 65,  63,  59,  55,  50,  45,  42,  40,
	 75,  74,  73,  71,  69,  67,  65,  65,
	 65,  66,  67,  69,  71,  73,  74,  75,
	 40,  42,  45,  50,  55,  59,  63,  65,
	 40,  42,  45,  50,  55,  59,  63,  65,
	 65,  66,  67,  69,  71,  73,  74,  75,
	 75,  74,  73,  71,  69,  67,  65,  65,
	 65,  63,  59,  55,  50,  45,  42,  40
};

const int kBlock3[64] = {
	128, 127, 129, 127, 129, 127, 129, 128,
	127, 130, 125, 131, 125, 131, 126, 129,
	129, 125, 132, 123, 133, 124, 131, 127,
	127, 131, 123, 134, 122, 133, 125, 129,
	129, 125, 133, 122, 134, 123, 131, 127,
	127, 131, 124, 133, 123, 132, 125, 129,
	129, 126, 131, 125, 131, 125, 130, 127,
	128, 129, 127, 129, 127, 129, 127, 128
};

const int kChromaRow[8] = {179, 183, 188, 196, 204, 212, 217, 221};

// the block of the third macroblock of the fourth row of the second picture, whose vector is a
// whole number of samples and whose block has a level at the lowest frequency and one below it: the
// first six columns are the reference (137) with the residual, the last two come from the
// macroblock beside
const int kResidualLeft[8] = {137, 138, 140, 143, 145, 148, 150, 151};
const int kResidualRight[8] = {130, 131, 133, 136, 138, 141, 143, 144};

} // End of namespace QuickTimeCodec6H263Test

class QuickTimeCodec6H263TestSuite : public CxxTest::TestSuite {
	static Common::String described(const char *what, int release, const Common::String &digest) {
		return Common::String::format("%s with the release %d: %s", what, release, digest.c_str());
	}

	// The three planes of what the decoder has, against the md5 of the ones of the original
	static void checkPlanes(const QuickTime::H263Decoder &decoder, const QuickTimeCodec6H263Test::Planes &expected, int release, const char *what) {
		using namespace QuickTimeCodec6H263Test;
		const QuickTime::H263Frame &picture = decoder.picture();
		TS_ASSERT_EQUALS(described(what, release, planeDigest(picture.plane[0])), described(what, release, expected.y[release]));
		TS_ASSERT_EQUALS(described(what, release, planeDigest(picture.plane[1])), described(what, release, expected.u[release]));
		TS_ASSERT_EQUALS(described(what, release, planeDigest(picture.plane[2])), described(what, release, expected.v[release]));
	}

	// One of the predicted pictures of the original, after the first one
	static void checkPredicted(const Common::Array<byte> &picture, const QuickTimeCodec6H263Test::Planes &expected, const char *what) {
		using namespace QuickTimeCodec6H263Test;
		const Common::Array<byte> first = pictureA();
		for (int release = 0; release < 3; release++) {
			QuickTime::H263Decoder decoder(128, 96, behaviourOf(kReleases[release]));
			TS_ASSERT(decoder.decodeFrame(first.data(), first.size()));
			TS_ASSERT(decoder.decodeFrame(picture.data(), picture.size()));
			checkPlanes(decoder, expected, release, what);
		}
	}

	// The picture as red, green and blue, whole and after a picture that was shown
	static void checkConverted(const Common::Array<byte> &picture, const QuickTimeCodec6H263Test::Converted &expected, const char *what) {
		using namespace QuickTimeCodec6H263Test;
		const Common::Array<byte> first = pictureA();
		for (int release = 0; release < 3; release++) {
			QuickTime::H263Decoder decoder(128, 96, behaviourOf(kReleases[release]));
			QuickTime::H263Output output(styleOf(kReleases[release]), 128, 96);
			TS_ASSERT(decoder.decodeFrame(first.data(), first.size()));
			output.update(decoder, true);
			TS_ASSERT(decoder.decodeFrame(picture.data(), picture.size()));
			output.update(decoder, false);
			TS_ASSERT_EQUALS(described(what, release, ppmDigest(output.surface())), described(what, release, expected.after[release]));
			output.update(decoder, true);
			TS_ASSERT_EQUALS(described(what, release, ppmDigest(output.surface())), described(what, release, expected.whole[release]));
		}
	}

	// The pictures through the codec of the built-in set, as a player asks for them
	static void checkCodec(const Common::Array<byte> &picture, const QuickTimeCodec6H263Test::Converted &expected, const char *what) {
		using namespace QuickTimeCodec6H263Test;
		const Common::Array<byte> first = pictureA();
		for (int release = 0; release < 3; release++) {
			QuickTime::CodecProfile profile;
			memset(&profile, 0, sizeof(profile));
			const QuickTime::Version version = kReleases[release];

			// the picture is drawn, and the one before it was drawn too
			{
				Common::ScopedPtr<Image::Codec> codec(QuickTime::createH263Codec(profile, 128, 96, 24, version));
				QuickTime::QtCodec *qt = static_cast<QuickTime::QtCodec *>(codec.get());
				qt->setOutput(QuickTime::kOutputRaw, QuickTime::kBitmapArgb32);
				Common::MemoryReadStream one(first.data(), first.size());
				const Graphics::Surface *surface = codec->decodeFrame(one);
				TS_ASSERT(surface != nullptr);
				Common::MemoryReadStream two(picture.data(), picture.size());
				surface = codec->decodeFrame(two);
				TS_ASSERT(surface != nullptr);
				if (surface)
					TS_ASSERT_EQUALS(described(what, release, ppmDigest(*surface)), described(what, release, expected.after[release]));
			}

			// the picture before it was only decoded
			{
				Common::ScopedPtr<Image::Codec> codec(QuickTime::createH263Codec(profile, 128, 96, 24, version));
				QuickTime::QtCodec *qt = static_cast<QuickTime::QtCodec *>(codec.get());
				qt->setOutput(QuickTime::kOutputRaw, 0);
				Common::MemoryReadStream one(first.data(), first.size());
				codec->decodeFrame(one);
				qt->setOutput(QuickTime::kOutputRaw, QuickTime::kBitmapArgb32);
				Common::MemoryReadStream two(picture.data(), picture.size());
				const Graphics::Surface *surface = codec->decodeFrame(two);
				TS_ASSERT(surface != nullptr);
				if (surface)
					TS_ASSERT_EQUALS(described(what, release, ppmDigest(*surface)), described(what, release, expected.whole[release]));
			}
		}
	}

public:
	void test_the_bit_reader_reads_the_most_significant_bit_first() {
		const byte data[8] = {0xA5, 0x3C, 0xFF, 0x00, 0x80, 0x00, 0x00, 0x00};
		QuickTime::H263Bits bits;
		bits.reset(data, sizeof(data));

		TS_ASSERT_EQUALS(bits.get(1), 1u);
		TS_ASSERT_EQUALS(bits.get(3), 2u);
		TS_ASSERT_EQUALS(bits.position(), 4u);
		TS_ASSERT_EQUALS(bits.bitsToByte(), 4u);
		TS_ASSERT_EQUALS(bits.get(4), 5u);
		TS_ASSERT_EQUALS(bits.bitsToByte(), 0u);

		// a look does not move the position
		TS_ASSERT_EQUALS(bits.peek(4), 3u);
		TS_ASSERT_EQUALS(bits.position(), 8u);
		TS_ASSERT_EQUALS(bits.get(8), 0x3Cu);

		// more than eight bits, across the bytes
		TS_ASSERT_EQUALS(bits.get(12), 0xFF0u);
		TS_ASSERT_EQUALS(bits.get(17), 0x1000u);
		TS_ASSERT_EQUALS(bits.position(), 45u);
	}

	void test_the_bit_reader_reads_zeros_after_the_data_and_goes_back() {
		const byte data[5] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
		QuickTime::H263Bits bits;
		bits.reset(data, sizeof(data));

		// the limit is the end of the last word that the data reaches into: 5 bytes are 2 words
		TS_ASSERT_EQUALS(bits.limit(), 64u);
		TS_ASSERT(!bits.atEnd());
		TS_ASSERT_EQUALS(bits.get(24), 0xFFFFFFu);
		TS_ASSERT_EQUALS(bits.get(24), 0xFFFF00u);
		TS_ASSERT_EQUALS(bits.position(), 48u);
		TS_ASSERT_EQUALS(bits.get(16), 0u);
		TS_ASSERT(bits.atEnd());

		// the position goes back, and not before the start
		bits.unget(20);
		TS_ASSERT_EQUALS(bits.position(), 44u);
		bits.unget(100);
		TS_ASSERT_EQUALS(bits.position(), 0u);
		bits.skip(3);
		TS_ASSERT_EQUALS(bits.bitsToByte(), 5u);
		TS_ASSERT_EQUALS(bits.get(5), 31u);
	}

	void test_the_codes_of_the_macroblock_types_are_read() {
		using namespace QuickTimeCodec6H263Test;
		QuickTime::H263Tables tables;

		// the value of a code of a picture that is not predicted is the chroma pattern, with 4
		// added for the type with a change of the quantizer; the code of 9 bits is the one that
		// fills up a row
		static const struct {
			const char *bits;
			int value;
		} intra[] = {{"1", 0}, {"001", 1}, {"010", 2}, {"011", 3}, {"0001", 4}, {"000001", 5}, {"000010", 6}, {"000011", 7}, {"000000001", 8}};
		for (uint i = 0; i < ARRAYSIZE(intra); i++) {
			const Common::Array<byte> data = bitsOf(intra[i].bits);
			QuickTime::H263Bits bits;
			bits.reset(data.data(), data.size());
			TS_ASSERT_EQUALS(tables.intraMacroblock.read(bits), intra[i].value);
			TS_ASSERT_EQUALS(bits.position(), (uint32)strlen(intra[i].bits));
		}

		// in a predicted picture the value is 4 times the type of the macroblock and the chroma
		// pattern
		static const struct {
			const char *bits;
			int value;
		} inter[] = {{"1", 0}, {"010", 8}, {"011", 4}, {"0010", 2}, {"0011", 1}, {"00011", 12}, {"000100", 16}, {"000101", 3}, {"0000011", 15},
			{"0000100", 10}, {"0000101", 9}, {"0000110", 6}, {"0000111", 5}, {"00000011", 14}, {"00000100", 13}, {"00000101", 11}, {"000000001", 20},
			{"000000010", 19}, {"000000011", 18}, {"000000100", 17}, {"000000101", 7}};
		for (uint i = 0; i < ARRAYSIZE(inter); i++) {
			const Common::Array<byte> data = bitsOf(inter[i].bits);
			QuickTime::H263Bits bits;
			bits.reset(data.data(), data.size());
			TS_ASSERT_EQUALS(tables.interMacroblock.read(bits), inter[i].value);
			TS_ASSERT_EQUALS(bits.position(), (uint32)strlen(inter[i].bits));
		}

		// bits that are no code: the bits that were looked at are read all the same, 9 of them in
		// both tables
		static const char *const notCodes[] = {"000000000", "000000010", "000000111"};
		for (uint i = 0; i < ARRAYSIZE(notCodes); i++) {
			const Common::Array<byte> nothing = bitsOf(notCodes[i]);
			QuickTime::H263Bits bits;
			bits.reset(nothing.data(), nothing.size());
			TS_ASSERT_EQUALS(tables.intraMacroblock.read(bits), (int)QuickTime::H263Vlc::kInvalid);
			TS_ASSERT_EQUALS(bits.position(), 9u);
		}

		const Common::Array<byte> nothing = bitsOf("000000000");
		QuickTime::H263Bits bits;
		bits.reset(nothing.data(), nothing.size());
		TS_ASSERT_EQUALS(tables.interMacroblock.read(bits), (int)QuickTime::H263Vlc::kInvalid);
		TS_ASSERT_EQUALS(bits.position(), 9u);
	}

	void test_the_codes_of_the_luma_pattern_and_of_the_vector_differences_are_read() {
		using namespace QuickTimeCodec6H263Test;
		QuickTime::H263Tables tables;

		static const struct {
			const char *bits;
			int value;
		} pattern[] = {{"11", 15}, {"0011", 0}, {"0100", 12}, {"0101", 10}, {"0110", 14}, {"0111", 5}, {"1000", 13}, {"1001", 3}, {"1010", 11},
			{"1011", 7}, {"00010", 8}, {"00011", 4}, {"00100", 2}, {"00101", 1}, {"000010", 6}, {"000011", 9}};
		for (uint i = 0; i < ARRAYSIZE(pattern); i++) {
			const Common::Array<byte> data = bitsOf(pattern[i].bits);
			QuickTime::H263Bits bits;
			bits.reset(data.data(), data.size());
			TS_ASSERT_EQUALS(tables.lumaPattern.read(bits), pattern[i].value);
			TS_ASSERT_EQUALS(bits.position(), (uint32)strlen(pattern[i].bits));
		}

		// the 64 codes of the differences of a vector component, by the difference modulo 64: 0 is
		// one bit, a half sample more or less is three
		static const char *const vectors[64] = {
			"1", "010", "0010", "00010", "0000110", "00001010", "00001000", "00000110", "0000010110", "0000010100", "0000010010", "00000100010",
			"00000100000", "00000011110", "00000011100", "00000011010", "00000011000", "00000010110", "00000010100", "00000010010", "00000010000",
			"00000001110", "00000001100", "00000001010", "00000001000", "000000001110", "000000001100", "000000001010", "000000001000", "000000000110",
			"000000000100", "0000000000110", "0000000000101", "0000000000111", "000000000101", "000000000111", "000000001001", "000000001011", "000000001101",
			"000000001111", "00000001001", "00000001011", "00000001101", "00000001111", "00000010001", "00000010011", "00000010101", "00000010111",
			"00000011001", "00000011011", "00000011101", "00000011111", "00000100001", "00000100011", "0000010011", "0000010101", "0000010111", "00000111",
			"00001001", "00001011", "0000111", "00011", "0011", "011"
		};
		for (int i = 0; i < 64; i++) {
			const Common::Array<byte> data = bitsOf(vectors[i]);
			QuickTime::H263Bits bits;
			bits.reset(data.data(), data.size());
			TS_ASSERT_EQUALS(tables.motionVector.read(bits), i);
			TS_ASSERT_EQUALS(bits.position(), (uint32)strlen(vectors[i]));
		}

		// the bits that are no code are read: 6 for the luma pattern, 12 or 13 for a vector
		const Common::Array<byte> noPattern = bitsOf("000001");
		QuickTime::H263Bits patternBits;
		patternBits.reset(noPattern.data(), noPattern.size());
		TS_ASSERT_EQUALS(tables.lumaPattern.read(patternBits), (int)QuickTime::H263Vlc::kInvalid);
		TS_ASSERT_EQUALS(patternBits.position(), 6u);

		static const struct {
			const char *bits;
			uint32 length;
		} noVector[] = {{"0000000000000", 12}, {"0000000000010", 12}, {"0000000000100", 13}};
		for (uint i = 0; i < ARRAYSIZE(noVector); i++) {
			const Common::Array<byte> data = bitsOf(noVector[i].bits);
			QuickTime::H263Bits bits;
			bits.reset(data.data(), data.size());
			TS_ASSERT_EQUALS(tables.motionVector.read(bits), (int)QuickTime::H263Vlc::kInvalid);
			TS_ASSERT_EQUALS(bits.position(), noVector[i].length);
		}
	}

	void test_the_codes_of_the_coefficients_are_read_with_run_level_sign_and_escape() {
		using namespace QuickTimeCodec6H263Test;
		QuickTime::H263Tables tables;

		// a code of the standard, then the sign bit: 1 is a negative level
		static const struct {
			const char *bits;
			bool last;
			int run;
			int level;
		} codes[] = {
			{"100", false, 0, 1}, {"101", false, 0, -1}, {"11110", false, 0, 2}, {"01111", true, 0, -1}, {"1100", false, 1, 1},
			{"000111111", false, 0, -5}, {"00000011100", false, 2, 3}, {"000011001" "1", true, 0, -2},
			// the escape code, the flag of the last coefficient, a run of 6 bits and a level of 8
			// bits
			{"0000011" "1" "000101" "11111110", true, 5, -2}, {"0000011" "0" "111110" "00010100", false, 62, 20}
		};
		for (uint i = 0; i < ARRAYSIZE(codes); i++) {
			const Common::Array<byte> data = bitsOf(codes[i].bits);
			QuickTime::H263Bits bits;
			bits.reset(data.data(), data.size());
			QuickTime::H263Coefficient coefficient;
			TS_ASSERT(tables.coefficient.read(bits, coefficient));
			TS_ASSERT_EQUALS(coefficient.last, codes[i].last);
			TS_ASSERT_EQUALS(coefficient.run, codes[i].run);
			TS_ASSERT_EQUALS(coefficient.level, codes[i].level);
			TS_ASSERT_EQUALS(bits.position(), (uint32)strlen(codes[i].bits));
		}

		// no code starts with that many zeros, and the 13 bits that were looked at are read
		const Common::Array<byte> nothing = bitsOf("0000000000000");
		QuickTime::H263Bits bits;
		bits.reset(nothing.data(), nothing.size());
		QuickTime::H263Coefficient coefficient;
		TS_ASSERT(!tables.coefficient.read(bits, coefficient));
		TS_ASSERT_EQUALS(bits.position(), 13u);
	}

	void test_levels_are_turned_into_the_values_of_the_transform() {
		QuickTime::H263Tables tables;

		// the reconstruction level is (2 |level| + 1) times the quantizer, less one for an even
		// quantizer, with the sign of the level: 15 for the level 1 at the quantizer 5; the tables
		// hold it times 256 and times 256 over the root of 2, rounded away from zero
		TS_ASSERT_EQUALS(tables.fullLevel(5, 1), 3840);
		TS_ASSERT_EQUALS(tables.fullLevel(5, -1), -3840);
		TS_ASSERT_EQUALS(tables.halfLevel(5, 1), 2715);
		TS_ASSERT_EQUALS(tables.halfLevel(5, -1), -2715);

		// 19 for the level 2 at the quantizer 4, 27 for -3
		TS_ASSERT_EQUALS(tables.fullLevel(4, 2), 4864);
		TS_ASSERT_EQUALS(tables.halfLevel(4, 2), 3439);
		TS_ASSERT_EQUALS(tables.fullLevel(4, -3), -6912);
		TS_ASSERT_EQUALS(tables.halfLevel(4, -3), -4888);

		TS_ASSERT_EQUALS(tables.fullLevel(31, 127), 2023680);
		TS_ASSERT_EQUALS(tables.halfLevel(31, 127), 1430958);
		TS_ASSERT_EQUALS(tables.fullLevel(7, 0), 0);
		TS_ASSERT_EQUALS(tables.halfLevel(7, 0), 0);
	}

	void test_a_block_with_one_level_is_one_value() {
		int32 samples[64];

		// a block that is not predicted has the level of its DC as every sample
		QuickTime::H263Transform::dcOnly(100, 8, true, samples);
		for (int i = 0; i < 64; i++)
			TS_ASSERT_EQUALS(samples[i], 100);

		// the others have the reconstruction level over 8, rounded on its size: (3 * 5 + 4) >> 3
		// and (5 * 4 - 1 + 4) >> 3, then (255 * 31 + 4) >> 3
		QuickTime::H263Transform::dcOnly(1, 5, false, samples);
		TS_ASSERT_EQUALS(samples[0], 2);
		TS_ASSERT_EQUALS(samples[63], 2);
		QuickTime::H263Transform::dcOnly(-1, 5, false, samples);
		TS_ASSERT_EQUALS(samples[17], -2);
		QuickTime::H263Transform::dcOnly(2, 4, false, samples);
		TS_ASSERT_EQUALS(samples[5], 2);
		QuickTime::H263Transform::dcOnly(127, 31, false, samples);
		TS_ASSERT_EQUALS(samples[40], 988);
		QuickTime::H263Transform::dcOnly(-127, 31, false, samples);
		TS_ASSERT_EQUALS(samples[40], -988);
		QuickTime::H263Transform::dcOnly(0, 31, false, samples);
		TS_ASSERT_EQUALS(samples[40], 0);
	}

	void test_the_transform_gives_the_samples_of_the_original() {
		using namespace QuickTimeCodec6H263Test;
		QuickTime::H263Tables tables;
		int32 samples[64];
		int16 levels[64];

		// the first block: the level of the DC 100 and three coefficients at the quantizer 8
		memset(levels, 0, sizeof(levels));
		levels[0] = 100;
		levels[1] = 5;
		levels[9] = -3;
		levels[2] = 1;
		for (int columns = 0; columns < 2; columns++) {
			QuickTime::H263Transform::inverse(tables, levels, 8, true, samples, columns != 0);
			for (int i = 0; i < 64; i++)
				TS_ASSERT_EQUALS(samples[i], kBlock0[i]);
		}

		// a block with a single frequency across: every row is the same
		memset(levels, 0, sizeof(levels));
		levels[0] = 128;
		levels[1] = 20;
		QuickTime::H263Transform::inverse(tables, levels, 8, true, samples, false);
		for (int i = 0; i < 64; i++)
			TS_ASSERT_EQUALS(samples[i], kBlock1Row[i & 7]);

		memset(levels, 0, sizeof(levels));
		levels[0] = 200;
		levels[1] = -7;
		QuickTime::H263Transform::inverse(tables, levels, 8, true, samples, false);
		for (int i = 0; i < 64; i++)
			TS_ASSERT_EQUALS(samples[i], kChromaRow[i & 7]);

		// the highest frequency in both directions
		memset(levels, 0, sizeof(levels));
		levels[0] = 128;
		levels[63] = 1;
		QuickTime::H263Transform::inverse(tables, levels, 8, true, samples, false);
		for (int i = 0; i < 64; i++)
			TS_ASSERT_EQUALS(samples[i], kBlock3[i]);

		// the order of the two passes changes some of the samples of a block
		memset(levels, 0, sizeof(levels));
		levels[0] = 61;
		levels[17] = 3;
		levels[32] = -4;
		QuickTime::H263Transform::inverse(tables, levels, 8, true, samples, false);
		for (int i = 0; i < 64; i++)
			TS_ASSERT_EQUALS(samples[i], kBlock2RowsFirst[i]);

		QuickTime::H263Transform::inverse(tables, levels, 8, true, samples, true);
		for (int i = 0; i < 64; i++)
			TS_ASSERT_EQUALS(samples[i], kBlock2ColumnsFirst[i]);
	}

	void test_the_pictures_are_the_streams_that_the_original_was_given() {
		using namespace QuickTimeCodec6H263Test;
		TS_ASSERT_EQUALS(pictureA().size(), 342u);
		TS_ASSERT_EQUALS(digestOf(pictureA()), "c95524f3533e2ec81da7b88512a4a4c7");
		TS_ASSERT_EQUALS(pictureB().size(), 21u);
		TS_ASSERT_EQUALS(digestOf(pictureB()), "87afee51552b083a76fe4011ed0449c3");
		TS_ASSERT_EQUALS(pictureC().size(), 18u);
		TS_ASSERT_EQUALS(digestOf(pictureC()), "733c880c75e7f1f19c72e4f44a29ac16");
		TS_ASSERT_EQUALS(pictureD1().size(), 22u);
		TS_ASSERT_EQUALS(digestOf(pictureD1()), "2c1965d9c55b034baf4297d05a93ae20");
		TS_ASSERT_EQUALS(pictureD2().size(), 18u);
		TS_ASSERT_EQUALS(digestOf(pictureD2()), "c48563bd5b5e7abc307cfed19b848149");
		TS_ASSERT_EQUALS(pictureE().size(), 21u);
		TS_ASSERT_EQUALS(digestOf(pictureE()), "c429acd5fc815df08bf7b9868a32ce94");
		TS_ASSERT_EQUALS(pictureF().size(), 33u);
		TS_ASSERT_EQUALS(digestOf(pictureF()), "e2256022d060073cc410043c22741f10");
		TS_ASSERT_EQUALS(pictureG().size(), 18u);
		TS_ASSERT_EQUALS(digestOf(pictureG()), "e0dadb44d30e68327174ccdf478d0070");
	}

	void test_a_picture_without_prediction_is_decoded_like_the_original() {
		using namespace QuickTimeCodec6H263Test;
		const Common::Array<byte> picture = pictureA();
		for (int release = 0; release < 3; release++) {
			QuickTime::H263Decoder decoder(128, 96, behaviourOf(kReleases[release]));
			TS_ASSERT(!decoder.hasPicture());
			TS_ASSERT(decoder.decodeFrame(picture.data(), picture.size()));
			TS_ASSERT(decoder.hasPicture());
			checkPlanes(decoder, kPlanesA, release, "the first picture");

			const QuickTime::H263Frame &frame = decoder.picture();
			const QuickTime::H263Plane &luma = frame.plane[0];

			// the first macroblock: the blocks that have coefficients, and the one that has the
			// level 255, which stands for 128
			const int *block2 = release == 0 ? kBlock2RowsFirst : kBlock2ColumnsFirst;
			for (int y = 0; y < 8; y++) {
				for (int x = 0; x < 8; x++) {
					TS_ASSERT_EQUALS((int)*luma.at(x, y), kBlock0[y * 8 + x]);
					TS_ASSERT_EQUALS((int)*luma.at(8 + x, y), kBlock1Row[x]);
					TS_ASSERT_EQUALS((int)*luma.at(x, 8 + y), block2[y * 8 + x]);
					TS_ASSERT_EQUALS((int)*luma.at(8 + x, 8 + y), kBlock3[y * 8 + x]);
					TS_ASSERT_EQUALS((int)*frame.plane[1].at(x, y), kChromaRow[x]);
					TS_ASSERT_EQUALS((int)*frame.plane[2].at(x, y), 30);
				}
			}

			// the second macroblock has the levels 43, 53, 63 and 73 for its luma blocks, 102 and
			// 158 for its chroma: they are the samples
			TS_ASSERT_EQUALS((int)*luma.at(16, 0), 43);
			TS_ASSERT_EQUALS((int)*luma.at(31, 7), 53);
			TS_ASSERT_EQUALS((int)*luma.at(16, 15), 63);
			TS_ASSERT_EQUALS((int)*luma.at(31, 15), 73);
			TS_ASSERT_EQUALS((int)*frame.plane[1].at(8, 0), 102);
			TS_ASSERT_EQUALS((int)*frame.plane[2].at(15, 7), 158);
		}
	}

	void test_a_predicted_picture_is_decoded_like_the_original() {
		using namespace QuickTimeCodec6H263Test;
		const Common::Array<byte> first = pictureA();
		const Common::Array<byte> picture = pictureB();
		checkPredicted(picture, kPlanesB, "the predicted picture");

		for (int release = 0; release < 3; release++) {
			QuickTime::H263Decoder decoder(128, 96, behaviourOf(kReleases[release]));
			TS_ASSERT(decoder.decodeFrame(first.data(), first.size()));
			TS_ASSERT(decoder.decodeFrame(picture.data(), picture.size()));
			const QuickTime::H263Plane &luma = decoder.picture().plane[0];

			// a vector of 1.5 samples across and one sample up, from the blocks of the macroblock
			// above (63 and 73) and of the macroblock itself (67 and 77): the mean of two samples,
			// rounded up
			TS_ASSERT_EQUALS((int)*luma.at(22, 16), (63 + 73 + 1) / 2);
			TS_ASSERT_EQUALS((int)*luma.at(22, 24), (67 + 77 + 1) / 2);

			// half a sample to each side and down: the mean of four
			TS_ASSERT_EQUALS((int)*luma.at(48, 32), 101);
			TS_ASSERT_EQUALS((int)*luma.at(55, 39), 107);
			TS_ASSERT_EQUALS((int)*luma.at(63, 47), 129);

			// a vector of two samples with the residual of a level at the lowest frequency and one
			// below it
			for (int y = 0; y < 8; y++) {
				for (int x = 0; x < 8; x++)
					TS_ASSERT_EQUALS((int)*luma.at(88 + x, 48 + y), x < 6 ? kResidualLeft[y] : kResidualRight[y]);
			}

			// a change of the quantizer to 10 and a level of 1 in a block of a macroblock that is
			// copied: 172 and 4
			for (int y = 0; y < 8; y++) {
				for (int x = 0; x < 8; x++)
					TS_ASSERT_EQUALS((int)*luma.at(40 + x, 72 + y), 176);
			}
		}
	}

	void test_advanced_prediction_is_decoded_like_the_original() {
		using namespace QuickTimeCodec6H263Test;
		checkPredicted(pictureC(), kPlanesC, "the picture with advanced prediction");
	}

	void test_vectors_out_of_the_picture_are_kept_by_the_release() {
		using namespace QuickTimeCodec6H263Test;
		checkPredicted(pictureD1(), kPlanesD1, "the picture with vectors at the edges");
	}

	void test_four_vectors_without_advanced_prediction_are_refused_by_4_1_2() {
		using namespace QuickTimeCodec6H263Test;
		checkPredicted(pictureD2(), kPlanesD2, "the picture with four vectors");
	}

	void test_a_damaged_group_is_replaced_and_the_next_group_is_found_as_the_release_does() {
		using namespace QuickTimeCodec6H263Test;
		checkPredicted(pictureE(), kPlanesE, "the picture with a damaged group");
	}

	void test_a_group_that_names_a_row_that_is_done_is_taken_as_the_release_does() {
		using namespace QuickTimeCodec6H263Test;
		checkPredicted(pictureF(), kPlanesF, "the picture with a repeated group");
	}

	void test_a_code_that_fills_a_row_moves_the_flags_of_the_blocks_as_the_release_does() {
		using namespace QuickTimeCodec6H263Test;
		checkPredicted(pictureG(), kPlanesG, "the picture with codes that fill a row");
	}

	void test_the_later_releases_check_the_header() {
		using namespace QuickTimeCodec6H263Test;
		const Common::Array<byte> first = pictureA();
		const Common::Array<byte> second = pictureB();

		// no start code
		const byte noise[6] = {0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC};
		for (int release = 0; release < 3; release++) {
			QuickTime::H263Decoder decoder(128, 96, behaviourOf(kReleases[release]));
			TS_ASSERT(!decoder.decodeFrame(noise, sizeof(noise)));
			TS_ASSERT(!decoder.decodeFrame(first.data(), 0));
			TS_ASSERT(!decoder.hasPicture());
		}

		// the two bits after the temporal reference are not 10
		Common::Array<byte> marker = second;
		marker[3] |= 1;
		for (int release = 0; release < 3; release++) {
			QuickTime::H263Decoder decoder(128, 96, behaviourOf(kReleases[release]));
			TS_ASSERT(decoder.decodeFrame(first.data(), first.size()));
			TS_ASSERT_EQUALS(decoder.decodeFrame(marker.data(), marker.size()), release == 0);
			if (release == 0)
				checkPlanes(decoder, kPlanesB, release, "the picture with other marker bits");
		}

		// the format of the picture is QCIF in a video of sub-QCIF size
		Common::Array<byte> format = first;
		format[4] = (byte)((format[4] & ~0x38) | (2 << 3));
		for (int release = 0; release < 3; release++) {
			QuickTime::H263Decoder decoder(128, 96, behaviourOf(kReleases[release]));
			TS_ASSERT_EQUALS(decoder.decodeFrame(format.data(), format.size()), release == 0);
			if (release == 0)
				checkPlanes(decoder, kPlanesA, release, "the picture of another format");
		}

		// arithmetic coding is not decoded
		Common::Array<byte> arithmetic = first;
		arithmetic[5] |= 0x80;
		for (int release = 0; release < 3; release++) {
			QuickTime::H263Decoder decoder(128, 96, behaviourOf(kReleases[release]));
			TS_ASSERT(!decoder.decodeFrame(arithmetic.data(), arithmetic.size()));
		}
	}

	void test_damaged_streams_do_not_stop_the_decoder() {
		using namespace QuickTimeCodec6H263Test;
		const Common::Array<byte> streams[8] = {pictureA(), pictureB(), pictureC(), pictureD1(), pictureD2(), pictureE(), pictureF(), pictureG()};

		for (int release = 0; release < 3; release++) {
			QuickTime::H263Decoder decoder(128, 96, behaviourOf(kReleases[release]));
			uint32 seed = 0x2545F491u + (uint32)release;
			for (int round = 0; round < 400; round++) {
				seed = seed * 1664525u + 1013904223u;
				Common::Array<byte> stream = streams[(seed >> 16) % 8];

				// a few bits that are turned, and sometimes the end of the stream that is cut
				seed = seed * 1664525u + 1013904223u;
				const uint flips = 1 + (seed >> 24) % 4;
				for (uint i = 0; i < flips; i++) {
					seed = seed * 1664525u + 1013904223u;
					const uint bit = (seed >> 8) % (uint)(stream.size() * 8);
					stream[bit >> 3] ^= (byte)(0x80 >> (bit & 7));
				}

				seed = seed * 1664525u + 1013904223u;
				if ((seed >> 28) == 0)
					stream.resize(1 + (seed >> 8) % stream.size());

				decoder.decodeFrame(stream.data(), stream.size());
			}

			// whatever came before, a picture without prediction is decoded the same
			const Common::Array<byte> first = pictureA();
			TS_ASSERT(decoder.decodeFrame(first.data(), first.size()));
			checkPlanes(decoder, kPlanesA, release, "the first picture after damaged ones");
		}
	}

	void test_the_pictures_are_converted_like_the_original() {
		using namespace QuickTimeCodec6H263Test;
		const Common::Array<byte> first = pictureA();
		static const int kBlueOfLuma43[3][2][3] = {
			// the pixels in the middle of the two top blocks of the second macroblock, where no
			// smoothing reaches: red, green, blue
			{{85, 30, 0}, {95, 40, 7}}, {{85, 31, 0}, {95, 41, 7}}, {{85, 31, 0}, {95, 41, 7}}
		};
		static const int kBlocks[2][2] = {{20, 3}, {28, 3}};

		for (int release = 0; release < 3; release++) {
			QuickTime::H263Decoder decoder(128, 96, behaviourOf(kReleases[release]));
			QuickTime::H263Output output(styleOf(kReleases[release]), 128, 96);
			TS_ASSERT(decoder.decodeFrame(first.data(), first.size()));
			output.update(decoder, true);

			const Graphics::Surface &surface = output.surface();
			TS_ASSERT_EQUALS(surface.w, 128);
			TS_ASSERT_EQUALS(surface.h, 96);
			TS_ASSERT_EQUALS(surface.format.bytesPerPixel, 4);
			TS_ASSERT_EQUALS(ppmDigest(surface), release == 0 ? kRgbA3 : kRgbA4);

			// luma 43 with the chroma 102 and 158, and luma 53 with the same chroma: the red is the
			// luma plus 1.402 times 30, the blue is the luma less 1.772 times 26 and cut at 0; 3.0
			// cuts the products, the later releases round them, which moves the green by one
			for (int i = 0; i < 2; i++) {
				byte red, green, blue;
				surface.format.colorToRGB(surface.getPixel(kBlocks[i][0], kBlocks[i][1]), red, green, blue);
				TS_ASSERT_EQUALS((int)red, kBlueOfLuma43[release][i][0]);
				TS_ASSERT_EQUALS((int)green, kBlueOfLuma43[release][i][1]);
				TS_ASSERT_EQUALS((int)blue, kBlueOfLuma43[release][i][2]);
			}
		}

		checkConverted(pictureB(), kRgbB, "the predicted picture");
		checkConverted(pictureC(), kRgbC, "the picture with advanced prediction");
		checkConverted(pictureD1(), kRgbD1, "the picture with vectors at the edges");
		checkConverted(pictureD2(), kRgbD2, "the picture with four vectors");
		checkConverted(pictureE(), kRgbE, "the picture with a damaged group");
		checkConverted(pictureF(), kRgbF, "the picture with a repeated group");
		checkConverted(pictureG(), kRgbG, "the picture with codes that fill a row");
	}

	void test_the_codec_draws_the_pictures_like_the_original() {
		using namespace QuickTimeCodec6H263Test;
		checkCodec(pictureB(), kRgbB, "the predicted picture");
		checkCodec(pictureC(), kRgbC, "the picture with advanced prediction");
		checkCodec(pictureD1(), kRgbD1, "the picture with vectors at the edges");
		checkCodec(pictureD2(), kRgbD2, "the picture with four vectors");
		checkCodec(pictureE(), kRgbE, "the picture with a damaged group");
		checkCodec(pictureF(), kRgbF, "the picture with a repeated group");
		checkCodec(pictureG(), kRgbG, "the picture with codes that fill a row");
	}

	void test_a_playback_and_a_seek_show_the_pictures_that_the_original_shows() {
		using namespace QuickTimeCodec6H263Test;

		for (int release = 0; release < 3; release++) {
			const QuickTime::Version version = kReleases[release];

			// every frame is drawn in turn
			Common::Array<Common::String> playback;
			playSequence(version, "11111", playback);
			for (uint i = 0; i < 5; i++)
				TS_ASSERT_EQUALS(described("playback", release, playback[i]), described("playback", release, kSequences[release].playback[i]));

			// a seek to a frame decodes the frames before it and draws it alone
			for (uint last = 0; last < 5; last++) {
				char drawn[6] = "00000";
				drawn[last] = '1';
				Common::Array<Common::String> seek;
				playSequence(version, drawn, seek);
				TS_ASSERT_EQUALS(described("seek", release, seek[last]), described("seek", release, kSequences[release].seek[last]));
			}
		}
	}

	void test_a_seek_followed_by_a_playback_shows_the_pictures_that_the_original_shows() {
		using namespace QuickTimeCodec6H263Test;

		for (int release = 0; release < 3; release++) {
			const QuickTime::Version version = kReleases[release];

			// the frames before the one that a seek shows are only decoded, the ones after it are
			// drawn in turn
			Common::Array<Common::String> afterSecond;
			playSequence(version, "00111", afterSecond);
			TS_ASSERT_EQUALS(described("seek to the third frame", release, afterSecond[2]),
				described("seek to the third frame", release, kSequences[release].seek[2]));
			for (uint i = 0; i < 2; i++)
				TS_ASSERT_EQUALS(described("playback after a seek to the third frame", release, afterSecond[3 + i]),
					described("playback after a seek to the third frame", release, kSeeksAndPlays[release].afterSecond[i]));

			Common::Array<Common::String> afterThird;
			playSequence(version, "00011", afterThird);
			TS_ASSERT_EQUALS(described("seek to the fourth frame", release, afterThird[3]),
				described("seek to the fourth frame", release, kSequences[release].seek[3]));
			TS_ASSERT_EQUALS(described("playback after a seek to the fourth frame", release, afterThird[4]),
				described("playback after a seek to the fourth frame", release, kSeeksAndPlays[release].afterThird));
		}
	}

	void test_frames_that_are_only_decoded_leave_the_decoder_as_the_frames_that_are_drawn_do() {
		using namespace QuickTimeCodec6H263Test;

		// a frame that follows one that was only decoded is converted whole, whatever happened
		// before: the picture does not depend on which of the frames before it were drawn, which
		// shows that drawing does not change what is decoded
		static const char *const kPatterns[] = {"01010", "10101", "00110", "11011"};
		for (int release = 0; release < 3; release++) {
			const QuickTime::Version version = kReleases[release];
			for (uint p = 0; p < ARRAYSIZE(kPatterns); p++) {
				Common::Array<Common::String> digests;
				playSequence(version, kPatterns[p], digests);
				for (uint i = 0; i < 5; i++) {
					if (kPatterns[p][i] != '1')
						continue;

					// the first frame is drawn on an empty picture, which is the same as when it
					// follows one that was only decoded
					const bool afterDecoded = i == 0 || kPatterns[p][i - 1] != '1';
					if (afterDecoded)
						TS_ASSERT_EQUALS(described("after a frame that was decoded", release, digests[i]),
							described("after a frame that was decoded", release, kSequences[release].seek[i]));
				}
			}
		}
	}

	void test_a_codec_that_converts_every_picture_whole_shows_the_same_picture_in_a_playback_as_after_a_seek() {
		using namespace QuickTimeCodec6H263Test;

		// 3.0 converts every picture whole
		for (int release = 0; release < 1; release++) {
			QuickTime::Version version = kReleases[release];
			Common::Array<Common::String> playback;
			playSequence(version, "11111", playback);
			for (uint i = 0; i < 5; i++)
				TS_ASSERT_EQUALS(described("playback of a codec that converts whole pictures", release, playback[i]),
					described("playback of a codec that converts whole pictures", release, kSequences[release].seek[i]));
		}
	}

	void test_the_codec_shows_the_part_of_the_picture_that_the_video_has() {
		using namespace QuickTimeCodec6H263Test;
		QuickTime::CodecProfile profile;
		memset(&profile, 0, sizeof(profile));
		const QuickTime::Version version = QuickTime::kVersion4_12;

		// the size of the picture is the smallest of the three that holds the video, and what is
		// shown is the video rounded up to blocks of 8
		static const struct {
			int videoWidth;
			int videoHeight;
			uint format;
			int macroblocks;
			int shownWidth;
			int shownHeight;
		} sizes[] = {{100, 60, 1, 48, 104, 64}, {176, 144, 2, 99, 176, 144}, {200, 150, 3, 396, 200, 152}, {128, 96, 1, 48, 128, 96}};
		for (uint i = 0; i < ARRAYSIZE(sizes); i++) {
			Common::ScopedPtr<Image::Codec> codec(QuickTime::createH263Codec(profile, sizes[i].videoWidth, sizes[i].videoHeight, 24, version));
			const Common::Array<byte> picture = skippedPicture(sizes[i].format, sizes[i].macroblocks);
			Common::MemoryReadStream stream(picture.data(), picture.size());
			const Graphics::Surface *surface = codec->decodeFrame(stream);
			TS_ASSERT(surface != nullptr);
			if (surface) {
				TS_ASSERT_EQUALS(surface->w, sizes[i].shownWidth);
				TS_ASSERT_EQUALS(surface->h, sizes[i].shownHeight);
			}
		}

		// a picture that is no picture shows nothing
		Common::ScopedPtr<Image::Codec> codec(QuickTime::createH263Codec(profile, 128, 96, 24, version));
		const byte noise[4] = {1, 2, 3, 4};
		Common::MemoryReadStream stream(noise, sizeof(noise));
		TS_ASSERT(codec->decodeFrame(stream) == nullptr);
		TS_ASSERT_EQUALS(codec->getPixelFormat().bytesPerPixel, 4);
	}
};
