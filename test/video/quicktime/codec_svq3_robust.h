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

// The first header of a runner decides what common/forbidden.h allows, and codec_svq3_corpus.h
// reads environment variables.
#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/array.h"
#include "common/endian.h"
#include "common/file.h"
#include "common/formats/quicktime.h"
#include "common/fs.h"
#include "common/memstream.h"
#include "common/ptr.h"
#include "common/stream.h"
#include "common/system.h"
#include "test/system/null_osystem.h"

#include "video/quicktime/codecs/qt_codecs.h"
#include "video/quicktime/codecs/svq3_decoder.h"

namespace QuickTimeCodecSvq3Robust {

/** A source of numbers that is the same on every host. */
class Noise {
public:
	Noise(uint32 seed) : _state(seed) {}

	/** A number from 0 to @p max, both included. */
	uint32 next(uint32 max) {
		_state = _state * 1664525u + 1013904223u;
		return (_state >> 8) % (max + 1);
	}

private:
	uint32 _state;
};

/** Writes bit fields and interleaved Exp-Golomb codes. */
class Writer {
public:
	void put(uint32 value, uint count) {
		for (int i = (int)count - 1; i >= 0; i--)
			_bits.push_back((byte)((value >> i) & 1));
	}

	void code(uint32 value) {
		const uint32 x = value + 1;
		uint n = 0;
		while ((x >> (n + 1)) != 0)
			n++;

		for (int i = (int)n - 1; i >= 0; i--) {
			_bits.push_back(0);
			_bits.push_back((byte)((x >> i) & 1));
		}

		_bits.push_back(1);
	}

	void signedCode(int value) { code(value > 0 ? 2 * value - 1 : -2 * value); }

	Common::Array<byte> bytes() const {
		Common::Array<byte> out;
		out.resize((_bits.size() + 7) / 8);
		memset(out.data(), 0, out.size());
		for (uint i = 0; i < _bits.size(); i++)
			out[i / 8] |= (byte)(_bits[i] << (7 - i % 8));

		return out;
	}

private:
	Common::Array<byte> _bits;
};

/**
 * The sequence header record of a description: the tag, the size and the bits.
 */
Common::Array<byte> sequenceRecord(uint width, uint height, bool half, bool third, bool alpha = false, bool overlay = false, bool lowDelay = true) {
	Writer bits;
	bits.put(7, 3);
	bits.put(width, 12);
	bits.put(height, 12);
	bits.put(half, 1);
	bits.put(third, 1);
	bits.put(0, 1);
	bits.put(alpha, 1);
	bits.put(0, 2);
	bits.put(lowDelay, 1);
	bits.put(0, 1);
	bits.put(0, 1);
	bits.put(overlay, 1);
	const Common::Array<byte> header = bits.bytes();
	Common::Array<byte> record;
	record.resize(8 + header.size());
	WRITE_BE_UINT32(record.data(), MKTAG('S', 'E', 'Q', 'H'));
	WRITE_BE_UINT32(record.data() + 4, header.size());
	memcpy(record.data() + 8, header.data(), header.size());
	return record;
}

/**
 * The extension atoms of a description with the record in an atom of type 'SMI
 * '.
 */
Common::Array<byte> extensionOf(const Common::Array<byte> &record) {
	Common::Array<byte> atoms;
	atoms.resize(8 + record.size());
	WRITE_BE_UINT32(atoms.data(), atoms.size());
	WRITE_BE_UINT32(atoms.data() + 4, MKTAG('S', 'M', 'I', ' '));
	memcpy(atoms.data() + 8, record.data(), record.size());
	return atoms;
}

/**
 * The header of a slice: the kind of picture, the number of the frame, the
 * quantizer and no extra data.
 */
void sliceHeader(Writer &slice, uint type, int number) {
	slice.code(type);
	slice.put(0, 1);
	slice.put(number, 8);
	slice.put(20, 5);
	slice.put(1, 1);
	slice.put(0, 1);
	slice.put(0, 1);
	slice.put(0, 2);
	slice.put(0, 1);
}

/** A unit with a slice, with a length of two bytes. */
Common::Array<byte> unitOf(const Writer &slice) {
	const Common::Array<byte> payload = slice.bytes();
	Common::Array<byte> unit;
	unit.push_back(0x41);
	unit.push_back((byte)(payload.size() >> 8));
	unit.push_back((byte)payload.size());

	// The format moves the last byte of the slice to the front, so the unit has the first byte at
	// its end.
	for (uint i = 1; i < payload.size(); i++)
		unit.push_back(payload[i]);

	unit.push_back(payload[0]);
	return unit;
}

Common::Array<byte> frameOf(const Writer &slice) {
	Common::Array<byte> frame = unitOf(slice);
	frame.push_back(0xFF);
	return frame;
}

/**
 * A slice of macroblocks that all have the simplest kind: the skipped macroblock of a predicted
 * picture, or the macroblock of a B picture that moves like the one in the next reference.
 */
Common::Array<byte> plainUnit(uint type, int number, uint macroblocks) {
	Writer slice;
	sliceHeader(slice, type, number);
	for (uint i = 0; i < macroblocks; i++) {
		slice.code(0);
		if (type == 1)
			slice.code(0); // no coded blocks
	}

	return unitOf(slice);
}

/**
 * Makes small frames of a stream with half and third pixel vectors: pictures of intra 16x16
 * macroblocks and pictures that predict from the one before.
 */
class FrameMaker {
public:
	FrameMaker(uint columns, uint rows, uint32 seed) : _columns(columns), _rows(rows), _noise(seed) {}

