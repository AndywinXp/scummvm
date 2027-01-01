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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_MEDIA_REFERENCE_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_MODERN_MEDIA_REFERENCE_SUPPORT_H

// The answers of the sample tables and of the media handler to a list of questions, as one line of
// text for each question, and the hashes of the same lines in the output of the original QuickTime
// engine for the same movie: a list of hashes for each movie of the corpus and each group of
// questions of a track. QUICKTIME_SAMPLE_REFERENCE names the folder of the lists (one file for each
// release) and QUICKTIME_TEST_MOVIES the corpus; the tests pass at once without them. To look at a
// difference: QUICKTIME_REFERENCE_ONLY narrows the comparison to the movies whose name has the
// given part, QUICKTIME_REFERENCE_ALL tells every difference and not only the first twelve, and
// QUICKTIME_REFERENCE_KEEP names a file that receives the text of the first group that differs
// (QUICKTIME_REFERENCE_KEEP_TAG narrows it to the groups whose tag starts with the given text).

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include "common/md5.h"
#include "common/memstream.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_media_support.h"

namespace QuickTimeModernMediaTest {

/** One line of a list of hashes: a group of questions of a movie. */
struct ReferenceEntry {
	Common::String movie;
	Common::String tag;
	uint lines;
	Common::String md5;
	ReferenceEntry() : lines(0) {}
};

inline Common::String md5Of(const Common::String &text) {
	Common::MemoryReadStream stream((const byte *)text.c_str(), text.size());
	return Common::computeStreamMD5AsString(stream);
}

/**
 * Read a list of hashes: movie, group, number of lines and md5, separated by
 * tabs.
 */
inline bool loadReference(const Common::String &path, Common::Array<ReferenceEntry> &entries) {
	Common::Array<byte> bytes;
	if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
		return false;

	uint start = 0;
	for (uint i = 0; i <= bytes.size(); i++) {
		if (i < bytes.size() && bytes[i] != '\n')
			continue;

		Common::String line((const char *)bytes.data() + start, i - start);
		start = i + 1;
		Common::Array<Common::String> parts;
		uint from = 0;
		for (uint k = 0; k <= line.size(); k++) {
			if (k == line.size() || line[k] == '\t') {
				parts.push_back(Common::String(line.c_str() + from, k - from));
				from = k + 1;
			}
		}

		if (parts.size() != 4)
			continue;

		ReferenceEntry entry;
		entry.movie = parts[0];
		entry.tag = parts[1];
		entry.lines = (uint)atoi(parts[2].c_str());
		entry.md5 = parts[3];
		entries.push_back(entry);
	}

	return true;
}

struct CorpusMovie {
	Common::Array<byte> file;
	QuickTime::MovieInfo info;
	bool parsed;
	CorpusMovie() : parsed(false) {}

