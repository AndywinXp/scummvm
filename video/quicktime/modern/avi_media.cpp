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

#include "video/quicktime/modern/avi_media.h"

#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

bool sameColorTable(const ColorTable &a, const ColorTable &b) {
	if (a.seed != b.seed || a.flags != b.flags || a.entries.size() != b.entries.size())
		return false;

	for (uint i = 0; i < a.entries.size(); i++) {
		if (a.entries[i].value != b.entries[i].value || a.entries[i].red != b.entries[i].red || a.entries[i].green != b.entries[i].green ||
				a.entries[i].blue != b.entries[i].blue)
			return false;
	}

	return true;
}

bool sameVideoFields(const VideoFields &a, const VideoFields &b) {
	return a.version == b.version && a.revision == b.revision && a.vendor == b.vendor && a.temporalQuality == b.temporalQuality &&
		a.spatialQuality == b.spatialQuality && a.width == b.width && a.height == b.height && a.hRes == b.hRes && a.vRes == b.vRes &&
		a.dataSize == b.dataSize && a.frameCount == b.frameCount && a.compressorName == b.compressorName && a.depth == b.depth &&
		a.clutId == b.clutId && a.hasColorTable == b.hasColorTable && sameColorTable(a.colorTable, b.colorTable);
}

bool sameSoundFields(const SoundFields &a, const SoundFields &b) {
	return a.version == b.version && a.revision == b.revision && a.vendor == b.vendor && a.channels == b.channels &&
		a.sampleSize == b.sampleSize && a.compressionId == b.compressionId && a.packetSize == b.packetSize && a.sampleRate == b.sampleRate &&
		a.samplesPerPacket == b.samplesPerPacket && a.bytesPerPacket == b.bytesPerPacket && a.bytesPerFrame == b.bytesPerFrame &&
		a.bytesPerSample == b.bytesPerSample && a.formatFlags == b.formatFlags;
}

} // End of anonymous namespace

bool sameSampleDescription(const SampleDescription &a, const SampleDescription &b) {
	if (a.kind != b.kind || a.format != b.format || a.dataRefIndex != b.dataRefIndex || a.extensions.size() != b.extensions.size())
		return false;

	for (uint i = 0; i < a.extensions.size(); i++) {
		if (a.extensions[i].type != b.extensions[i].type || a.extensions[i].data != b.extensions[i].data)
			return false;
	}

	return a.kind == kMediaSound ? sameSoundFields(a.sound, b.sound) : sameVideoFields(a.video, b.video);
}

AviMediaTable::AviMediaTable() : _duration(0), _samples(0) {
}

uint32 AviMediaTable::descriptionId(const SampleDescription &description) {
	for (uint i = 0; i < _descriptions.size(); i++) {
		if (sameSampleDescription(_descriptions[i], description))
			return i + 1;
	}

	_descriptions.push_back(description);
	return _descriptions.size();
}

ComponentResult AviMediaTable::addSamples(uint64 offset, uint32 bytes, uint32 duration, uint32 sampleCount, uint32 descriptionId, bool notSync) {
	if (duration == 0)
		return kInvalidDuration;

	if (bytes == 0 || sampleCount == 0 || descriptionId == 0 || descriptionId > _descriptions.size())
		return kParamErr;

	Run run;
	run.offset = offset;
	run.bytes = bytes;
	run.duration = duration;
	run.samples = sampleCount;
	run.descriptionId = descriptionId;
	run.notSync = notSync;
	_runs.push_back(run);

	_duration += (uint64)duration * sampleCount;
	_samples += sampleCount;
	return kNoErr;
}

void AviMediaTable::fill(SampleTable &table, uint32 constantSize) const {
	table.descriptions = _descriptions;
	table.timeToSample.clear();
	table.sampleToChunk.clear();
	table.chunkOffsets.clear();
	table.sizes.clear();
	table.syncSamples.clear();
	table.constantSize = constantSize;
	table.declaredSamples = (uint32)_samples;

	Common::Array<uint32> samplesInChunk;
	Common::Array<uint32> chunkDescriptions;
	uint64 chunkEnd = 0;
	bool anyNotSync = false;

	for (uint i = 0; i < _runs.size(); i++) {
		const Run &run = _runs[i];

		if (!samplesInChunk.empty() && run.offset == chunkEnd && run.descriptionId == chunkDescriptions.back()) {
			samplesInChunk.back() += run.samples;
		} else {
			table.chunkOffsets.push_back(run.offset);
			samplesInChunk.push_back(run.samples);
			chunkDescriptions.push_back(run.descriptionId);
		}

		chunkEnd = run.offset + run.bytes;

		if (!table.timeToSample.empty() && table.timeToSample.back().duration == run.duration) {
			table.timeToSample.back().count += run.samples;
		} else {
			TimeToSampleEntry entry;
			entry.count = run.samples;
			entry.duration = run.duration;
			table.timeToSample.push_back(entry);
		}

		if (constantSize == 0) {
			// the bytes of the run are shared by its samples, the first ones taking the remainder
			const uint32 each = run.bytes / run.samples;
			const uint32 extra = run.bytes % run.samples;
			for (uint32 s = 0; s < run.samples; s++)
				table.sizes.push_back(each + (s < extra ? 1 : 0));
		}

		anyNotSync = anyNotSync || run.notSync;
	}

	for (uint c = 0; c < samplesInChunk.size(); c++) {
		if (!table.sampleToChunk.empty() && table.sampleToChunk.back().samplesPerChunk == samplesInChunk[c] &&
				table.sampleToChunk.back().descriptionId == chunkDescriptions[c])
			continue;

		SampleToChunkEntry entry;
		entry.firstChunk = c;
		entry.samplesPerChunk = samplesInChunk[c];
		entry.descriptionId = chunkDescriptions[c];
		table.sampleToChunk.push_back(entry);
	}

	if (anyNotSync) {
		uint32 sample = 0;
		for (uint i = 0; i < _runs.size(); i++) {
			if (!_runs[i].notSync) {
				for (uint32 s = 0; s < _runs[i].samples; s++)
					table.syncSamples.push_back(sample + s);
			}

			sample += _runs[i].samples;
		}
	}

	table.hasStsd = true;
	table.hasStts = true;
	table.hasStsc = true;
	table.hasStsz = true;
	table.hasStco = true;
	table.hasStss = anyNotSync;
	table.finish();
}

} // End of namespace QuickTimeModern