	/**
	 * An intra picture: every macroblock has an intra 16x16 type that only uses
	 * pixels that exist, with random coefficients.
	 */
	Common::Array<byte> intra(int number, bool flat) {
		Writer slice;
		header(slice, 2, number);
		for (uint y = 0; y < _rows; y++) {
			for (uint x = 0; x < _columns; x++) {
				const uint type = pickType(x, y, flat);
				slice.code(1 + type);
				intra16x16(slice, type, flat);
			}
		}

		return frameOf(slice);
	}

	/**
	 * A predicted picture: skipped macroblocks, blocks with a vector and intra
	 * macroblocks, in equal parts.
	 */
	Common::Array<byte> predicted(int number) {
		Writer slice;
		header(slice, 0, number);
		for (uint y = 0; y < _rows; y++) {
			for (uint x = 0; x < _columns; x++) {
				switch (_noise.next(2)) {
				case 0:
					slice.code(0);
					break;
				case 1: {
					slice.code(1);
					const uint precision = _noise.next(2);
					// both half and third pixel vectors are allowed: 0 third, 10 half, 11 whole
					if (precision == 2)
						slice.put(0, 1);
					else if (precision == 1)
						slice.put(2, 2);
					else
						slice.put(3, 2);

					slice.signedCode((int)_noise.next(6) - 3);
					slice.signedCode((int)_noise.next(6) - 3);
					slice.code(0); // no coded blocks
					break;
				}
				default: {
					const uint type = pickType(x, y, false);
					slice.code(9 + type);
					intra16x16(slice, type, false);
					break;
				}
				}
			}
		}

		return frameOf(slice);
	}

private:
	void header(Writer &slice, uint type, int number) { sliceHeader(slice, type, number); }

	uint pickType(uint x, uint y, bool flat) {
		// types 0 to 23: the prediction is the type modulo 4 (DC, vertical, horizontal, plane)
		for (;;) {
			const uint type = flat ? 0 : _noise.next(23);
			const uint mode = type & 3;
			if ((mode == 1 && y == 0) || (mode == 2 && x == 0) || (mode == 3 && (x == 0 || y == 0)))
				continue;

			return type;
		}
	}

	void coefficients(Writer &slice, bool flat) {
		if (!flat) {
			for (uint n = _noise.next(3); n > 0; n--)
				slice.code(1 + _noise.next(29));
		}

		slice.code(0);
	}

	void intra16x16(Writer &slice, uint type, bool flat) {
		const uint chroma = (type >> 2) % 3;
		const bool lumaCoded = type >= 12;
		slice.code(0); // the quantizer stays
		coefficients(slice, flat);
		for (uint i = 0; lumaCoded && i < 16; i++)
			coefficients(slice, flat);

		if (chroma) {
			coefficients(slice, flat);
			coefficients(slice, flat);
			for (uint i = 0; chroma == 2 && i < 8; i++)
				coefficients(slice, flat);
		}
	}

