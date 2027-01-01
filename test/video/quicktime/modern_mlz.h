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

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/file.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/tokenizer.h"
#include "graphics/surface.h"

#include "test/video/quicktime/atoms_builder.h"
#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/decoder_corpus_support.h"
#include "video/quicktime/common/atoms.h"
#include "video/quicktime/common/mlz_decoder.h"
#include "video/quicktime/decoder.h"

// The data decompressor 'adec' of the movie headers that a 'cmov' atom compresses. The streams are
// made by hand from the description of the packets. The movies of QUICKTIME_ORIGINAL_MOVIES are
// real ones that the original QuickTime opens. QUICKTIME_MLZ_REFS names a folder with the answers
// of the original QuickTime for movies that open or do not open there: a file hashes_*.tsv with a
// line for every movie, release, time and result (the MD5 of the picture that the original wrote
// as a PPM, or "refused"), and the movies that are not in the folder of the original movies in
// its subfolder "movies". Without the variables those tests pass at once.

namespace QuickTimeModernMlzTest {

struct Row {
	Common::String movie;
	uint release; // the index of the release in the table of the corpus tests
	int32 time;
	Common::String result;
};

inline bool readRows(const Common::String &path, Common::Array<Row> &rows) {
	Common::Array<Common::String> lines;
	QuickTimeDecoderCorpusTest::readDataLines(path, lines);
	for (uint i = 0; i < lines.size(); i++) {
		Common::Array<Common::String> fields;
		QuickTimeDecoderCorpusTest::splitFields(lines[i], fields);
		if (fields.size() < 4)
			continue;

		Row row;
		row.movie = fields[0];
		const uint number = (uint)fields[1].asUint64();
		row.release = number == 110 ? 0 : number == 201 ? 1 : number == 212 ? 2 : number == 300 ? 3 : number == 412 ? 4 : 5;
		row.time = (int32)fields[2].asUint64();
		row.result = fields[3];
		rows.push_back(row);
	}

	return !lines.empty();
}

/**
 * Whether a line of the list of differences that are understood names a case. A line is a movie
 * pattern, the releases (3.0, 4.1.2, 5.02 or *) and the cause, separated by |.
 */
inline bool isUnderstood(const Common::Array<Common::String> &known, const Row &row, const char *release, uint *line = nullptr) {
	for (uint i = 0; i < known.size(); i++) {
		Common::StringTokenizer fields(known[i], "|");
		Common::Array<Common::String> values;
		while (!fields.empty())
			values.push_back(fields.nextToken());

		if (values.size() < 3 || (!row.movie.matchString(values[0]) && row.movie != values[0]))
			continue;

		if (values[1] == "*" || values[1].contains(release)) {
			if (line)
				*line = i;

			return true;
		}
	}

	return false;
}

} // End of namespace QuickTimeModernMlzTest

class QuickTimeModernMlzTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeTestAtoms::Bytes Bytes;
	typedef QuickTimeTestAtoms::Writer Writer;

	static bool expand(const Bytes &stream, Bytes &output, uint32 size) {
		output.resize(size);
		return QuickTime::MlzDecoder::decompress(stream.data(), stream.size(), output.data(), size);
	}

	static bool expandsTo(const Bytes &stream, const char *text) {
		Bytes output;
		const uint32 size = strlen(text);
		return expand(stream, output, size) && memcmp(output.data(), text, size) == 0;
	}

	// Literal runs only, which is a valid way to write any data
	static Bytes literalStream(const Bytes &data) {
		Writer stream;
		for (uint start = 0; start < data.size(); start += 128) {
			const uint count = MIN<uint>(128, data.size() - start);
			stream.u8(0x80 | (count - 1));
			for (uint i = 0; i < count; i++)
				stream.u8(data[start + i]);
		}

		return stream.data();
	}

	static Bytes movieHeaderWith(const char *compressor, const Bytes &stream, uint32 size) {
		return QuickTimeTestAtoms::atom("moov", QuickTimeTestAtoms::atom("cmov",
			QuickTimeTestAtoms::join(QuickTimeTestAtoms::atom("dcom", Writer().tag(compressor).data()),
				QuickTimeTestAtoms::atom("cmvd", Writer().u32(size).bytes(stream).data()))));
	}

	static Bytes plainMovie() {
		Common::Array<QuickTimeTestAtoms::TrackSpec> tracks;
		tracks.push_back(QuickTimeTestAtoms::videoTrack(10, 40));
		tracks[0].duration = 400;
		return QuickTimeTestAtoms::moov(600, 400, tracks);
	}

	static bool parseAt(const Bytes &file, QuickTime::Version version, QuickTime::MovieInfo &info) {
		QuickTimeTestAtoms::MovieStream movie(file);
		return QuickTime::parse(movie.stream(), version, info);
	}

