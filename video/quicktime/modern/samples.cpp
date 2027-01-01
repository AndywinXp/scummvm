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

#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

SampleSource::SampleSource(const MediaInfo &media, DataSource &data) : _media(media), _data(data) {
}

bool SampleSource::sampleAtTime(TimeValue mediaTime, uint32 &sample, TimeValue *start, TimeValue *duration) const {
	if (mediaTime < 0 || sampleCount() == 0)
		return false;

	sample = _media.samples.sampleAtTime(mediaTime);

	uint64 begin = 0;
	uint32 length = 0;
	if (!_media.samples.sampleTiming(sample, begin, length))
		return false;

	if (start)
		*start = (TimeValue)begin;

	if (duration)
		*duration = (TimeValue)length;

	return (uint64)mediaTime < begin + length;
}

bool SampleSource::sampleTiming(uint32 sample, TimeValue &start, TimeValue &duration) const {
	uint64 begin = 0;
	uint32 length = 0;
	if (!_media.samples.sampleTiming(sample, begin, length))
		return false;

	start = (TimeValue)begin;
	duration = (TimeValue)length;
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
	SampleLocation location;
	return _media.samples.sampleLocation(sample, location) ? location.descriptionId : 0;
}

ComponentResult SampleSource::read(uint32 sample, Common::Array<byte> &bytes) {
	SampleLocation location;
	if (!_media.samples.sampleLocation(sample, location))
		return kInvalidSampleNum;

	bytes.resize(location.size);
	if (location.size == 0)
		return kNoErr;

	return _data.read(bytes.data(), (int32)location.offset, (int32)location.size);
}

ComponentResult SampleSource::readRun(uint32 first, uint32 count, Common::Array<byte> &bytes, uint32 &read) {
	read = 0;
	bytes.clear();
	return kInvalidSampleNum;
}

} // End of namespace QuickTimeModern
