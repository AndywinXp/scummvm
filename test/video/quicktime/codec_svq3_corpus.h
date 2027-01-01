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

// The first header of a runner decides what common/forbidden.h allows, and this one reads
// environment variables.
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
#include "common/textconsole.h"
#include "test/system/null_osystem.h"

#include "video/quicktime/codecs/qt_codecs.h"
#include "video/quicktime/codecs/svq3_decoder.h"

namespace QuickTimeCodecSvq3Corpus {

/**
 * The Sorenson Video 3 track of a movie file.
 *
 * It gives the samples as the sample tables place them, and the sequence
 * header of the sample description.
 */
class Svq3Movie : public Common::QuickTimeParser {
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

	/** The first track with the sample description 'SVQ3'. */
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

	/** The record 'SEQH' of the sample description of a track. */
	bool sequenceHeader(Track *track, Common::Array<byte> &record) {
		Common::SeekableReadStream *extra = track->sampleDescs[0]->_extraData;
		if (!extra || extra->size() < 8)
			return false;

		record.resize(extra->size());
		extra->seek(0);
		return extra->read(record.data(), record.size()) == record.size();
	}

	/** The bytes of sample @p index of a track, counted from 0. */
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
		_fd->skip(16); // version, revision, vendor, temporal and spatial quality
		entry->width = _fd->readUint16BE();
		entry->height = _fd->readUint16BE();
		_fd->skip(14 + 32 + 4); // resolutions, data size, frame count, compressor name, depth and colour table
		return entry;
	}
};

/**
 * The hash that identifies the planes of a picture: FNV-1a over the bytes of
 * the Y, U and V planes, cropped to the visible size.
 */
uint64 hashFrame(const QuickTime::Svq3Frame &frame) {
	uint64 hash = 0xCBF29CE484222325ull;
	const byte *planes[3] = {frame.y, frame.cb, frame.cr};
	const int strides[3] = {frame.lumaStride, frame.chromaStride, frame.chromaStride};
	for (int p = 0; p < 3; p++) {
		const int width = p == 0 ? frame.width : (frame.width + 1) / 2;
		const int height = p == 0 ? frame.height : (frame.height + 1) / 2;
		for (int y = 0; y < height; y++) {
			const byte *row = planes[p] + y * strides[p];
			for (int x = 0; x < width; x++) {
				hash ^= row[x];
				hash *= 0x100000001B3ull;
			}
		}
	}

	return hash;
}

/**
 * The extension atoms of a description that carries the sequence header, as the
 * sample description of a movie has them.
 */
void extensionAtoms(const Common::Array<byte> &record, Common::Array<byte> &atoms) {
	atoms.resize(8 + record.size());
	WRITE_BE_UINT32(atoms.data(), atoms.size());
	WRITE_BE_UINT32(atoms.data() + 4, MKTAG('S', 'M', 'I', ' '));
	memcpy(atoms.data() + 8, record.data(), record.size());
}

/**
 * The hash of 32 bit pixels as the engine hashes its pixel rows: four bytes per
 * pixel, the unused one first, then red, green and blue.
 */
uint64 hashPixels(const Graphics::Surface &surface) {
	uint64 hash = 0xCBF29CE484222325ull;
	for (int y = 0; y < surface.h; y++) {
		for (int x = 0; x < surface.w; x++) {
			byte a, r, g, b;
			surface.format.colorToARGB(surface.getPixel(x, y), a, r, g, b);
			const byte bytes[4] = {0, r, g, b};
			for (int i = 0; i < 4; i++) {
				hash ^= bytes[i];
				hash *= 0x100000001B3ull;
			}
		}
	}

	return hash;
}

Common::String hashText(uint64 hash) {
	return Common::String::format("%08x%08x", (uint32)(hash >> 32), (uint32)hash);
}

struct ListEntry {
	uint32 sample;
	Common::String hash;
};

/**
 * Reads a list of hashes.
 *
 * Each line is "frame", the number of the sample, optional words, and the hash as the last word.
 */
