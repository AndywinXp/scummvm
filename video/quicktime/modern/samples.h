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
 * them (the sample table media handler of the original, without its caches).
 *
 * Samples are counted from 0 here, as in the atoms of common/atoms.h; the
 * original counted from 1 and the handlers that read the protocol of the
 * component add and take away one. Times are in the media time scale. A read
 * goes through the data source of the media, so a movie whose data is in
 * another file reads the same way as one that is not.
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

	const QuickTime::MediaInfo &media() const { return _media; }
	const QuickTime::SampleTable &table() const { return _media.samples; }

	QuickTime::TimeScale timeScale() const { return _media.timeScale; }

	uint32 sampleCount() const { return _media.samples.sampleCount(); }

	/**
	 * The sample that is current at a media time, MediaTimeToSampleNum of the original.
	 *
	 * @param start      Receives its start time when not 0.
	 * @param duration   Receives its duration when not 0.
	 * @return false for a time that is negative or past the last sample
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
	 * @param bytes   Receives its bytes: the size that 'stsz' gives.
	 * @return kNoErr, kInvalidSampleNum for a sample that does not exist, or the
	 *         error of the data source
	 */
	QuickTime::ComponentResult read(uint32 sample, Common::Array<byte> &bytes);

	/**
	 * Read samples that are neighbours in one chunk (a sound track reads whole
	 * chunks).
	 *
	 * @param count  How many; the run stops at the end of the chunk.
	 * @param bytes  Receives the bytes of the samples that were read.
	 * @param read   Receives how many samples that is.
	 */
	QuickTime::ComponentResult readRun(uint32 first, uint32 count, Common::Array<byte> &bytes, uint32 &read);

private:
	const QuickTime::MediaInfo &_media;
	DataSource &_data;
};

} // End of namespace QuickTimeModern

#endif