	uint _columns;
	uint _rows;
	Noise _noise;
};

/** Changes a frame in a way that a damaged file or a bad transfer could. */
Common::Array<byte> damage(const Common::Array<byte> &frame, Noise &noise) {
	Common::Array<byte> out = frame;
	if (out.empty())
		return out;

	switch (noise.next(5)) {
	case 0:
		for (uint n = 1 + noise.next(7); n > 0; n--)
			out[noise.next(out.size() - 1)] ^= (byte)(1 << noise.next(7));

		break;
	case 1: {
		const uint start = noise.next(out.size() - 1);
		const uint end = MIN<uint>(out.size(), start + 1 + noise.next(40));
		for (uint i = start; i < end; i++)
			out[i] = 0;

		break;
	}
	case 2: {
		const uint start = noise.next(out.size() - 1);
		const uint end = MIN<uint>(out.size(), start + 1 + noise.next(40));
		for (uint i = start; i < end; i++)
			out[i] = 0xFF;

		break;
	}
	case 3:
		out.resize(noise.next(out.size() - 1));
		break;
	default:
		for (uint i = 0; i < out.size(); i++)
			out[i] = (byte)noise.next(255);

		break;
	}

	return out;
}

} // End of namespace QuickTimeCodecSvq3Robust

/**
 * Tests the Sorenson Video 3 decoder on streams with damage and on headers that it has to refuse.
 *
 * Whatever the data, the decoder must neither stop the program nor read or write outside its
 * pictures; a build with the address and undefined behaviour sanitizers checks that. When
 * QUICKTIME_SVQ3_MOVIES names the folder of the sample movies the frames of the movies are damaged
 * too.
 */
class QuickTimeCodecSvq3RobustTestSuite : public CxxTest::TestSuite {
public:
	void test_a_header_of_a_stream_without_features_is_accepted() {
		using namespace QuickTimeCodecSvq3Robust;

		QuickTime::Svq3Decoder decoder(48, 32);
		TS_ASSERT(!decoder.isReady());
		const Common::Array<byte> record = sequenceRecord(48, 32, true, true);
		TS_ASSERT(decoder.setSequenceHeader(record.data(), record.size()));
		TS_ASSERT(decoder.isReady());
	}

	void test_the_header_of_a_real_movie() {
		// the header of the sample movie of 480 by 360 pixels, with half and third pixel vectors
		// and no reordering
		static const byte kRecord[] = {'S', 'E', 'Q', 'H', 0, 0, 0, 5, 0xE3, 0xC0, 0x2D, 0x19, 0xC0};
		QuickTime::Svq3Decoder decoder(480, 360);
		TS_ASSERT(decoder.setSequenceHeader(kRecord, sizeof(kRecord)));
		TS_ASSERT(decoder.isReady());
	}

	void test_headers_that_are_refused() {
		using namespace QuickTimeCodecSvq3Robust;

		QuickTime::Svq3Decoder decoder(48, 32);
		Common::Array<byte> record = sequenceRecord(48, 32, true, true, true);
		TS_ASSERT(!decoder.setSequenceHeader(record.data(), record.size()));
		TS_ASSERT(!decoder.isReady());

		record = sequenceRecord(48, 32, true, true, false, true);
		TS_ASSERT(!decoder.setSequenceHeader(record.data(), record.size()));

		record = sequenceRecord(48, 32, true, true);
		WRITE_BE_UINT32(record.data(), MKTAG('S', 'E', 'Q', 'X'));
		TS_ASSERT(!decoder.setSequenceHeader(record.data(), record.size()));

		record = sequenceRecord(48, 32, true, true);
		TS_ASSERT(!decoder.setSequenceHeader(record.data(), 7));
		TS_ASSERT(!decoder.setSequenceHeader(nullptr, 0));

		// a header that says it has more bits than the record holds is read as far as the record
		// goes, and that is too short
		record.resize(10);
		WRITE_BE_UINT32(record.data() + 4, 200);
		TS_ASSERT(!decoder.setSequenceHeader(record.data(), record.size()));
		TS_ASSERT(!decoder.isReady());

		// the decoder that was ready before is not ready after a header it does not accept
		record = sequenceRecord(48, 32, false, false);
		TS_ASSERT(decoder.setSequenceHeader(record.data(), record.size()));
		record = sequenceRecord(48, 32, true, true, true);
		TS_ASSERT(!decoder.setSequenceHeader(record.data(), record.size()));
		TS_ASSERT(!decoder.isReady());
	}

	void test_sizes_that_cannot_be_decoded() {
		using namespace QuickTimeCodecSvq3Robust;

		static const uint16 kSizes[][2] = {{0, 0}, {0, 16}, {16, 0}, {4097, 16}, {65535, 65535}};
		for (uint i = 0; i < ARRAYSIZE(kSizes); i++) {
			QuickTime::Svq3Decoder decoder(kSizes[i][0], kSizes[i][1]);
			const Common::Array<byte> record = sequenceRecord(48, 32, true, true);
			TS_ASSERT(!decoder.setSequenceHeader(record.data(), record.size()));
			static const byte kFrame[] = {0x21, 0x02, 0x00, 0x00, 0xFF};
			TS_ASSERT(!decoder.decodeFrame(kFrame, sizeof(kFrame)));
			TS_ASSERT(decoder.output().y == nullptr);
		}
	}

