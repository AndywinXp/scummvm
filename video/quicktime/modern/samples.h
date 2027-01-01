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

#ifndef VIDEO_QUICKTIME_MODERN_SAMPLES_H
#define VIDEO_QUICKTIME_MODERN_SAMPLES_H

#include "common/array.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/modern/datahandler.h"

namespace QuickTimeModern {

/**
 * The samples of one media: the tables of its 'stbl' atom and the bytes behind
 * them.
 *
 * Samples are counted from 0 here, as in the atoms of common/atoms.h, while
 * the files and the QuickTime API count from 1. Times are in the media time
 * scale. A read goes through the data source of the media, so a movie whose
 * data is in another file reads the same way as one that is not.
 *
 * The numbers are those of the tables of the file. A media of sound in a
 * compressed format (IMA, MACE, MP3) counts its samples in frames while the
 * file holds packets: the conversion from frames to bytes is the business of
 * the sound handler, which knows the description. The shadow sync samples of
 * 'stsh' are not read: QuickTime keeps them for GetMediaShadowSync and never
 * uses them to play.
 *
 * Offsets and sizes are 32 bit numbers, as for the data handlers: a movie
 * with more than 2 GB of data warns when it is opened and what lies beyond
 * 2147483647 bytes is not read.
 *
 * The source keeps no cache of sample data: the media handlers that decode
 * from the same chunk again (the video handler after a seek) keep what they
 * need.
 */
class SampleSource {
public:
	/**
	 * @param media  The parsed media; it must outlive the source.
	 * @param data   The source of the bytes; it must outlive the source.
	 */
	SampleSource(const QuickTime::MediaInfo &media, DataSource &data);

	/**
	 * Read the samples that a data reference of the media holds from another
	 * source than the one of the constructor.
	 *
	 * The sample description of a sample names its data reference (counted from
	 * 1). A media whose references are not all the same file gives each of them a
	 * source here; a sample whose reference has none reads from the source of the
	 * constructor.
	 *
	 * @param dataRefIndex  The reference, counted from 1.
	 * @param data          The source of its bytes; it must outlive this source.
	 */
	void addDataSource(uint32 dataRefIndex, DataSource &data);

	const QuickTime::MediaInfo &media() const { return _media; }
	const QuickTime::SampleTable &table() const { return _media.samples; }

	QuickTime::TimeScale timeScale() const { return _media.timeScale; }

	uint32 sampleCount() const { return _media.samples.sampleCount(); }

	/**
	 * The size of a sample in bytes ('stsz'), 0 for a sample that does not
	 * exist.
	 */
	uint32 sampleSize(uint32 sample) const { return _media.samples.sampleSize(sample); }

	/**
	 * Where a sample is: its offset in the data, its size, its chunk (counted from
	 * 0) and its description id.
	 *
	 * @return false for a sample that no chunk holds
	 */
	bool location(uint32 sample, QuickTime::SampleLocation &location) const { return _media.samples.sampleLocation(sample, location); }

	/** The number of chunks that 'stco' or 'co64' lists. */
	uint32 chunkCount() const { return _media.samples.chunkCount(); }

	/**
	 * A chunk, counted from 0.
	 *
	 * @return false when there is no such chunk
	 */
	bool chunk(uint32 index, QuickTime::ChunkInfo &info) const { return _media.samples.chunk(index, info); }

	bool chunkOfSample(uint32 sample, QuickTime::ChunkInfo &info) const { return _media.samples.chunkOfSample(sample, info); }

	/**
	 * The sample that is current at a media time.
	 *
	 * The time is found in the times of 'stts' alone, as QuickTime does: a
	 * table of sizes that lists fewer samples gives a sample that has a time and
	 * no size, which read() and location() refuse. A duration of 0 in 'stts' is 1.
	 *
	 * @param start      Receives its start time when not 0.
	 * @param duration   Receives its duration when not 0.
	 * @return false for a time that is negative or past the last sample that has
	 *         a time
	 */
	bool sampleAtTime(QuickTime::TimeValue mediaTime, uint32 &sample, QuickTime::TimeValue *start = nullptr, QuickTime::TimeValue *duration = nullptr) const;

