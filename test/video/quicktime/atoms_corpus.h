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

// Compares the atom reader with Common::QuickTimeParser on every movie of the corpus.
// QUICKTIME_TEST_MOVIES names the folder (the folder of test movies, kept outside ScummVM); without
// it the tests pass at once.

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/formats/quicktime.h"
#include "common/memstream.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"
#include "video/quicktime/common/atoms.h"

namespace QuickTimeAtomsCorpus {

typedef Common::Array<Common::String> Lines;

// A stream over a block of memory whose position never leaves the block. The memory stream of the
// library of ScummVM keeps its pointer past the end after a seek there, so the parser of the
// reference, fed a table that does not fit, went on reading from outside the file.
class ReferenceStream : public Common::SeekableReadStream {
public:
	ReferenceStream(const byte *data, uint32 size) : _data(data), _size(size), _pos(0), _eos(false) {}

	uint32 read(void *buffer, uint32 count) override {
		const uint32 available = _size - _pos;
		if (count > available) {
			count = available;
			_eos = true;
		}

		memcpy(buffer, _data + _pos, count);
		_pos += count;
		return count;
	}

	bool eos() const override { return _eos; }
	void clearErr() override { _eos = false; }
	int64 pos() const override { return _pos; }
	int64 size() const override { return _size; }

	bool seek(int64 offset, int whence = SEEK_SET) override {
		int64 target = whence == SEEK_END ? (int64)_size + offset : whence == SEEK_CUR ? (int64)_pos + offset : offset;
		_pos = target < 0 ? 0 : target > (int64)_size ? _size : (uint32)target;
		_eos = false;
		return true;
	}

private:
	const byte *_data;
	uint32 _size;
	uint32 _pos;
	bool _eos;
};

class ReferenceParser : public Common::QuickTimeParser {
public:
	struct Description : public SampleDesc {
		Description(Track *track, uint32 format) : SampleDesc(track, format), isVideo(false), isAudio(false), version(0), depth(0),
			clutId(0), width(0), height(0), channels(0), sampleSize(0), sampleRate(0) {}
		bool isVideo, isAudio;
		uint16 version;
		uint16 depth;
		uint16 clutId;
		uint16 width, height;
		uint16 channels, sampleSize;
		uint32 sampleRate;
	};

	SampleDesc *readSampleDesc(Track *track, uint32 format, uint32 descSize) override {
		if (track->codecType == CODEC_TYPE_VIDEO) {
			Description *d = new Description(track, format);
			d->isVideo = true;
			d->version = _fd->readUint16BE();
			_fd->readUint16BE();
			_fd->readUint32BE();
			_fd->readUint32BE();
			_fd->readUint32BE();
			d->width = _fd->readUint16BE();
			d->height = _fd->readUint16BE();
			if (d->width)
				track->width = d->width;
			if (d->height)
				track->height = d->height;
			_fd->skip(4 + 4 + 4 + 2 + 32);
			d->depth = _fd->readUint16BE();
			d->clutId = _fd->readUint16BE();

			// The description holds a colour table only when its table id is 0 (the other ids name
			// the grey ramps and the default tables), and the atoms that follow start after it.
			byte colorDepth = d->depth & 0x1F;
			bool grey = (d->depth & 0x20) != 0;
			if ((colorDepth == 2 || colorDepth == 4 || colorDepth == 8) && !grey && d->clutId == 0) {
				uint32 colorStart = _fd->readUint32BE();
				_fd->readUint16BE();
				uint16 colorEnd = _fd->readUint16BE();
				for (uint32 j = colorStart; j <= colorEnd && !_fd->eos(); j++)
					_fd->skip(8);
			}
			return d;
		}

		if (track->codecType == CODEC_TYPE_AUDIO) {
			Description *d = new Description(track, format);
			d->isAudio = true;
			d->version = _fd->readUint16BE();
			_fd->readUint16BE();
			_fd->readUint32BE();
			d->channels = _fd->readUint16BE();
			d->sampleSize = _fd->readUint16BE();
			_fd->readUint16BE();
			_fd->readUint16BE();
			d->sampleRate = _fd->readUint32BE() >> 16;
			if (d->version == 1)
				_fd->skip(16);
			return d;
		}

		return nullptr;
	}