	void test_frames_that_cannot_be_decoded() {
		using namespace QuickTimeCodecSvq3Robust;

		QuickTime::Svq3Decoder decoder(48, 32);
		static const byte kFrame[] = {0x21, 0x02, 0x00, 0x00, 0xFF};

		// not ready
		TS_ASSERT(!decoder.decodeFrame(kFrame, sizeof(kFrame)));

		const Common::Array<byte> record = sequenceRecord(48, 32, true, true);
		TS_ASSERT(decoder.setSequenceHeader(record.data(), record.size()));
		TS_ASSERT(!decoder.decodeFrame(nullptr, 0));
		TS_ASSERT(!decoder.decodeFrame(kFrame, 0));
		TS_ASSERT(!decoder.decodeFrame(kFrame, 1));
		TS_ASSERT(!decoder.decodeFrame(kFrame, sizeof(kFrame)));

		// only the end unit
		static const byte kEnd[] = {0xFF};
		TS_ASSERT(!decoder.decodeFrame(kEnd, sizeof(kEnd)));

		// a unit that ends past the data
		static const byte kLong[] = {0x41, 0x7F, 0xFF, 0x01, 0x02};
		TS_ASSERT(!decoder.decodeFrame(kLong, sizeof(kLong)));

		// the types of units that mean nothing
		static const byte kOdd[] = {0x80, 0x00, 0x00};
		TS_ASSERT(!decoder.decodeFrame(kOdd, sizeof(kOdd)));
		static const byte kNoLength[] = {0x01, 0x02, 0x03};
		TS_ASSERT(!decoder.decodeFrame(kNoLength, sizeof(kNoLength)));
	}

	void test_a_picture_of_one_level() {
		using namespace QuickTimeCodecSvq3Robust;

		QuickTime::Svq3Decoder decoder(48, 32);
		const Common::Array<byte> record = sequenceRecord(48, 32, true, true);
		TS_ASSERT(decoder.setSequenceHeader(record.data(), record.size()));

		FrameMaker maker(3, 2, 1);
		const Common::Array<byte> frame = maker.intra(0, true);
		TS_ASSERT_EQUALS(decoder.pictureType(frame.data(), frame.size()), (int)QuickTime::kSvq3Intra);
		TS_ASSERT(decoder.decodeFrame(frame.data(), frame.size()));
		const QuickTime::Svq3Frame picture = decoder.output();
		TS_ASSERT_EQUALS(picture.width, 48);
		TS_ASSERT_EQUALS(picture.height, 32);
		for (int y = 0; y < 32; y++)
			for (int x = 0; x < 48; x++)
				TS_ASSERT_EQUALS((int)picture.y[y * picture.lumaStride + x], 128);

		for (int y = 0; y < 16; y++) {
			for (int x = 0; x < 24; x++) {
				TS_ASSERT_EQUALS((int)picture.cb[y * picture.chromaStride + x], 128);
				TS_ASSERT_EQUALS((int)picture.cr[y * picture.chromaStride + x], 128);
			}
		}
	}

	void test_a_predicted_picture_that_copies() {
		using namespace QuickTimeCodecSvq3Robust;

		QuickTime::Svq3Decoder decoder(48, 32);
		const Common::Array<byte> record = sequenceRecord(48, 32, true, true);
		TS_ASSERT(decoder.setSequenceHeader(record.data(), record.size()));

		FrameMaker maker(3, 2, 2);
		const Common::Array<byte> first = maker.intra(0, false);
		TS_ASSERT(decoder.decodeFrame(first.data(), first.size()));
		const QuickTime::Svq3Frame picture = decoder.output();
		Common::Array<byte> luma;
		for (int y = 0; y < 32; y++)
			for (int x = 0; x < 48; x++)
				luma.push_back(picture.y[y * picture.lumaStride + x]);

		// a picture of macroblocks that are all skipped: the code of a skip is a single 1 bit
		Writer slice;
		slice.code(0);
		slice.put(0, 1);
		slice.put(1, 8);
		slice.put(20, 5);
		slice.put(1, 1);
		slice.put(0, 1);
		slice.put(0, 1);
		slice.put(0, 2);
		slice.put(0, 1);
		for (int i = 0; i < 6; i++)
			slice.code(0);

		const Common::Array<byte> skipped = frameOf(slice);
		TS_ASSERT_EQUALS(decoder.pictureType(skipped.data(), skipped.size()), (int)QuickTime::kSvq3Predicted);
		TS_ASSERT(decoder.decodeFrame(skipped.data(), skipped.size()));
		const QuickTime::Svq3Frame copy = decoder.output();
		for (int y = 0; y < 32; y++)
			for (int x = 0; x < 48; x++)
				TS_ASSERT_EQUALS((int)copy.y[y * copy.lumaStride + x], (int)luma[y * 48 + x]);

		TS_ASSERT_EQUALS(decoder.frameCount(), 2u);
	}