void readList(const Common::String &path, Common::Array<ListEntry> &entries) {
	Common::FSNode node(Common::Path(path, '/'));
	Common::ScopedPtr<Common::SeekableReadStream> stream(node.createReadStream());
	while (stream && !stream->eos()) {
		const Common::String line = stream->readLine();
		if (!line.hasPrefix("frame "))
			continue;

		const uint last = line.findLastOf(' ');
		const uint first = line.findFirstOf(' ', 6);
		ListEntry entry;
		entry.sample = (uint32)atoi(line.substr(6, first - 6).c_str());
		entry.hash = line.substr(last + 1);
		entries.push_back(entry);
	}
}

} // End of namespace QuickTimeCodecSvq3Corpus

/**
 * Decodes the frames of Sorenson Video 3 movies and compares the pictures with the output of the
 * original QuickTime engine.
 *
 * QUICKTIME_SVQ3_MOVIES names the folder with the movies and QUICKTIME_SVQ3_REFS the folder with
 * one list of hashes for each movie (the name of the movie and ".planes.txt"). The engine decoded
 * the same movie with the same release and wrote the hash of the Y, U and V planes of every
 * picture; the list is in the order of decoding. Without the variables the tests do nothing.
 */
class QuickTimeCodecSvq3CorpusTestSuite : public CxxTest::TestSuite {
public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_planes_against_the_original() {
		const char *movies = getenv("QUICKTIME_SVQ3_MOVIES");
		const char *refs = getenv("QUICKTIME_SVQ3_REFS");
		if (!movies || !refs)
			return;

		static const char *kNames[] = {"gl2", "blade_2_m480", "sylvia_m480", "fellowshipofthering"};
		for (uint i = 0; i < ARRAYSIZE(kNames); i++)
			checkMovie(Common::String(movies) + "/" + kNames[i] + ".mov", Common::String(refs) + "/" + kNames[i] + ".planes.txt");
	}

	/**
	 * Decodes movies of streams that were made for the test, with every kind of macroblock, picture
	 * and slice, and compares the pictures with the ones of the engine.
	 *
	 * QUICKTIME_SVQ3_SYNTHETIC names a folder with the movies, the list of their names (index.txt,
	 * one name, width, height and number of frames per line separated by bars) and, for every
	 * movie, the hashes that the engine made of its pictures.
	 */
	void test_synthetic_streams_against_the_original() {
		const char *folder = getenv("QUICKTIME_SVQ3_SYNTHETIC");
		if (!folder)
			return;

		Common::FSNode index(Common::Path(Common::String(folder) + "/index.txt", '/'));
		Common::ScopedPtr<Common::SeekableReadStream> stream(index.createReadStream());
		TS_ASSERT(stream);
		uint movies = 0;
		while (stream && !stream->eos()) {
			const Common::String line = stream->readLine();
			const uint bar = line.findFirstOf('|');
			if (line.empty() || bar == Common::String::npos)
				continue;

			const Common::String name = line.substr(0, bar);
			checkMovie(Common::String(folder) + "/" + name + ".mov", Common::String(folder) + "/" + name + ".planes.txt");
			movies++;
		}

		TS_ASSERT(movies > 0);
	}