	/** The start and the duration of a sample (SampleNumToMediaTime). */
	bool sampleTiming(uint32 sample, QuickTime::TimeValue &start, QuickTime::TimeValue &duration) const;

	/** Whether a sample is a key frame: all of them without an 'stss' atom. */
	bool isSync(uint32 sample) const { return _media.samples.isSyncSample(sample); }

	/**
	 * The key frame at or before a sample (the shadow sync samples of 'stsh'
	 * are not used).
	 *
	 * @return false when there is none
	 */
	bool syncAtOrBefore(uint32 sample, uint32 &sync) const;

	/**
	 * The first key frame after a sample (GetNextInterestingTime with
	 * nextTimeSyncSample).
	 */
	bool syncAfter(uint32 sample, uint32 &sync) const;

	/**
	 * The sample description of a sample, 0 for a sample that no chunk holds.
	 */
	const QuickTime::SampleDescription *description(uint32 sample) const;

	/**
	 * The 1-based id of the description of a sample, 0 when no chunk holds it.
	 */
	uint32 descriptionId(uint32 sample) const;

	/**
	 * Read one sample.
	 *
	 * @param bytes   Receives its bytes: the size that 'stsz' gives; empty after
	 *                an error.
	 * @return kNoErr, kInvalidSampleNum for a sample that does not exist,
	 *         kBadPublicMovieAtom for a sample of no bytes, kEndOfDataReached for
	 *         a sample that the data cannot hold (nothing is allocated for it), or
	 *         the error of the data source
	 */
	QuickTime::ComponentResult read(uint32 sample, Common::Array<byte> &bytes);

	/**
	 * Read samples that are neighbours in one chunk (a sound track reads whole
	 * chunks).
	 *
	 * @param count  How many; the run stops at the end of the chunk and at the
	 *               last sample of the media.
	 * @param bytes  Receives the bytes of the samples that were read.
	 * @param read   Receives how many samples that is, 0 after an error.
	 * @return kNoErr, kInvalidSampleNum when no chunk holds the first sample, or
	 *         what read() answers for the whole range (a range of no bytes is
	 *         kBadPublicMovieAtom as well)
	 */
	QuickTime::ComponentResult readRun(uint32 first, uint32 count, Common::Array<byte> &bytes, uint32 &read);

	/**
	 * Read bytes of the data of a chunk, whatever the sizes of its samples say. A
	 * sound that is compressed in packets counts its samples in frames, so that
	 * the bytes of a stretch of it are the business of the sound handler.
	 *
	 * @param chunk   The chunk, counted from 0.
	 * @param offset  The first byte, counted from the start of the chunk.
	 * @param bytes   Receives them; empty after an error.
	 * @return kNoErr, kInvalidChunkNum for a chunk that does not exist, or what
	 *         read() answers for a range that the data cannot hold
	 */
	QuickTime::ComponentResult readChunkBytes(uint32 chunk, uint32 offset, uint32 size, Common::Array<byte> &bytes);

private:
	struct ExtraSource {
		uint32 dataRefIndex;
		DataSource *data;
	};

	/**
	 * A stretch of samples of one duration, as the entries of 'stts' give them.
	 */
	struct TimeRun {
		uint64 firstSample;
		uint64 start;
		uint32 duration;
		uint64 count;
	};

	const QuickTime::MediaInfo &_media;
	DataSource &_data;
	Common::Array<ExtraSource> _extra;
	Common::Array<TimeRun> _runs;
	uint64 _timedSamples;
	uint64 _timedDuration;

	DataSource &sourceOf(uint32 sample) const;
	QuickTime::ComponentResult readBytes(uint32 sample, uint64 offset, uint64 size, Common::Array<byte> &bytes);
};

} // End of namespace QuickTimeModern

#endif