	void test_slices_of_different_kinds_in_one_frame() {
		using namespace QuickTimeCodecSvq3Robust;

		QuickTime::Svq3Decoder decoder(48, 32);
		const Common::Array<byte> record = sequenceRecord(48, 32, true, true, false, false, false);
		TS_ASSERT(decoder.setSequenceHeader(record.data(), record.size()));
		FrameMaker maker(3, 2, 8);
		const Common::Array<byte> intra = maker.intra(0, true);
		TS_ASSERT(decoder.decodeFrame(intra.data(), intra.size()));

		// all the slices of a frame are of one kind: a predicted slice and a B slice together are
		// damage
		Common::Array<byte> frame = plainUnit(0, 4, 6);
		const Common::Array<byte> second = plainUnit(1, 2, 6);
		for (uint i = 0; i < second.size(); i++)
			frame.push_back(second[i]);

		frame.push_back(0xFF);
		TS_ASSERT(!decoder.decodeFrame(frame.data(), frame.size()));
		TS_ASSERT(decoder.output().y != nullptr);
	}

	void test_a_b_picture_that_is_not_due_before_one_that_is() {
		using namespace QuickTimeCodecSvq3Robust;

		QuickTime::Svq3Decoder decoder(48, 32);
		const Common::Array<byte> record = sequenceRecord(48, 32, true, true, false, false, false);
		TS_ASSERT(decoder.setSequenceHeader(record.data(), record.size()));
		FrameMaker maker(3, 2, 9);
		const Common::Array<byte> intra = maker.intra(0, true);
		TS_ASSERT(decoder.decodeFrame(intra.data(), intra.size()));
		Common::Array<byte> next = plainUnit(0, 3, 6);
		next.push_back(0xFF);
		TS_ASSERT(decoder.decodeFrame(next.data(), next.size()));

		// The first slice has the number of a frame that comes after the newest reference, so it is
		// left out, and the second one, which lies between the references, is decoded as if it was
		// the first.
		Common::Array<byte> frame = plainUnit(1, 9, 6);
		const Common::Array<byte> due = plainUnit(1, 1, 6);
		for (uint i = 0; i < due.size(); i++)
			frame.push_back(due[i]);

		frame.push_back(0xFF);
		TS_ASSERT(decoder.decodeFrame(frame.data(), frame.size()));
		const QuickTime::Svq3Frame picture = decoder.output();
		TS_ASSERT_EQUALS((int)picture.y[0], 128);
	}

	void test_vectors_of_a_damaged_stream_stay_in_range() {
		using namespace QuickTimeCodecSvq3Robust;

		QuickTime::Svq3Decoder decoder(48, 32);
		const Common::Array<byte> record = sequenceRecord(48, 32, true, true, false, false, false);
		TS_ASSERT(decoder.setSequenceHeader(record.data(), record.size()));
		FrameMaker maker(3, 2, 10);
		const Common::Array<byte> intra = maker.intra(0, true);
		TS_ASSERT(decoder.decodeFrame(intra.data(), intra.size()));

		// A predicted picture whose blocks all move by about the longest vector that a code can
		// hold, and a B picture that scales them
		Writer slice;
		sliceHeader(slice, 0, 3);
		for (int i = 0; i < 6; i++) {
			slice.code(1);              // one vector for the macroblock
			slice.put(0, 1);            // in thirds of a pixel
			slice.signedCode(16380);    // vertical
			slice.signedCode(-16380);   // horizontal
			slice.code(0);              // no coded blocks
		}

		const Common::Array<byte> far = frameOf(slice);
		TS_ASSERT(decoder.decodeFrame(far.data(), far.size()));
		Common::Array<byte> between = plainUnit(1, 1, 6);
		between.push_back(0xFF);
		TS_ASSERT(decoder.decodeFrame(between.data(), between.size()));
		TS_ASSERT(decoder.output().y != nullptr);
	}

