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

#ifndef VIDEO_QUICKTIME_MODERN_AVI_MEDIA_H
#define VIDEO_QUICKTIME_MODERN_AVI_MEDIA_H

#include "common/array.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/types.h"

namespace QuickTimeModern {

/**
 * Check whether two sample descriptions are the same: the same format, the
 * same fields of the kind of the description and the same extensions.
 */
bool sameSampleDescription(const QuickTime::SampleDescription &a, const QuickTime::SampleDescription &b);

/**
 * The tables of the samples of one media, made as the Movie Toolbox makes
 * them when samples that are in a file are added to a media one after the
 * other.
 *
 * Every addition names where the bytes of its samples are, how many there are,
 * how long each one lasts and which description they use. The descriptions
 * are kept once each: a description that is the same as one that was added
 * before takes its place. Samples whose bytes follow those of the chunk that
 * was added before, with the same description, join that chunk; the others
 * start a chunk. The sync samples are listed only when some sample is not one.
 */
class AviMediaTable {
public:
	AviMediaTable();

	/**
	 * The place that a description has in the media, counted from 1; it is
	 * added when the media has none like it.
	 */
	uint32 descriptionId(const QuickTime::SampleDescription &description);

	/**
	 * Add samples that are in the file.
	 *
	 * @param offset          Where their bytes start.
	 * @param bytes           How many bytes they take together.
	 * @param duration        How long each sample lasts, in the time scale of the media.
	 * @param notSync         Whether they depend on the samples before them.
	 * @return kNoErr, or kInvalidDuration for a duration of 0 or kParamErr for samples of no size
	 */
	QuickTime::ComponentResult addSamples(uint64 offset, uint32 bytes, uint32 duration, uint32 sampleCount, uint32 descriptionId, bool notSync);

	/**
	 * The sum of the durations of the samples, in the time scale of the media.
	 */
	uint64 duration() const { return _duration; }

	uint64 sampleCount() const { return _samples; }

	uint32 descriptionCount() const { return _descriptions.size(); }

	/**
	 * Put the tables into a sample table of a media and make it ready.
	 *
	 * @param constantSize  The size of every sample for a media of sound, 0 for
	 *                      a media that lists the size of each sample.
	 */
	void fill(QuickTime::SampleTable &table, uint32 constantSize) const;

private:
	/** One addition. */
	struct Run {
		uint64 offset;
		uint32 bytes;
		uint32 duration;
		uint32 samples;
		uint32 descriptionId;
		bool notSync;
	};

	Common::Array<QuickTime::SampleDescription> _descriptions;
	Common::Array<Run> _runs;
	uint64 _duration;
	uint64 _samples;
};

} // End of namespace QuickTimeModern

#endif