	/**
	 * Decodes the same movies through the codec of the built-in set, which makes 32 bit pixels, and
	 * compares them with the pixels that the engine made of the same pictures with its colour
	 * conversion.
	 */
	void test_pixels_against_the_original() {
		const char *movies = getenv("QUICKTIME_SVQ3_MOVIES");
		const char *refs = getenv("QUICKTIME_SVQ3_REFS");
		if (!movies || !refs)
			return;

		static const char *kNames[] = {"gl2", "blade_2_m480", "sylvia_m480", "fellowshipofthering"};
		for (uint i = 0; i < ARRAYSIZE(kNames); i++)
			checkPixels(Common::String(movies) + "/" + kNames[i] + ".mov", Common::String(refs) + "/" + kNames[i] + ".rgb32.txt");
	}

private:
	void checkPixels(const Common::String &moviePath, const Common::String &listPath) {
		using namespace QuickTimeCodecSvq3Corpus;

		Common::Array<ListEntry> list;
		readList(listPath, list);
		TSM_ASSERT(listPath.c_str(), !list.empty());

		Svq3Movie movie;
		TSM_ASSERT(moviePath.c_str(), movie.open(moviePath));
		Svq3Movie::Track *track = movie.video();
		TSM_ASSERT(moviePath.c_str(), track != nullptr);
		if (!track || list.empty())
			return;

		uint16 width, height;
		movie.sizeOf(track, width, height);
		Common::Array<byte> header, atoms;
		TS_ASSERT(movie.sequenceHeader(track, header));
		extensionAtoms(header, atoms);

		// the factory does not look at the profile or the release
		QuickTime::CodecProfile profile;
		memset(&profile, 0, sizeof(profile));
		const QuickTime::Version version = QuickTime::kVersion5_02;
		Common::ScopedPtr<Image::Codec> codec(QuickTime::createSvq3Codec(profile, width, height, 24, version));
		QuickTime::QtCodec *qtCodec = static_cast<QuickTime::QtCodec *>(codec.get());
		qtCodec->setDescriptionExtensions(atoms.data(), atoms.size());

		uint different = 0;
		int firstDifferent = -1;
		for (uint i = 0; i < list.size(); i++) {
			Common::Array<byte> data;
			TS_ASSERT(movie.sample(track, i, data));
			Common::MemoryReadStream stream(data.data(), data.size());
			const Graphics::Surface *picture = codec->decodeFrame(stream);
			const Common::String hash = picture ? hashText(hashPixels(*picture)) : Common::String("none");
			if (hash != list[i].hash) {
				different++;
				if (firstDifferent < 0)
					firstDifferent = (int)i;
			}
		}

		TSM_ASSERT_EQUALS(moviePath.c_str(), different, 0u);
		TS_WARN(Common::String::format("%s: %u pictures compared, %u different (first %d)", moviePath.c_str(), list.size(), different, firstDifferent).c_str());
	}

	void checkMovie(const Common::String &moviePath, const Common::String &listPath) {
		using namespace QuickTimeCodecSvq3Corpus;

		Common::Array<ListEntry> list;
		readList(listPath, list);
		TSM_ASSERT(listPath.c_str(), !list.empty());

		Svq3Movie movie;
		TSM_ASSERT(moviePath.c_str(), movie.open(moviePath));
		Svq3Movie::Track *track = movie.video();
		TSM_ASSERT(moviePath.c_str(), track != nullptr);
		if (!track || list.empty())
			return;

		uint16 width, height;
		movie.sizeOf(track, width, height);
		Common::Array<byte> header;
		TS_ASSERT(movie.sequenceHeader(track, header));

		QuickTime::Svq3Decoder decoder(width, height);
		TS_ASSERT(decoder.setSequenceHeader(header.data(), header.size()));

		uint different = 0;
		int firstDifferent = -1;
		uint32 next = 0;
		for (uint i = 0; i < list.size(); i++) {
			// the frames are decoded in order from the first; the list only names the ones to
			// compare
			Common::Array<byte> data;
			for (; next <= list[i].sample; next++) {
				TS_ASSERT(movie.sample(track, next, data));
				const bool shown = decoder.decodeFrame(data.data(), data.size());
				if (next == list[i].sample) {
					const Common::String hash = shown ? hashText(hashFrame(decoder.output())) : Common::String("none");
					if (hash != list[i].hash) {
						different++;
						if (firstDifferent < 0)
							firstDifferent = (int)next;
					}
				}
			}
		}

		TSM_ASSERT_EQUALS(moviePath.c_str(), different, 0u);
		TS_WARN(Common::String::format("%s: %u pictures compared, %u different (first %d)", moviePath.c_str(), list.size(), different, firstDifferent).c_str());
	}
};