	void test_every_cut_of_a_frame() {
		using namespace QuickTimeCodecSvq3Robust;

		QuickTime::Svq3Decoder decoder(48, 32);
		const Common::Array<byte> record = sequenceRecord(48, 32, true, true);
		TS_ASSERT(decoder.setSequenceHeader(record.data(), record.size()));

		FrameMaker maker(3, 2, 3);
		const Common::Array<byte> intra = maker.intra(0, false);
		const Common::Array<byte> predicted = maker.predicted(1);
		for (uint cut = 0; cut <= intra.size(); cut++) {
			decoder.decodeFrame(intra.data(), cut);
			decoder.decodeFrame(predicted.data(), MIN<uint>(cut, predicted.size()));
		}

		// the decoder still works afterwards
		TS_ASSERT(decoder.decodeFrame(intra.data(), intra.size()));
		TS_ASSERT(decoder.decodeFrame(predicted.data(), predicted.size()));
	}

	void test_damaged_frames() {
		using namespace QuickTimeCodecSvq3Robust;

		Noise noise(7);
		for (int stream = 0; stream < 6; stream++) {
			QuickTime::Svq3Decoder decoder(48 + 16 * (stream & 1), 32 + 16 * (stream >> 1 & 1));
			const Common::Array<byte> record = sequenceRecord(48 + 16 * (stream & 1), 32 + 16 * (stream >> 1 & 1), (stream & 2) != 0, (stream & 4) != 0);
			TS_ASSERT(decoder.setSequenceHeader(record.data(), record.size()));

			FrameMaker maker(3 + (stream & 1), 2 + (stream >> 1 & 1), 100 + stream);
			for (int round = 0; round < 150; round++) {
				const Common::Array<byte> frame = round % 5 == 0 ? maker.intra(round, false) : maker.predicted(round);
				const Common::Array<byte> damaged = damage(frame, noise);
				decoder.decodeFrame(damaged.data(), damaged.size());
				const QuickTime::Svq3Frame picture = decoder.output();
				TS_ASSERT(picture.y != nullptr);
			}

			// a good intra picture makes the decoder as new
			FrameMaker flat(3 + (stream & 1), 2 + (stream >> 1 & 1), 5);
			const Common::Array<byte> good = flat.intra(0, true);
			TS_ASSERT(decoder.decodeFrame(good.data(), good.size()));
			const QuickTime::Svq3Frame picture = decoder.output();
			TS_ASSERT_EQUALS((int)picture.y[0], 128);
			TS_ASSERT_EQUALS((int)picture.y[picture.lumaStride * 20 + 30], 128);
		}
	}

	void test_the_codec_needs_the_header() {
		using namespace QuickTimeCodecSvq3Robust;

		QuickTime::CodecProfile profile;
		memset(&profile, 0, sizeof(profile));
		const QuickTime::Version version = QuickTime::kVersion5_02;
		Common::ScopedPtr<Image::Codec> codec(QuickTime::createSvq3Codec(profile, 48, 32, 24, version));
		QuickTime::QtCodec *qt = static_cast<QuickTime::QtCodec *>(codec.get());
		FrameMaker maker(3, 2, 4);
		const Common::Array<byte> frame = maker.intra(0, true);

		Common::MemoryReadStream stream(frame.data(), frame.size());
		TS_ASSERT(codec->decodeFrame(stream) == nullptr);

		// extension atoms that do not hold a header, one after the other
		const Common::Array<byte> record = sequenceRecord(48, 32, true, true);
		Common::Array<byte> atoms;
		atoms.resize(16);
		WRITE_BE_UINT32(atoms.data(), 16);
		WRITE_BE_UINT32(atoms.data() + 4, MKTAG('g', 'a', 'm', 'a'));
		memset(atoms.data() + 8, 0, 8);
		const Common::Array<byte> wanted = extensionOf(record);
		atoms.push_back(0); // a stray byte that makes the second atom start where it does not
		for (uint i = 0; i < wanted.size(); i++)
			atoms.push_back(wanted[i]);

		qt->setDescriptionExtensions(atoms.data(), atoms.size());
		Common::MemoryReadStream again(frame.data(), frame.size());
		TS_ASSERT(codec->decodeFrame(again) == nullptr);

		atoms.remove_at(16);
		qt->setDescriptionExtensions(atoms.data(), atoms.size());
		Common::MemoryReadStream ready(frame.data(), frame.size());
		const Graphics::Surface *picture = codec->decodeFrame(ready);
		TS_ASSERT(picture != nullptr);
		if (picture) {
			TS_ASSERT_EQUALS(picture->w, 48);
			TS_ASSERT_EQUALS(picture->h, 32);
			TS_ASSERT_EQUALS(picture->format.bytesPerPixel, 4);
			byte a, r, g, b;
			picture->format.colorToARGB(picture->getPixel(10, 10), a, r, g, b);
			TS_ASSERT_EQUALS(a, 255);
			TS_ASSERT_EQUALS(r, 128);
			TS_ASSERT_EQUALS(g, 128);
			TS_ASSERT_EQUALS(b, 128);
		}
	}