	uint32 referenceTimeScale() const { return _timeScale; }
	uint32 referenceDuration() const { return _duration; }

	// The differences between the original and the movie that the atom reader read.
	void compare(const QuickTime::MovieInfo &info, Lines &out) {
		Common::Array<const QuickTime::TrackInfo *> mine;
		for (uint i = 0; i < info.tracks.size(); i++) {
			QuickTime::MediaKind kind = info.tracks[i].media.kind;
			QuickTime::OSType type = info.tracks[i].media.type;
			if (kind == QuickTime::kMediaVideo || kind == QuickTime::kMediaSound || kind == QuickTime::kMediaMusic ||
					type == MKTAG('S', 'T', 'p', 'n') || type == MKTAG('s', 't', 'p', 'n'))
				mine.push_back(&info.tracks[i]);
		}

		if (referenceTimeScale() != (uint32)info.timeScale)
			out.push_back(Common::String::format("movie time scale: %d, reference %u", info.timeScale, referenceTimeScale()));
		if (referenceDuration() != info.duration)
			out.push_back(Common::String::format("movie duration: %u, reference %u", info.duration, referenceDuration()));

		if (mine.size() != _tracks.size()) {
			out.push_back(Common::String::format("track count: %u, reference %u", mine.size(), _tracks.size()));
			return;
		}

		for (uint t = 0; t < _tracks.size(); t++)
			compareTrack(t, *mine[t], *_tracks[t], out);
	}

private:
	static Common::String at(uint track, const char *what) {
		return Common::String::format("track %u %s", track, what);
	}

	template<class A, class B>
	static void check(Lines &out, uint track, const char *what, A mine, B reference) {
		if ((int64)mine != (int64)reference)
			out.push_back(Common::String::format("%s: %lld, reference %lld", at(track, what).c_str(), (long long)mine, (long long)reference));
	}

