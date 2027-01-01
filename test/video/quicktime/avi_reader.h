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

#include "common/memstream.h"

#include "video/quicktime/common/avi.h"

#include "test/video/quicktime/avi_support.h"

// The reading of the structure of an AVI file: the parsers of the headers and the search for chunks
// and lists. The expected values are worked out from the format and from the way that the importers
// of the original step through a file.
class QuickTimeAviReaderTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeAviTest::Bytes Bytes;
	typedef QuickTimeAviTest::Out Out;

	// 'RIFF', its size and 'AVI ' followed by the chunks
	static Bytes riff(const Bytes &content) {
		Out out;
		out.tag("RIFF").u32(content.size() + 4).tag("AVI ").bytes(content);
		return out.data();
	}

public:
	void test_the_main_header_is_read_from_its_56_bytes() {
		Out out;
		out.u32(66666).u32(69100).u32(0).u32(0x910).u32(45).u32(0).u32(2).u32(1048576).u32(160).u32(120).u32(0).u32(0).u32(0).u32(0);

		QuickTime::AviMainHeader header;
		TS_ASSERT(QuickTime::parseAviMainHeader(out.data().data(), out.size(), header));
		TS_ASSERT_EQUALS(header.microSecondsPerFrame, 66666u);
		TS_ASSERT_EQUALS(header.flags, 0x910u);
		TS_ASSERT_EQUALS(header.totalFrames, 45u);
		TS_ASSERT_EQUALS(header.streamCount, 2u);
		TS_ASSERT_EQUALS(header.width, 160u);
		TS_ASSERT_EQUALS(header.height, 120u);
		TS_ASSERT(!QuickTime::parseAviMainHeader(out.data().data(), out.size() - 1, header));
		TS_ASSERT(!QuickTime::parseAviMainHeader(out.data().data(), out.size() + 1, header));
	}

	void test_the_stream_header_has_its_types_as_tags_and_its_numbers_little_endian() {
		Out out;
		out.tag("vids").tag("cvid").u32(0).u32(0).u32(0).u32(1).u32(15).u32(0).u32(45).u32(2694).u32(0xFFFFFFFF).u32(0);

		QuickTime::AviStreamHeader header;
		TS_ASSERT(QuickTime::parseAviStreamHeader(out.data().data(), out.size(), header));
		TS_ASSERT_EQUALS(header.type, (uint32)MKTAG('v', 'i', 'd', 's'));
		TS_ASSERT_EQUALS(header.handler, (uint32)MKTAG('c', 'v', 'i', 'd'));
		TS_ASSERT_EQUALS(header.scale, 1u);
		TS_ASSERT_EQUALS(header.rate, 15u);
		TS_ASSERT_EQUALS(header.length, 45u);
		TS_ASSERT_EQUALS(header.quality, 0xFFFFFFFFu);
		TS_ASSERT(!QuickTime::parseAviStreamHeader(out.data().data(), 47, header));

		// the chunk of a real file is 56 bytes, with a frame rectangle after what is read
		Bytes longer = out.data();
		longer.resize(56);
		TS_ASSERT(QuickTime::parseAviStreamHeader(longer.data(), longer.size(), header));
	}

	void test_the_compression_of_the_bitmap_header_is_the_tag_as_it_is_written() {
		Out out;
		out.u32(40).u32(160).u32((uint32)-120).u16(1).u16(24).tag("cvid").u32(57600).u32(0).u32(0).u32(256).u32(0);

		QuickTime::AviBitmapInfo info;
		TS_ASSERT(QuickTime::parseAviBitmapInfo(out.data().data(), out.size(), info));
		TS_ASSERT_EQUALS(info.width, 160);
		TS_ASSERT_EQUALS(info.height, -120);
		TS_ASSERT_EQUALS(info.bitCount, 24);
		TS_ASSERT_EQUALS(info.compression, (uint32)MKTAG('c', 'v', 'i', 'd'));
		TS_ASSERT_EQUALS(info.colorsUsed, 256u);
		TS_ASSERT(!QuickTime::parseAviBitmapInfo(out.data().data(), 39, info));
	}

	void test_the_wave_format_is_read_from_its_first_16_bytes() {
		Out out;
		out.u16(0x11).u16(2).u32(44100).u32(16000).u16(1024).u16(4).u16(2).u16(2041);

		QuickTime::AviWaveFormat format;
		TS_ASSERT(QuickTime::parseAviWaveFormat(out.data().data(), out.size(), format));
		TS_ASSERT_EQUALS(format.formatTag, 0x11);
		TS_ASSERT_EQUALS(format.channels, 2);
		TS_ASSERT_EQUALS(format.samplesPerSecond, 44100u);
		TS_ASSERT_EQUALS(format.blockAlign, 1024);
		TS_ASSERT_EQUALS(format.bitsPerSample, 4);
		TS_ASSERT(!QuickTime::parseAviWaveFormat(out.data().data(), 15, format));
	}

	void test_a_read_beyond_the_end_of_the_file_fails_and_reads_nothing() {
		const Bytes data = QuickTimeAviTest::filled(10, 7);
		Common::MemoryReadStream stream(data.data(), data.size());
		QuickTime::AviFile file(&stream);

		byte buffer[4] = {1, 2, 3, 4};
		TS_ASSERT(file.read(6, 4, buffer));
		TS_ASSERT(!file.read(7, 4, buffer));
		TS_ASSERT(file.read(10, 0, buffer));
		TS_ASSERT(!file.read(0xFFFFFFFFFFull, 1, buffer));

		uint32 value = 0;
		TS_ASSERT(file.readNumber(0, value));
		TS_ASSERT_EQUALS(value, 0x07070707u);
		TS_ASSERT(!file.readNumber(7, value));

		Bytes bytes;
		TS_ASSERT(!file.read(8, 4, bytes));
		TS_ASSERT(bytes.empty());
	}

	void test_a_chunk_header_is_a_tag_and_a_little_endian_size() {
		Out out;
		out.tag("strh").u32(56);
		Common::MemoryReadStream stream(out.data().data(), out.size());
		QuickTime::AviFile file(&stream);

		QuickTime::AviChunk chunk;
		TS_ASSERT_EQUALS(file.readChunk(0, chunk), QuickTime::kAviOk);
		TS_ASSERT_EQUALS(chunk.id, (uint32)MKTAG('s', 't', 'r', 'h'));
		TS_ASSERT_EQUALS(chunk.size, 56u);
		TS_ASSERT_EQUALS(chunk.dataPosition(), 8u);
		TS_ASSERT_EQUALS(file.readChunk(1, chunk), QuickTime::kAviEndOfFile);

		chunk.size = 13;
		TS_ASSERT_EQUALS(chunk.paddedSize(), 14u);
	}

	void test_a_search_steps_from_header_to_header_without_the_pad_bytes() {
		// JUNK of 3 bytes and its pad byte, then the chunk that is wanted: the step of the search
		// is 8 + 3 and lands on the pad byte
		Bytes content = QuickTimeAviTest::chunk("JUNK", QuickTimeAviTest::filled(3, 0));
		content = QuickTimeAviTest::join(content, QuickTimeAviTest::chunk("idx1", QuickTimeAviTest::filled(16, 0)));
		const Bytes file = riff(content);
		Common::MemoryReadStream stream(file.data(), file.size());
		QuickTime::AviFile reader(&stream);

		uint64 found = 0;
		TS_ASSERT_EQUALS(reader.findChunk(12, file.size() - 12, QuickTime::kAviIndexTag, found), QuickTime::kAviBadFile);
		TS_ASSERT_EQUALS(reader.findChunk(12, file.size() - 12, MKTAG('J', 'U', 'N', 'K'), found), QuickTime::kAviOk);
		TS_ASSERT_EQUALS(found, 12u);

		// with even sizes the second chunk is where the step lands
		Bytes even = QuickTimeAviTest::join(QuickTimeAviTest::chunk("JUNK", QuickTimeAviTest::filled(4, 0)),
			QuickTimeAviTest::chunk("idx1", QuickTimeAviTest::filled(16, 0)));
		const Bytes evenFile = riff(even);
		Common::MemoryReadStream evenStream(evenFile.data(), evenFile.size());
		QuickTime::AviFile evenReader(&evenStream);
		TS_ASSERT_EQUALS(evenReader.findChunk(12, evenFile.size() - 12, QuickTime::kAviIndexTag, found), QuickTime::kAviOk);
		TS_ASSERT_EQUALS(found, 24u);

		// a stretch of no length holds nothing
		TS_ASSERT_EQUALS(evenReader.findChunk(12, 0, QuickTime::kAviIndexTag, found), QuickTime::kAviBadFile);
	}

	void test_a_search_for_a_list_looks_at_the_form_types_and_finds_its_header() {
		Bytes content = QuickTimeAviTest::list("hdrl", QuickTimeAviTest::chunk("avih", QuickTimeAviTest::filled(56, 0)));
		content = QuickTimeAviTest::join(content, QuickTimeAviTest::list("INFO", QuickTimeAviTest::chunk("ISFT", QuickTimeAviTest::filled(4, 'a'))));
		content = QuickTimeAviTest::join(content, QuickTimeAviTest::list("movi", Bytes()));
		const Bytes file = riff(content);
		Common::MemoryReadStream stream(file.data(), file.size());
		QuickTime::AviFile reader(&stream);

		// hdrl: 8 + 4 + 64 bytes, INFO: 8 + 4 + 12
		uint64 found = 0;
		TS_ASSERT_EQUALS(reader.findList(12, file.size() - 12, QuickTime::kAviHeaderList, found), QuickTime::kAviOk);
		TS_ASSERT_EQUALS(found, 12u);
		TS_ASSERT_EQUALS(reader.findList(12, file.size() - 12, QuickTime::kAviInfoList, found), QuickTime::kAviOk);
		TS_ASSERT_EQUALS(found, 12u + 8 + 4 + 64);
		TS_ASSERT_EQUALS(reader.findList(12, file.size() - 12, QuickTime::kAviMovieList, found), QuickTime::kAviOk);
		TS_ASSERT_EQUALS(found, 12u + 8 + 4 + 64 + 8 + 4 + 12);

		// a list that is missing is not told from one that is there: the answer is a place that no
		// list is at, after the form type of the last list that was looked at
		TS_ASSERT_EQUALS(reader.findList(12, file.size() - 12, MKTAG('o', 'd', 'm', 'l'), found), QuickTime::kAviOk);
		TS_ASSERT_EQUALS(found, 12u + 8 + 4 + 64 + 8 + 4 + 12 + 12);
	}

	void test_the_chunks_of_a_list_are_stepped_over_with_their_pad_bytes() {
		Bytes content = QuickTimeAviTest::chunk("avih", QuickTimeAviTest::filled(56, 0));
		content = QuickTimeAviTest::join(content, QuickTimeAviTest::chunk("JUNK", QuickTimeAviTest::filled(5, 0)));
		content = QuickTimeAviTest::join(content, QuickTimeAviTest::chunk("idx1", QuickTimeAviTest::filled(16, 0)));
		const Bytes file = riff(QuickTimeAviTest::list("hdrl", content));
		Common::MemoryReadStream stream(file.data(), file.size());
		QuickTime::AviFile reader(&stream);

		Common::Array<QuickTime::AviChunk> children;
		TS_ASSERT_EQUALS(reader.listChildren(12 + 8, QuickTime::kAviHeaderList, children), QuickTime::kAviOk);
		TS_ASSERT_EQUALS(children.size(), 3u);
		if (children.size() != 3)
			return;

		TS_ASSERT_EQUALS(children[0].id, (uint32)MKTAG('a', 'v', 'i', 'h'));
		TS_ASSERT_EQUALS(children[1].id, (uint32)MKTAG('J', 'U', 'N', 'K'));
		TS_ASSERT_EQUALS(children[1].size, 5u);
		TS_ASSERT_EQUALS(children[1].paddedSize(), 6u);
		TS_ASSERT_EQUALS(children[2].id, (uint32)MKTAG('i', 'd', 'x', '1'));
		TS_ASSERT_EQUALS(children[2].position, children[1].position + 8 + 6);
	}

	void test_a_list_that_is_not_what_it_should_be_or_is_too_long_is_refused() {
		const Bytes file = riff(QuickTimeAviTest::list("hdrl", QuickTimeAviTest::chunk("avih", QuickTimeAviTest::filled(56, 0))));
		Common::MemoryReadStream stream(file.data(), file.size());
		QuickTime::AviFile reader(&stream);
		Common::Array<QuickTime::AviChunk> children;

		// the form type is not the one asked for
		TS_ASSERT_EQUALS(reader.listChildren(12 + 8, QuickTime::kAviMovieList, children), QuickTime::kAviBadFile);

		// the header before the form type is not the one of a list
		TS_ASSERT_EQUALS(reader.listChildren(12 + 8 + 8 + 4, QuickTime::kAviHeaderList, children), QuickTime::kAviBadFile);

		// a list that claims more than the file holds
		Bytes cut = file;
		cut[12 + 4] = 0xFF;
		cut[12 + 5] = 0xFF;
		Common::MemoryReadStream cutStream(cut.data(), cut.size());
		QuickTime::AviFile cutReader(&cutStream);
		TS_ASSERT_EQUALS(cutReader.listChildren(12 + 8, QuickTime::kAviHeaderList, children), QuickTime::kAviNotEnoughData);
		TS_ASSERT(children.empty());

		// the header is not in the file
		TS_ASSERT_EQUALS(reader.listChildren(file.size() + 8, QuickTime::kAviHeaderList, children), QuickTime::kAviEndOfFile);
	}

	void test_the_number_and_the_kind_of_a_chunk_are_the_two_halves_of_its_tag() {
		const QuickTime::OSType tag = MKTAG('0', '1', 'w', 'b');
		TS_ASSERT_EQUALS(QuickTime::aviStreamPrefix(tag), 0x3031);
		TS_ASSERT_EQUALS(QuickTime::aviChunkSuffix(tag), 0x7762);
		TS_ASSERT_EQUALS(QuickTime::aviChunkSuffix(MKTAG('0', '0', 'p', 'c')), QuickTime::kAviPaletteSuffix);
	}
};