	void test_the_codec_refuses_damage_and_goes_on() {
		using namespace QuickTimeCodecSvq3Robust;

		QuickTime::CodecProfile profile;
		memset(&profile, 0, sizeof(profile));
		const QuickTime::Version version = QuickTime::kVersion5_02;
		Common::ScopedPtr<Image::Codec> codec(QuickTime::createSvq3Codec(profile, 48, 32, 24, version));
		QuickTime::QtCodec *qt = static_cast<QuickTime::QtCodec *>(codec.get());
		const Common::Array<byte> atoms = extensionOf(sequenceRecord(48, 32, true, true));
		qt->setDescriptionExtensions(atoms.data(), atoms.size());
		qt->setDescriptionExtensions(nullptr, 0);

		FrameMaker maker(3, 2, 6);
		const Common::Array<byte> good = maker.intra(0, true);
		Common::MemoryReadStream first(good.data(), good.size());
		TS_ASSERT(codec->decodeFrame(first) != nullptr);

		static const byte kBad[] = {0x41, 0x00, 0x20, 0xFF, 0xFF, 0xFF};
		Common::MemoryReadStream bad(kBad, sizeof(kBad));
		TS_ASSERT(codec->decodeFrame(bad) == nullptr);

		Common::MemoryReadStream empty(kBad, 0);
		TS_ASSERT(codec->decodeFrame(empty) == nullptr);

		Common::MemoryReadStream again(good.data(), good.size());
		TS_ASSERT(codec->decodeFrame(again) != nullptr);
	}

	void test_damaged_frames_of_the_sample_movies() {
		const char *folder = getenv("QUICKTIME_SVQ3_MOVIES");
		if (!folder)
			return;

		using namespace QuickTimeCodecSvq3Robust;

		Common::install_null_g_system();
		static const char *kNames[] = {"gl2", "blade_2_m480", "sylvia_m480", "fellowshipofthering"};
		Noise noise(11);
		for (uint m = 0; m < ARRAYSIZE(kNames); m++) {
			Movie movie;
			if (!movie.open(Common::String(folder) + "/" + kNames[m] + ".mov"))
				continue;

			Movie::Track *track = movie.video();
			TS_ASSERT(track != nullptr);
			if (!track)
				continue;

			uint16 width, height;
			movie.sizeOf(track, width, height);
			Common::Array<byte> header;
			TS_ASSERT(movie.sequenceHeader(track, header));
			QuickTime::Svq3Decoder decoder(width, height);
			TS_ASSERT(decoder.setSequenceHeader(header.data(), header.size()));

			// the first frames are decoded as they are, and every later one is damaged in some way
			for (uint32 i = 0; i < 12; i++) {
				Common::Array<byte> data;
				TS_ASSERT(movie.sample(track, i, data));
				const Common::Array<byte> damaged = i < 2 ? data : damage(data, noise);
				decoder.decodeFrame(damaged.data(), damaged.size());
				if (i >= 2) {
					// and a good one after it, to reach the code that depends on a picture that was
					// damaged
					decoder.decodeFrame(data.data(), data.size());
				}
			}
		}

		Common::uninstall_null_g_system();
	}