	void compareTrack(uint index, const QuickTime::TrackInfo &track, const Track &ref, Lines &out) {
		const QuickTime::MediaInfo &media = track.media;
		const QuickTime::SampleTable &table = media.samples;

		CodecType expected = media.kind == QuickTime::kMediaVideo ? CODEC_TYPE_VIDEO :
				media.kind == QuickTime::kMediaSound ? CODEC_TYPE_AUDIO :
				media.kind == QuickTime::kMediaMusic ? CODEC_TYPE_MIDI : CODEC_TYPE_PANO;
		check(out, index, "codec type", expected, ref.codecType);
		check(out, index, "media time scale", media.timeScale ? media.timeScale : info_timeScale(), ref.timeScale);
		check(out, index, "media duration", media.duration, ref.mediaDuration);
		check(out, index, "track duration", track.duration, ref.duration);

		check(out, index, "stts entries", table.timeToSample.size(), ref.timeToSampleCount);
		if (table.timeToSample.size() == (uint)ref.timeToSampleCount) {
			for (uint i = 0; i < table.timeToSample.size(); i++) {
				check(out, index, "stts count", table.timeToSample[i].count, ref.timeToSample[i].count);
				check(out, index, "stts duration", table.timeToSample[i].duration, ref.timeToSample[i].duration);
			}
		}
		check(out, index, "timed samples", table.timedSampleCount(), ref.frameCount);

		check(out, index, "stsc entries", table.sampleToChunk.size(), ref.sampleToChunkCount);
		if (table.sampleToChunk.size() == ref.sampleToChunkCount) {
			for (uint i = 0; i < table.sampleToChunk.size(); i++) {
				check(out, index, "stsc first chunk", table.sampleToChunk[i].firstChunk, ref.sampleToChunk[i].first);
				check(out, index, "stsc samples per chunk", table.sampleToChunk[i].samplesPerChunk, ref.sampleToChunk[i].count);
				check(out, index, "stsc description", table.sampleToChunk[i].descriptionId, ref.sampleToChunk[i].id);
			}
		}

		check(out, index, "constant sample size", table.constantSize, ref.sampleSize);
		check(out, index, "sample count", table.declaredSamples, ref.sampleCount);
		if (!ref.sampleSize && ref.sampleSizes && table.sizes.size() == ref.sampleCount) {
			for (uint i = 0; i < table.sizes.size(); i++) {
				if (table.sizes[i] != ref.sampleSizes[i]) {
					out.push_back(Common::String::format("%s %u: %u, reference %u", at(index, "sample size").c_str(), i, table.sizes[i], ref.sampleSizes[i]));
					break;
				}
			}
		}

		check(out, index, "chunk count", table.chunkOffsets.size(), ref.chunkCount);
		if (table.chunkOffsets.size() == ref.chunkCount) {
			for (uint i = 0; i < table.chunkOffsets.size(); i++) {
				if (table.chunkOffsets[i] != ref.chunkOffsets[i]) {
					out.push_back(Common::String::format("%s %u: %llu, reference %u", at(index, "chunk offset").c_str(), i,
							(unsigned long long)table.chunkOffsets[i], ref.chunkOffsets[i]));
					break;
				}
			}
		}

		check(out, index, "sync samples", table.syncSamples.size(), ref.keyframeCount);
		if (table.syncSamples.size() == ref.keyframeCount) {
			for (uint i = 0; i < table.syncSamples.size(); i++) {
				if (table.syncSamples[i] != ref.keyframes[i]) {
					out.push_back(Common::String::format("%s %u: %u, reference %u", at(index, "sync sample").c_str(), i,
							table.syncSamples[i], ref.keyframes[i]));
					break;
				}
			}
		}

		// the edit list; a track without one has a single edit that covers it
		if (!track.hasEditList) {
			check(out, index, "implicit edits", ref.editList.size(), 1);
		} else {
			check(out, index, "edits", track.edits.size(), ref.editList.size());
			if (track.edits.size() == ref.editList.size()) {
				for (uint i = 0; i < track.edits.size(); i++) {
					check(out, index, "edit duration", track.edits[i].duration, ref.editList[i].trackDuration);
					check(out, index, "edit media time", track.edits[i].mediaTime, ref.editList[i].mediaTime);
					check(out, index, "edit rate", track.edits[i].rate, (int64)(ref.editList[i].mediaRate.toDouble() * 65536.0 + 0.5));
				}
			}
		}

		check(out, index, "descriptions", table.descriptions.size(), ref.sampleDescs.size());
		if (table.descriptions.size() == ref.sampleDescs.size()) {
			for (uint i = 0; i < table.descriptions.size(); i++) {
				const QuickTime::SampleDescription &d = table.descriptions[i];
				const Description *r = static_cast<const Description *>(ref.sampleDescs[i]);
				if (!r)
					continue;

				check(out, index, "description format", d.format, r->getCodecTag());
				if (r->isVideo) {
					check(out, index, "video depth", d.video.depth, r->depth);
					check(out, index, "video clut id", (uint16)d.video.clutId, r->clutId);
					check(out, index, "video width", d.video.width, r->width);
					check(out, index, "video height", d.video.height, r->height);
				} else if (r->isAudio) {
					check(out, index, "sound channels", d.sound.channels, r->channels);
					check(out, index, "sound sample size", d.sound.sampleSize, r->sampleSize);
					check(out, index, "sound rate", d.sound.sampleRate >> 16, r->sampleRate);
					check(out, index, "sound version", d.sound.version, r->version);
				}
			}
		}
	}

	uint32 info_timeScale() const { return _timeScale; }
};

inline bool hasZeroMatrixScale(const QuickTime::MovieInfo &info) {
	if (info.matrix.m[0][0] == 0 || info.matrix.m[1][1] == 0)
		return true;
	for (uint i = 0; i < info.tracks.size(); i++) {
		if (info.tracks[i].matrix.m[0][0] == 0 || info.tracks[i].matrix.m[1][1] == 0)
			return true;
	}
	return false;
}

} // End of namespace QuickTimeAtomsCorpus

class QuickTimeAtomsCorpusTestSuite : public CxxTest::TestSuite {
public:
	QuickTimeAtomsCorpusTestSuite() : _systemInstalled(false) {}

	void setUp() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (!QuickTimeAtomsFiles::corpusFolder().empty()) {
			Common::install_null_g_system();
			_systemInstalled = true;
		}
#endif
	}

	void tearDown() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (_systemInstalled)
			Common::uninstall_null_g_system();
