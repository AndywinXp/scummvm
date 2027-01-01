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

#include "video/quicktime/modern/samples.h"

#include "common/util.h"

#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The data handlers name offsets and sizes with 32 bit numbers
const uint64 kLargestOffset = 0x7FFFFFFF;

// When a data handler does not know the size of its data, a read still may not ask for more than
// this
const uint64 kLargestUnboundedRead = 256 * 1024 * 1024;

} // End of anonymous namespace

SampleSource::SampleSource(const MediaInfo &media, DataSource &data) : _media(media), _data(data), _timedSamples(0), _timedDuration(0) {
	// The runs of samples of one duration: a duration that is not above 0 counts as one tick
	for (uint i = 0; i < media.samples.timeToSample.size(); i++) {
		const TimeToSampleEntry &entry = media.samples.timeToSample[i];
		TimeRun run;
		run.firstSample = _timedSamples;
		run.start = _timedDuration;
		run.duration = (int32)entry.duration <= 0 ? 1 : entry.duration;
		run.count = entry.count;
		_runs.push_back(run);
		_timedSamples += entry.count;
		_timedDuration += (uint64)entry.count * run.duration;
	}
}

void SampleSource::addDataSource(uint32 dataRefIndex, DataSource &data) {
	for (uint i = 0; i < _extra.size(); i++) {
		if (_extra[i].dataRefIndex == dataRefIndex) {
			_extra[i].data = &data;
			return;
		}
	}

	ExtraSource extra;
	extra.dataRefIndex = dataRefIndex;
	extra.data = &data;
	_extra.push_back(extra);
}

bool SampleSource::sampleAtTime(TimeValue mediaTime, uint32 &sample, TimeValue *start, TimeValue *duration) const {
	if (mediaTime < 0 || (uint64)mediaTime >= _timedDuration)
		return false;

	// The last run that starts at or before the time: the runs that are empty start where the next
	// one does
	uint low = 0;
	uint high = _runs.size();
	while (high - low > 1) {
		const uint middle = (low + high) / 2;
		if (_runs[middle].start <= (uint64)mediaTime)
			low = middle;
		else
			high = middle;
	}

	const TimeRun &run = _runs[low];
	const uint64 offset = ((uint64)mediaTime - run.start) / run.duration;
	sample = (uint32)(run.firstSample + offset);
	if (start)
		*start = (TimeValue)(run.start + offset * run.duration);

	if (duration)
		*duration = (TimeValue)run.duration;

	return true;
}

bool SampleSource::sampleTiming(uint32 sample, TimeValue &start, TimeValue &duration) const {
	if (sample >= sampleCount() || sample >= _timedSamples)
		return false;

	uint low = 0;
	uint high = _runs.size();
	while (high - low > 1) {
		const uint middle = (low + high) / 2;
		if (_runs[middle].firstSample <= sample)
			low = middle;
		else
			high = middle;
	}

	const TimeRun &run = _runs[low];
	start = (TimeValue)(run.start + (sample - run.firstSample) * run.duration);
	duration = (TimeValue)run.duration;
	return true;
}

bool SampleSource::syncAtOrBefore(uint32 sample, uint32 &sync) const {
	return _media.samples.syncSampleAtOrBefore(sample, sync);
}

bool SampleSource::syncAfter(uint32 sample, uint32 &sync) const {
	return _media.samples.syncSampleAfter(sample, sync);
}

const SampleDescription *SampleSource::description(uint32 sample) const {
	return _media.samples.description(descriptionId(sample));
}

uint32 SampleSource::descriptionId(uint32 sample) const {
	SampleLocation where = SampleLocation();
	return _media.samples.sampleLocation(sample, where) ? where.descriptionId : 0;
}

DataSource &SampleSource::sourceOf(uint32 sample) const {
	if (!_extra.empty()) {
		const SampleDescription *info = description(sample);
		for (uint i = 0; info && i < _extra.size(); i++) {
			if (_extra[i].dataRefIndex == info->dataRefIndex)
				return *_extra[i].data;
		}
	}

	return _data;
}

ComponentResult SampleSource::readBytes(uint32 sample, uint64 offset, uint64 size, Common::Array<byte> &bytes) {
	bytes.clear();

	// QuickTime refuses to hand out a reference to a range of samples that has no bytes
	if (size == 0)
		return kBadPublicMovieAtom;

	// A size that the data cannot hold is refused before anything is allocated for it
	DataSource &source = sourceOf(sample);
	const int32 reported = source.size();
	const uint64 available = reported > 0 ? (uint64)reported : 0;
	if (offset > kLargestOffset || size > kLargestOffset || offset + size > kLargestOffset)
		return kEndOfDataReached;

	if (available != 0 ? offset + size > available : size > kLargestUnboundedRead)
		return kEndOfDataReached;

	bytes.resize((uint)size);
	const ComponentResult error = source.read(bytes.data(), (int32)offset, (int32)size);
	if (error != kNoErr)
		bytes.clear();

	return error;
}

ComponentResult SampleSource::read(uint32 sample, Common::Array<byte> &bytes) {
	SampleLocation where = SampleLocation();
	if (!_media.samples.sampleLocation(sample, where)) {
		bytes.clear();
		return kInvalidSampleNum;
	}

	return readBytes(sample, where.offset, where.size, bytes);
}

ComponentResult SampleSource::readChunkBytes(uint32 chunk, uint32 offset, uint32 size, Common::Array<byte> &bytes) {
	bytes.clear();

	ChunkInfo info;
	if (!_media.samples.chunk(chunk, info))
		return kInvalidChunkNum;

	return readBytes(info.firstSample, info.offset + offset, size, bytes);
}

ComponentResult SampleSource::readRun(uint32 first, uint32 count, Common::Array<byte> &bytes, uint32 &read) {
	read = 0;
	bytes.clear();

	SampleLocation where = SampleLocation();
	ChunkInfo chunkInfo;
	if (!_media.samples.sampleLocation(first, where) || !_media.samples.chunk(where.chunk, chunkInfo))
		return kInvalidSampleNum;

	const uint64 inChunk = (uint64)chunkInfo.firstSample + chunkInfo.sampleCount - first;
	const uint32 run = (uint32)MIN<uint64>(MIN<uint64>(count, inChunk), sampleCount() - first);
	if (run == 0)
		return kNoErr;

	uint64 size = 0;
	for (uint32 i = 0; i < run; i++)
		size += _media.samples.sampleSize(first + i);

	const ComponentResult error = readBytes(first, where.offset, size, bytes);
	if (error == kNoErr)
		read = run;

	return error;
}

} // End of namespace QuickTimeModern