	void test_damaged_frames_of_the_synthetic_streams() {
		const char *folder = getenv("QUICKTIME_SVQ3_SYNTHETIC");
		if (!folder)
			return;

		using namespace QuickTimeCodecSvq3Robust;

		Common::install_null_g_system();
		Common::FSNode index(Common::Path(Common::String(folder) + "/index.txt", '/'));
		Common::ScopedPtr<Common::SeekableReadStream> stream(index.createReadStream());
		Noise noise(13);
		while (stream && !stream->eos()) {
			const Common::String line = stream->readLine();
			const uint bar = line.findFirstOf('|');
			if (line.empty() || bar == Common::String::npos)
				continue;

			Movie movie;
			if (!movie.open(Common::String(folder) + "/" + line.substr(0, bar) + ".mov"))
				continue;

			Movie::Track *track = movie.video();
			if (!track)
				continue;

			uint16 width, height;
			movie.sizeOf(track, width, height);
			Common::Array<byte> header;
			movie.sequenceHeader(track, header);
			QuickTime::Svq3Decoder decoder(width, height);
			TS_ASSERT(decoder.setSequenceHeader(header.data(), header.size()));
			for (uint32 i = 0; i < track->sampleCount; i++) {
				Common::Array<byte> data;
				TS_ASSERT(movie.sample(track, i, data));
				decoder.decodeFrame(data.data(), data.size());
				for (int round = 0; round < 6; round++) {
					const Common::Array<byte> damaged = damage(data, noise);
					decoder.decodeFrame(damaged.data(), damaged.size());
				}
			}
		}

		Common::uninstall_null_g_system();
	}

private:
	/**
	 * The first video track of a movie with the sample description 'SVQ3', as
	 * the other test of the codec reads it.
	 */
	class Movie : public Common::QuickTimeParser {
	public:
		struct Description : public SampleDesc {
			Description(Track *track, uint32 tag) : SampleDesc(track, tag), width(0), height(0) {}

			uint16 width;
			uint16 height;
		};

		bool open(const Common::String &path) {
			Common::FSNode node(Common::Path(path, '/'));
			Common::SeekableReadStream *stream = node.createReadStream();
			return stream && parseStream(stream, DisposeAfterUse::YES);
		}

		Track *video() {
			for (uint i = 0; i < _tracks.size(); i++) {
				if (_tracks[i]->codecType == CODEC_TYPE_VIDEO && !_tracks[i]->sampleDescs.empty() &&
						_tracks[i]->sampleDescs[0]->getCodecTag() == MKTAG('S', 'V', 'Q', '3'))
					return _tracks[i];
			}

			return nullptr;
		}

		void sizeOf(Track *track, uint16 &width, uint16 &height) {
			const Description *description = (const Description *)track->sampleDescs[0];
			width = description->width ? description->width : track->width;
			height = description->height ? description->height : track->height;
		}

		bool sequenceHeader(Track *track, Common::Array<byte> &record) {
			Common::SeekableReadStream *extra = track->sampleDescs[0]->_extraData;
			if (!extra || extra->size() < 8)
				return false;

			record.resize(extra->size());
			extra->seek(0);
			return extra->read(record.data(), record.size()) == record.size();
		}

		bool sample(Track *track, uint32 index, Common::Array<byte> &out) {
			if (index >= track->sampleCount)
				return false;

			uint32 inRun = index;
			uint32 chunk = 0;
			uint32 firstOfChunk = 0;
			bool found = false;
			for (uint32 i = 0; i < track->sampleToChunkCount && !found; i++) {
				const uint32 next = i + 1 < track->sampleToChunkCount ? track->sampleToChunk[i + 1].first : track->chunkCount;
				const uint32 samples = (next - track->sampleToChunk[i].first) * track->sampleToChunk[i].count;
				if (inRun < samples) {
					chunk = track->sampleToChunk[i].first + inRun / track->sampleToChunk[i].count;
					firstOfChunk = index - inRun % track->sampleToChunk[i].count;
					found = true;
				} else {
					inRun -= samples;
				}
			}

			if (!found || chunk >= track->chunkCount)
				return false;

			uint32 offset = track->chunkOffsets[chunk];
			for (uint32 s = firstOfChunk; s < index; s++)
				offset += track->sampleSize ? track->sampleSize : track->sampleSizes[s];

			const uint32 size = track->sampleSize ? track->sampleSize : track->sampleSizes[index];
			if ((int64)offset + size > _fd->size())
				return false;

			out.resize(size);
			_fd->seek(offset);
			return _fd->read(out.data(), size) == size;
		}

	protected:
		SampleDesc *readSampleDesc(Track *track, uint32 format, uint32 descSize) override {
			if (track->codecType != CODEC_TYPE_VIDEO)
				return nullptr;

			Description *entry = new Description(track, format);
			_fd->skip(16);
			entry->width = _fd->readUint16BE();
			entry->height = _fd->readUint16BE();
			_fd->skip(14 + 32 + 4);
			return entry;
		}
	};
};