public:
	void test_literal_runs() {
		Bytes stream = Writer().u8(0x82).u8('a').u8('b').u8('c').u8(0x80).u8('d').data();
		TS_ASSERT(expandsTo(stream, "abcd"));

		Bytes longRun(128, 'x');
		Bytes data = Writer().u8(0xFF).bytes(longRun).data();
		Bytes output;
		TS_ASSERT(expand(data, output, 128));
		TS_ASSERT_EQUALS(output[0], 'x');
		TS_ASSERT_EQUALS(output[127], 'x');
	}

	void test_short_and_long_copies() {
		// a short copy: three bytes, the distance 3 (stored as 2)
		Bytes shortCopy = Writer().u8(0x82).u8('a').u8('b').u8('c').u8(0x00).u8(0x02).data();
		TS_ASSERT(expandsTo(shortCopy, "abcabc"));

		// the control byte of a short copy holds the length and the two high bits of the distance
		Writer wide;
		Bytes alphabet;
		for (uint i = 0; i < 300; i++)
			alphabet.push_back('a' + i % 26);
		// 3 + (4 << 2) = 7 bytes starting 261 bytes back
		wide.bytes(literalStream(alphabet)).u8((4 << 2) | 1).u8(4);
		Bytes output;
		TS_ASSERT(expand(wide.data(), output, 300 + 7));
		for (uint i = 0; i < 7; i++)
			TS_ASSERT_EQUALS(output[300 + i], output[300 + i - 261]);

		// a long copy: the length is the low six bits plus 4, the distance 16 bits
		Bytes longCopy = Writer().u8(0x81).u8('x').u8('y').u8(0x40 | 6).u8(0).u8(1).data();
		TS_ASSERT(expandsTo(longCopy, "xyxyxyxyxyxy"));
		Bytes far = Writer().bytes(literalStream(alphabet)).u8(0x40 | 60).u8(0x00).u8(0xFF).data();
		TS_ASSERT(expand(far, output, 300 + 64));
		for (uint i = 0; i < 64; i++)
			TS_ASSERT_EQUALS(output[300 + i], output[300 + i - 256]);
	}

	void test_a_copy_may_overlap_its_own_output() {
		Bytes stream = Writer().u8(0x80).u8('z').u8(0x40 | 16).u8(0).u8(0).data();
		Bytes output;
		TS_ASSERT(expand(stream, output, 21));
		for (uint i = 0; i < 21; i++)
			TS_ASSERT_EQUALS(output[i], 'z');
	}

	void test_streams_that_do_not_fit_are_refused() {
		Bytes output;

		// the stream ends before the output is full
		TS_ASSERT(!expand(Writer().u8(0x81).u8('a').data(), output, 2));
		TS_ASSERT(!expand(Writer().u8(0x81).u8('a').u8('b').data(), output, 3));
		TS_ASSERT(!expand(Bytes(), output, 1));
		TS_ASSERT(!expand(Writer().u8(0x80).u8('a').u8(0x40).u8(0).data(), output, 5));
		TS_ASSERT(!expand(Writer().u8(0x80).u8('a').u8(0x04).data(), output, 5));

		// a packet goes past the end of the output
		TS_ASSERT(!expand(Writer().u8(0x82).u8('a').u8('b').u8('c').data(), output, 2));
		TS_ASSERT(!expand(Writer().u8(0x80).u8('a').u8(0x40 | 6).u8(0).u8(0).data(), output, 10));

		// a copy starts before the first byte
		TS_ASSERT(!expand(Writer().u8(0x82).u8('a').u8('b').u8('c').u8(0x00).u8(0x03).data(), output, 6));
		TS_ASSERT(!expand(Writer().u8(0x40).u8(0).u8(0).data(), output, 4));

		// nothing to produce is no packet at all
		TS_ASSERT(expand(Bytes(), output, 0));
	}

	void test_the_movie_header_of_an_adec_cmov_is_read() {
		const Bytes header = plainMovie();
		const Bytes file = movieHeaderWith("adec", literalStream(header), header.size());

		const QuickTime::Version releases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			QuickTime::MovieInfo info;
			TS_ASSERT(parseAt(file, releases[r], info));
			TS_ASSERT(info.headerWasCompressed);
			TS_ASSERT_EQUALS(info.timeScale, 600);
			TS_ASSERT_EQUALS(info.tracks.size(), 1u);
			TS_ASSERT_EQUALS(info.tracks[0].media.samples.sampleCount(), 10u);
		}
	}

	void test_a_damaged_adec_header_is_refused() {
		const Bytes header = plainMovie();
		QuickTime::MovieInfo info;

		// the stream stops short, and the size that the header gives is larger than any stream can make
		Bytes stream = literalStream(header);
		stream.resize(stream.size() - 20);
		TS_ASSERT(!parseAt(movieHeaderWith("adec", stream, header.size()), QuickTime::kVersion3_0, info));
		TS_ASSERT(!parseAt(movieHeaderWith("adec", literalStream(header), 0x08000000), QuickTime::kVersion3_0, info));
		TS_ASSERT(!parseAt(movieHeaderWith("adec", literalStream(header), 0), QuickTime::kVersion3_0, info));
		TS_ASSERT(!parseAt(movieHeaderWith("ddec", literalStream(header), header.size()), QuickTime::kVersion3_0, info));
	}

	void test_the_legacy_releases_do_not_read_a_compressed_header() {
		const Bytes header = plainMovie();
		const Bytes adec = movieHeaderWith("adec", literalStream(header), header.size());
		const Bytes zlib = movieHeaderWith("zlib", QuickTimeTestAtoms::zlibStored(header), header.size());

		const QuickTime::Version releases[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		for (uint r = 0; r < 3; r++) {
			QuickTime::MovieInfo info;
			TS_ASSERT(!parseAt(adec, releases[r], info));
			TS_ASSERT(!parseAt(zlib, releases[r], info));
		}

		QuickTime::MovieInfo info;
		TS_ASSERT(parseAt(zlib, QuickTime::kVersion3_0, info));
	}

	void test_a_movie_with_an_adec_header_opens_and_draws() {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_ORIGINAL_MOVIES");
		if (folder.empty())
			return;

		QuickTimeDecoderCorpusTest::World world;
		Common::Array<byte> file;
		const bool read = QuickTimeAtomsFiles::readWholeFile(folder + "/qt3.0_cd_mac/Electrifier_Fire_28K.mov", file);
		TS_ASSERT(read);
		if (!read)
			return;

		for (uint release = 3; release < 6; release++) {
			const QuickTime::Version version = QuickTimeDecoderCorpusTest::releaseAt(release).version;

			{
				Common::MemoryReadStream stream(file.data(), file.size());
				QuickTime::MovieInfo info;
				TS_ASSERT(QuickTime::parse(&stream, version, info));
				TS_ASSERT(info.headerWasCompressed);
				TS_ASSERT(!info.tracks.empty());
			}

			QuickTimeDecoderCorpusTest::RuntimeOwner owner(world.os, release);
			QuickTime::Decoder decoder(owner.runtime());
			TS_ASSERT(decoder.loadStream(QuickTimeDecoderCorpusTest::makeStream(file)));
			TS_ASSERT_EQUALS(decoder.getWidth(), 468);
			TS_ASSERT_EQUALS(decoder.getHeight(), 400);

			const Graphics::Surface *frame = decoder.decodeNextFrame();
			TS_ASSERT(frame != nullptr);
			if (frame) {
				TS_ASSERT_EQUALS(frame->w, 468);
				TS_ASSERT_EQUALS(frame->h, 400);
			}
		}
	}

	// streams.bin of the reference folder holds streams made by hand, by the compressor of the
	// original and damaged on purpose, each with the size that it expands to; streams.tsv gives the
	// answer of the original for each: the MD5 of the bytes that it produced, or "refused" (it
	// reported an error or read outside its buffers).
	void test_the_streams_expand_as_the_original_expands_them() {
		const Common::String references = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MLZ_REFS");
		if (references.empty())
			return;

		QuickTimeDecoderCorpusTest::World world;
		Common::Array<byte> pack;
		Common::Array<Common::String> answers;
		const bool read = QuickTimeAtomsFiles::readWholeFile(references + "/streams.bin", pack) &&
			QuickTimeDecoderCorpusTest::readDataLines(references + "/streams.tsv", answers);
		TS_ASSERT(read);
		if (!read)
			return;

		uint position = 0;
		uint expanded = 0;
		for (uint i = 0; i < answers.size(); i++) {
			Common::Array<Common::String> fields;
			QuickTimeDecoderCorpusTest::splitFields(answers[i], fields);
			TS_ASSERT(fields.size() >= 3 && position + 8 <= pack.size());
			if (fields.size() < 3 || position + 8 > pack.size())
				return;

			const uint32 size = READ_LE_UINT32(&pack[position]);
			const uint32 length = READ_LE_UINT32(&pack[position + 4]);
			position += 8;
			TS_ASSERT(position + length <= pack.size());
			if (position + length > pack.size())
				return;

			Bytes output(size ? size : 1);
			const bool done = QuickTime::MlzDecoder::decompress(&pack[position], length, output.data(), size);
			position += length;

			Common::String answer = "refused";
			if (done) {
				Common::MemoryReadStream stream(output.data(), size);
				answer = Common::computeStreamMD5AsString(stream);
				expanded++;
			}

			if (answer != fields[2])
				TS_FAIL(Common::String::format("stream %u (%s): %s, the original gives %s", i, fields[3].c_str(), answer.c_str(), fields[2].c_str()).c_str());
		}

		TS_WARN(Common::String::format("%u streams, %u expanded", answers.size(), expanded).c_str());
	}

	// The same movie with its header not compressed (the files of the reference folder with _plain in
	// the name) draws the same pictures: whatever else differs from the original, the header that was
	// expanded is the one that was compressed
	void test_a_compressed_header_gives_the_movie_that_the_plain_header_gives() {
		const Common::String originals = QuickTimeAtomsFiles::environmentValue("QUICKTIME_ORIGINAL_MOVIES");
		const Common::String references = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MLZ_REFS");
		if (originals.empty() || references.empty())
			return;

		static const char *const names[] = {"Electrifier_Fire_28K", "Electrifier_Ripples_33K"};
		QuickTimeDecoderCorpusTest::World world;
		for (uint n = 0; n < ARRAYSIZE(names); n++) {
			Common::Array<byte> compressed, plain;
			const bool read = QuickTimeAtomsFiles::readWholeFile(originals + "/qt3.0_cd_mac/" + names[n] + ".mov", compressed) &&
				QuickTimeAtomsFiles::readWholeFile(references + "/movies/qt3.0_cd_mac/" + names[n] + "_plain.mov", plain);
			TS_ASSERT(read);
			if (!read)
				continue;

			for (uint release = 3; release < 6; release++) {
				static const int32 times[] = {0, 300, 1000};
				for (uint t = 0; t < ARRAYSIZE(times); t++) {
					const Common::String shown = answerOf(world, compressed, release, times[t]);
					TS_ASSERT_DIFFERS(shown, "refused");
					TS_ASSERT_EQUALS(shown, answerOf(world, plain, release, times[t]));
				}
			}
		}
	}

	// The picture is also written as a PPM file when QUICKTIME_MLZ_DUMP names the file
	static void writePicture(const Graphics::Surface &surface) {
		const Common::String path = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MLZ_DUMP");
		if (path.empty())
			return;

		Common::DumpFile file;
		if (!file.open(Common::Path(path, '/')))
			return;

		file.writeString(Common::String::format("P6\n%d %d\n255\n", surface.w, surface.h));
		for (int y = 0; y < surface.h; y++) {
			for (int x = 0; x < surface.w; x++) {
				byte red, green, blue;
				surface.format.colorToRGB(surface.getPixel(x, y), red, green, blue);
				file.writeByte(red);
				file.writeByte(green);
				file.writeByte(blue);
			}
		}
	}

	// The picture that the movie draws at a time, or "refused" when the release does not open it
	static Common::String answerOf(QuickTimeDecoderCorpusTest::World &world, const Common::Array<byte> &file, uint release, int32 time) {
		QuickTimeDecoderCorpusTest::RuntimeOwner owner(world.os, release);
		Common::MemoryReadStream stream(file.data(), file.size());
		owner.runtime()->getMoviesError();
		QuickTime::Movie *movie = owner.runtime()->openMovie(&stream, DisposeAfterUse::NO);
		owner.runtime()->getMoviesError();
		if (!movie)
			return "refused";

		// a movie without a picture shows nothing
		if (movie->box().isEmpty()) {
			owner.runtime()->closeMovie(movie);
			return "refused";
		}

		// The original puts a box that does not start at the origin there
		if (movie->box().left != 0 || movie->box().top != 0)
			movie->setBox(Common::Rect(movie->box().width(), movie->box().height()));

		movie->setCurrentTime(time);
		const Graphics::Surface *surface = movie->render();
		Common::String answer = surface ? QuickTimeDecoderCorpusTest::ppmDigest(*surface) : Common::String("no picture");
		if (surface)
			writePicture(*surface);
		owner.runtime()->closeMovie(movie);
		return answer;
	}

	void test_the_movies_with_a_compressed_header_draw_what_the_original_draws() {
		const Common::String references = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MLZ_REFS");
		const Common::String originals = QuickTimeAtomsFiles::environmentValue("QUICKTIME_ORIGINAL_MOVIES");
		if (references.empty())
			return;

		QuickTimeDecoderCorpusTest::World world;
		Common::Array<QuickTimeModernMlzTest::Row> rows;
		Common::FSNode directory(Common::Path(references, '/'));
		Common::FSList files;
		directory.getChildren(files, Common::FSNode::kListFilesOnly);
		for (uint i = 0; i < files.size(); i++) {
			const Common::String name = files[i].getName();
			if (name.hasPrefix("hashes_") && name.hasSuffix(".tsv"))
				QuickTimeModernMlzTest::readRows(references + "/" + name, rows);
		}

		TS_ASSERT(!rows.empty());

		Common::Array<Common::String> known;
		QuickTimeDecoderCorpusTest::readDataLines(references + "/known.txt", known);

		uint compared = 0, understood = 0;
		for (uint i = 0; i < rows.size(); i++) {
			const QuickTimeModernMlzTest::Row &row = rows[i];
			Common::Array<byte> file;
			if (originals.empty() || !QuickTimeAtomsFiles::readWholeFile(originals + "/" + row.movie, file))
				QuickTimeAtomsFiles::readWholeFile(references + "/movies/" + row.movie, file);

			if (file.empty()) {
				TS_FAIL(("cannot read " + row.movie).c_str());
				continue;
			}

			const Common::String answer = answerOf(world, file, row.release, row.time);
			compared++;
			if (answer != row.result) {
				const char *release = QuickTimeDecoderCorpusTest::releaseAt(row.release).name;
				if (QuickTimeModernMlzTest::isUnderstood(known, row, release)) {
					understood++;
				} else {
					TS_FAIL(Common::String::format("%s, release %s, time %d: %s, the original gives %s", row.movie.c_str(), release, row.time,
						answer.c_str(), row.result.c_str()).c_str());
				}
			}
		}

		TS_WARN(Common::String::format("%u pictures compared, %u of them differ for a reason that is understood", compared, understood).c_str());
	}

	void test_the_legacy_releases_refuse_the_movie() {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_ORIGINAL_MOVIES");
		if (folder.empty())
			return;

		QuickTimeDecoderCorpusTest::World world;
		Common::Array<byte> file;
		const bool read = QuickTimeAtomsFiles::readWholeFile(folder + "/qt3.0_cd_mac/Electrifier_Fire_28K.mov", file);
		TS_ASSERT(read);
		if (!read)
			return;

		for (uint release = 0; release < 3; release++) {
			Common::MemoryReadStream stream(file.data(), file.size());
			QuickTime::MovieInfo info;
			TS_ASSERT(!QuickTime::parse(&stream, QuickTimeDecoderCorpusTest::releaseAt(release).version, info));
		}
	}
};