#endif
		_systemInstalled = false;
	}

	// The differences that come from what the original does not read or does not check.
	static bool accepted(const Common::String &name, const Common::String &difference) {
		struct Case {
			const char *file;
			const char *difference;  // the start of the line
			const char *reason;
		};

		static const Case cases[] = {
			{"robustness/child_larger_than_parent.mov", "track count",
					"the reference drops the whole 'trak' whose 'mdia' claims more than its parent holds; the atom reader keeps what is there"},
			{"robustness/moov_size_overflow.mov", "the reference refuses", "'moov' larger than the file: the atom reader reads what the file holds"},
			{"robustness/truncated_inside_moov.mov", "the reference refuses", "'moov' cut short: the atom reader reads what the file holds"},
			{"robustness/stsz_count_too_large.mov", "the reference refuses",
					"'stsz' declares 5 million entries: the atom reader keeps the entries that are there"},
			{"robustness/mvhd_timescale_zero.mov", "the atom reader refuses", "a movie time scale of 0 is refused (the original refuses it too)"},
			{"structure/layout_cmov_zlib.mov", "the atom reader refuses",
					"the original of 2.12 opens no compressed movie header, which the reference reads"},
			{"structure/co64_offsets.mov", "track 0 chunk count", "the reference does not read 'co64'"},
			{"structure/layout_mdat64.mov", "the reference refuses", "the reference does not read 64 bit atom sizes"}
		};

		for (uint i = 0; i < ARRAYSIZE(cases); i++) {
			if (name == cases[i].file && difference.hasPrefix(cases[i].difference))
				return true;
		}
		return false;
	}

	void test_every_movie_agrees_with_the_reference_parser() {
		Common::String folder = QuickTimeAtomsFiles::corpusFolder();
		if (folder.empty() || !_systemInstalled)
			return;

		Common::Array<Common::String> paths;
		Common::Path folderPath(folder);
		Common::FSNode folderNode(folderPath);
		QuickTimeAtomsFiles::collect(folderNode, paths);
		TS_ASSERT(!paths.empty());

		uint compared = 0;
		uint bothRefused = 0;
		uint differing = 0;
		uint skipped = 0;
		Common::String report;
		Common::String notCompared;

		for (uint i = 0; i < paths.size(); i++) {
			Common::Array<byte> bytes;
			if (!QuickTimeAtomsFiles::readWholeFile(paths[i], bytes)) {
				skipped++;
				notCompared += "  " + paths[i] + " (unreadable)\n";
				continue;
			}

			Common::String name = paths[i];
			if (name.size() > folder.size())
				name = Common::String(name.c_str() + folder.size() + 1);

			QuickTime::MovieInfo info;
			Common::MemoryReadStream stream(bytes.data(), bytes.size());
			bool mineOk = QuickTime::parse(&stream, QuickTime::kVersion2_12, info);

			// the original divides by the scale of every matrix and asserts on 0
			if (mineOk && QuickTimeAtomsCorpus::hasZeroMatrixScale(info)) {
				skipped++;
				notCompared += "  " + name + " (zero matrix scale)\n";
				continue;
			}

			QuickTimeAtomsCorpus::ReferenceParser reference;
			QuickTimeAtomsCorpus::ReferenceStream referenceStream(bytes.data(), bytes.size());
			bool referenceOk = reference.parseStream(&referenceStream, DisposeAfterUse::NO);

			QuickTimeAtomsCorpus::Lines differences;
			if (referenceOk && mineOk) {
				reference.compare(info, differences);
				compared++;
			} else if (referenceOk != mineOk) {
				differences.push_back(Common::String::format("%s refuses the file", referenceOk ? "the atom reader" : "the reference"));
			} else {
				bothRefused++;
			}

			Common::Array<Common::String> unexpected;
			for (uint d = 0; d < differences.size(); d++) {
				if (!accepted(name, differences[d]))
					unexpected.push_back(differences[d]);
			}

			if (!unexpected.empty()) {
				differing++;
				report += "  " + name + "\n";
				for (uint d = 0; d < unexpected.size() && d < 6; d++)
					report += "    " + unexpected[d] + "\n";
			}
		}

		Common::String summary = Common::String::format("%u movies, %u compared, %u refused by both, %u differ, %u not compared\n",
				paths.size(), compared, bothRefused, differing, skipped);
		TS_WARN((summary + notCompared + report).c_str());
		TS_ASSERT_EQUALS(differing, 0u);
	}

private:
	bool _systemInstalled;
};