	bool load(const Common::String &path, QuickTime::Version version) {
		parsed = false;
		if (!QuickTimeAtomsFiles::readWholeFile(path, file))
			return false;

		Common::MemoryReadStream stream(file.data(), file.size());
		info = QuickTime::MovieInfo();
		parsed = QuickTime::parse(&stream, version, info);
		return parsed;
	}
};

inline void adoptTrack(FakeHost &host, const CorpusMovie &movie, uint trackIndex) {
	host._movieInfo = movie.info;
	host._track = movie.info.tracks[trackIndex];
	host._movieScale = movie.info.timeScale;
	host._movieDuration = (QuickTime::TimeValue)movie.info.duration;
	host._file = movie.file;
	const uint32 id = host._streams.add(new Common::MemoryReadStream(host._file.data(), host._file.size()), DisposeAfterUse::NO);
	QuickTime::ComponentResult error = 0;
	host._data.reset(QuickTimeModern::DataSource::open(host._manager, QuickTimeModern::StreamTable::referenceTo(id), error));
	host._samples.reset(new QuickTimeModern::SampleSource(host._track.media, *host._data));
	host._edits.build(host._track.edits, host._track.hasEditList, (QuickTime::TimeValue)host._track.duration, host._movieScale, host._track.media.timeScale,
		(QuickTime::TimeValue)host._track.media.duration);
}

/**
 * Whether a track is sound in a format that is made of packets: the sound media converts the frames
 * of such a format to bytes with the description, which gives the original engine of a single frame
 * the size 0, and answers for the interesting times itself. That is the business of the sound
 * handler: the table of the media keeps the numbers of the file.
 */
inline bool isPacketSound(const QuickTime::TrackInfo &track) {
	if (track.media.kind != QuickTime::kMediaSound || track.media.samples.descriptions.empty())
		return false;

	const QuickTime::OSType plain[] = {MKTAG('r', 'a', 'w', ' '), MKTAG('t', 'w', 'o', 's'), MKTAG('s', 'o', 'w', 't'), MKTAG('i', 'n', '2', '4'),
		MKTAG('i', 'n', '3', '2'), MKTAG('f', 'l', '3', '2'), MKTAG('f', 'l', '6', '4'), MKTAG('u', 'l', 'a', 'w'), MKTAG('a', 'l', 'a', 'w'),
		MKTAG('N', 'O', 'N', 'E')};
	for (uint i = 0; i < ARRAYSIZE(plain); i++) {
		if (track.media.samples.descriptions[0].format == plain[i])
			return false;
	}

	return true;
}

/**
 * Whether the answers of the generic handler are the ones that the original engine gives for the
 * track: the pictures of a video track and the frames of a sound track in a plain format. The other
 * media (text, sprites, tweens...) have handlers that answer by themselves.
 */
inline bool answersGenerically(const QuickTime::TrackInfo &track) {
	return track.media.kind == QuickTime::kMediaVideo || (track.media.kind == QuickTime::kMediaSound && !isPacketSound(track));
}

inline QuickTimeModern::MediaInit initOf(const FakeHost &host) {
	QuickTimeModern::MediaInit init;
	init.movieTimeScale = host._movieScale;
	init.mediaTimeScale = host._track.media.timeScale;
	init.movieDuration = host._movieDuration;
	init.trackDuration = host._edits.duration();
	init.mediaDuration = (QuickTime::TimeValue)host._track.media.duration;
	init.width = host._track.width;
	init.height = host._track.height;
	init.displayMatrix = host._matrix;
	return init;
}

inline Common::String summaryText(int track, const FakeHost &host) {
	const QuickTime::MediaInfo &media = host._track.media;
	const QuickTime::OSType type = media.type;
	return Common::String::format("K%d\t%c%c%c%c\t%d\t%d\t%d\t%d\n", track, (char)(type >> 24), (char)(type >> 16), (char)(type >> 8), (char)type,
		(int)media.samples.sampleCount(), (int)media.samples.descriptions.size(), (int)media.timeScale, (int)media.duration);
}

inline Common::String probeLine(int track, QuickTimeModern::SampleSource &samples, QuickTime::TimeValue time, QuickTime::TimeValue &start,
		QuickTime::TimeValue &duration, bool &ok) {
	uint32 sample = 0;
	QuickTime::TimeValue sampleStart = 0, sampleDuration = 0;
	QuickTime::SampleLocation where;
	// The original engine builds the reference of a sample from its description too, and fails when
	// the table names one that is not there or when the sample has no bytes
	ok = samples.sampleAtTime(time, sample, &sampleStart, &sampleDuration) && samples.location(sample, where) && where.size != 0 &&
		samples.description(sample) != nullptr;
	if (!ok)
		return Common::String::format("P%d\t%d\tE\n", track, (int)time);

	start = sampleStart;
	duration = sampleDuration;
	return Common::String::format("P%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\n", track, (int)time, (int)(int32)where.offset, (int)where.size, (int)sampleStart,
		(int)sampleDuration, (int)where.descriptionId, samples.isSync(sample) ? 0 : 1);
}

/**
 * The walk over the samples with a few interior probes and the edges, which
 * finds the start of every sample.
 */
inline Common::String probeText(int track, FakeHost &host, Common::Array<QuickTime::TimeValue> &starts) {
	QuickTimeModern::SampleSource &samples = host.samples();
	const QuickTime::TimeValue duration = (QuickTime::TimeValue)host._track.media.duration;
	Common::String text;
	QuickTime::TimeValue time = 0;
	starts.clear();
	for (int n = 0; n < 5000 && time < duration; n++) {
		QuickTime::TimeValue start = 0, length = 0, other1 = 0, other2 = 0;
		bool ok = false;
		bool ignored = false;
		text += probeLine(track, samples, time, start, length, ok);
		if (!ok || length <= 0)
			break;

		starts.push_back(start);
		if (n < 8 || n % 16 == 0) {
			text += probeLine(track, samples, start + length - 1, other1, other2, ignored);
			if (start > 0)
				text += probeLine(track, samples, start - 1, other1, other2, ignored);
		}

		time = start + length;
	}

	const QuickTime::TimeValue edges[] = {-1, duration - 1, duration, duration + 1, duration + 1000};
	for (uint i = 0; i < ARRAYSIZE(edges); i++) {
		QuickTime::TimeValue a = 0, b = 0;
		bool ignored = false;
		text += probeLine(track, samples, edges[i], a, b, ignored);
	}

	return text;
}

/** The times that the next interesting time of the media is asked at. */
inline Common::Array<QuickTime::TimeValue> interestingTimes(QuickTime::TimeValue duration, const Common::Array<QuickTime::TimeValue> &starts) {
	Common::Array<QuickTime::TimeValue> times;
	times.push_back(0);
	times.push_back(1);
	times.push_back(duration / 3);
	times.push_back(duration / 2);
	times.push_back(duration - 2);
	times.push_back(duration - 1);
	times.push_back(duration);
	for (uint i = 0; i < starts.size() && i < 6; i++) {
		times.push_back(starts[i]);
		times.push_back(starts[i] + 1);
	}

	for (uint i = starts.size() > 3 ? starts.size() - 3 : 0; i < starts.size(); i++)
		times.push_back(starts[i]);

	return times;
}

inline Common::String nextInterestingText(int track, RecordingHandler &handler, const FakeHost &host, const Common::Array<QuickTime::TimeValue> &starts,
		uint32 flags, QuickTime::Fixed rate) {
	const QuickTime::TimeValue duration = (QuickTime::TimeValue)host._track.media.duration;
	const Common::Array<QuickTime::TimeValue> times = interestingTimes(duration, starts);
	Common::String text;
	for (uint i = 0; i < times.size(); i++) {
		if (times[i] < 0 || times[i] > duration) {
			text += Common::String::format("N%d_%d_%d\t%d\tE\n", track, (int)flags, (int)rate, (int)times[i]);
			continue;
		}

		QuickTime::TimeValue length = -2;
		const QuickTime::TimeValue found = handler.nextInterestingTime(flags, times[i], rate, &length);
		text += Common::String::format("N%d_%d_%d\t%d\t%d\t%d\n", track, (int)flags, (int)rate, (int)times[i], (int)found, (int)length);
	}

	return text;
}

inline Common::String trackNextText(int track, RecordingHandler &handler, const FakeHost &host, QuickTime::Fixed rate) {
	const QuickTime::TimeValue duration = host._edits.duration();
	Common::Array<QuickTime::TimeValue> times;
	times.push_back(0);
	times.push_back(1);
	times.push_back(duration / 3);
	times.push_back(duration / 2);
	times.push_back(duration - 2);
	times.push_back(duration - 1);
	times.push_back(duration);
	for (int k = 1; k < 24; k++)
		times.push_back(duration * k / 24);

	Common::String text;
	for (uint i = 0; i < times.size(); i++) {
		if (times[i] < 0 || times[i] > duration) {
			text += Common::String::format("T%d_%d\t%d\tE\n", track, (int)rate, (int)times[i]);
			continue;
		}

		QuickTime::TimeValue length = -2;
		const QuickTime::TimeValue found = handler.nextSampleChange(times[i], rate, &length);
		text += Common::String::format("T%d_%d\t%d\t%d\t%d\n", track, (int)rate, (int)times[i], (int)found, (int)(rate < 0 ? length : 0));
	}

	return text;
}

/**
 * Write the text of a group that did not match, for a look at it next to what
 * the original engine says; the file is reused.
 */
inline void keepForLook(const Common::String &text) {
	const Common::String path = QuickTimeAtomsFiles::environmentValue("QUICKTIME_REFERENCE_KEEP");
	if (path.empty())
		return;

	Common::Path filePath(path);
	Common::FSNode node(filePath);
	Common::WriteStream *stream = node.createWriteStream();
	if (!stream)
		return;

	stream->write(text.c_str(), text.size());
	delete stream;
}

} // End of namespace QuickTimeModernMediaTest

#endif
