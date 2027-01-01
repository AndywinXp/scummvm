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

#include <cxxtest/TestSuite.h>

#include "video/quicktime/common/timemap.h"
#include "test/video/quicktime/atoms_builder.h"

namespace QuickTimeTimeMapRef {

using QuickTime::Fixed;

// The algorithms of the original, written down as they are (1-based sample ids, the flag bits of
// the 2.x records: hidden 1, last 2, key 4), to compare the clean ones with. Where the original
// would fault or read outside its table the model says so and the case is not compared.

struct Entry {
	int32 start;
	uint16 flags;
	int32 sample;  // 1-based id of the sample, 0 for none
	Entry() : start(0), flags(0), sample(0) {}
};

typedef Common::Array<Entry> Table;

inline int32 mulDiv(int32 value, int32 multiplier, int32 divisor, bool qt2) {
	uint32 negativeOperands = 0;
	uint32 magnitudeValue, magnitudeMultiplier, magnitudeDivisor;

	if (divisor == 0)
		return (int32)0x80000000u;

	if (divisor < 0) {
		negativeOperands++;
		magnitudeDivisor = 0u - (uint32)divisor;
	} else {
		magnitudeDivisor = (uint32)divisor;
	}

	if (value < 0) {
		negativeOperands++;
		magnitudeValue = 0u - (uint32)value;
	} else {
		magnitudeValue = (uint32)value;
	}

	if (multiplier < 0) {
		negativeOperands++;
		magnitudeMultiplier = 0u - (uint32)multiplier;
	} else {
		magnitudeMultiplier = (uint32)multiplier;
	}

	uint64 product = (uint64)magnitudeValue * magnitudeMultiplier;
	if ((uint32)(product >> 32) >= ((magnitudeDivisor + 1u) >> 1))
		return (int32)0x80000000u;

	uint32 quotient = (uint32)(product / magnitudeDivisor);
	uint32 remainder = (uint32)(product % magnitudeDivisor);
	if (qt2 && (uint64)remainder * 2u >= magnitudeDivisor)
		quotient++;

	if (negativeOperands & 1u)
		return (int32)~quotient;
	return (int32)quotient;
}

inline Fixed fixedMul(Fixed a, Fixed b) {
	int64 product = (int64)a * (int64)b;
	uint32 result = (uint32)(product >> 16);
	if (product < 0 && (product & 0xFFFF) != 0)
		result++;
	return (Fixed)result;
}

// A signed 64 by 32 division as the processor does it: a zero divisor or a quotient that does not
// fit is a fault.
inline int32 divide(int32 high, uint32 low, int32 divisor, int32 *remainder, bool &fault) {
	int64 dividend = (int64)(((uint64)(uint32)high << 32) | low);
	if (divisor == 0 || (divisor == -1 && dividend == (int64)0x8000000000000000ULL)) {
		fault = true;
		*remainder = 0;
		return 0;
	}

	int64 quotient = dividend / divisor;
	*remainder = (int32)(dividend % divisor);
	if (quotient < (int64)(int32)0x80000000u || quotient > 0x7FFFFFFF) {
		fault = true;
		return 0;
	}
	return (int32)quotient;
}

inline Fixed convert(int32 destinationTimeScale, uint32 sourceTimeScale, uint32 mediaRate, bool &fault) {
	int64 product64 = (int64)(int32)mediaRate * (int64)(int32)sourceTimeScale;

	if (product64 >= (int64)(int32)0x80000000u && product64 <= 0x7FFFFFFF) {
		int32 product = (int32)product64;
		int32 twiceDestination = (int32)((uint32)destinationTimeScale + (uint32)destinationTimeScale);
		int32 negatedTwiceDestination = (int32)(0u - (uint32)twiceDestination);

		if (product > twiceDestination || product < negatedTwiceDestination) {
			int32 remainder;
			int32 quotient = divide(destinationTimeScale, 0, product, &remainder, fault);
			if (quotient >= 0 && remainder != 0)
				quotient = (int32)((uint32)quotient + 1u);
			return quotient;
		}
	}

	return (mediaRate & 0x80000000u) ? -1 : 1;
}

inline int32 sampleStart(const Table &t, int32 id) {
	return t[id - 1].start;
}

inline int32 nextDifferent(const Table &t, int32 sampleId) {
	int32 count = t.size();
	int32 result = sampleId;

	if (sampleId < count) {
		do {
			if (sampleStart(t, result + 1) != sampleStart(t, result))
				break;
			++result;
		} while (result < count);
	}
	return result;
}

// The search of a record by time. The hint (the record that is showing, 1-based) and the slack are
// the state that the original keeps for a faster walk.
inline int32 find(const Table &t, int32 duration, int32 curSampleId, int32 slack, bool qt2) {
	int32 count = t.size();

	if (duration <= 0)
		return nextDifferent(t, 1);

	int32 upper = count - 2;
	int32 last = upper;
	if (sampleStart(t, last + 1) <= duration)
		return last + 1;

	int32 cur = curSampleId;
	if (cur > 0)
		--cur;

	int32 startTime = sampleStart(t, cur + 1);
	if (duration >= startTime) {
		if ((int32)((uint32)startTime + (uint32)slack) >= duration) {
			do {
				++cur;
			} while (sampleStart(t, cur + 1) <= duration);
			return nextDifferent(t, cur);
		}
	} else if ((int32)((uint32)startTime - (uint32)slack) <= duration) {
		do {
			--cur;
		} while (sampleStart(t, cur + 1) >= duration);
		return nextDifferent(t, cur + 2);
	}

	int32 lower = 0;
	if (upper <= 1)
		return nextDifferent(t, lower + 1);

	for (;;) {
		int32 probeTime = sampleStart(t, cur + 1);

		if (duration == probeTime)
			return nextDifferent(t, cur + 1);

		if (duration <= probeTime)
			upper = cur;
		else
			lower = cur;

		int32 distance = upper - lower;
		int32 probe = mulDiv(duration - sampleStart(t, lower + 1), distance, sampleStart(t, upper + 1) - sampleStart(t, lower + 1), qt2);
		if (probe < 0)
			probe = 0;

		if (probe == 0) {
			if (sampleStart(t, lower + 2) > duration)
				return nextDifferent(t, lower + 1);
			++probe;
		} else if (probe == distance) {
			if (sampleStart(t, upper) <= duration)
				return nextDifferent(t, upper);
			--probe;
		}

		cur = probe + lower;
		if (distance <= 1)
			return nextDifferent(t, lower + 1);
	}
}

struct Edit {
	uint32 duration;
	int32 mediaTime;
	uint32 rate;
};

struct Normalized {
	int32 movieTime;
	int32 mediaTime;
	int32 mediaRate;
	int32 startSampleId;
	int32 endSampleId;
	int32 numNonDisplayableFrames;
};

// The edit list applied to the sample table. correctedEnd is the way that 2.x video measures the
// end of an edit.
inline bool convertEdits(const Table &media, const Edit *editList, int32 numberOfEdits, uint32 mediaTimeScale, uint32 movieTimeScale,
		int32 movieDuration, bool correctedEnd, bool qt2, Table &result, bool &fault) {
	Table entries = media;
	int32 count = entries.size();

	if (numberOfEdits == 1 && editList->mediaTime == 0 && (int32)editList->duration == movieDuration) {
		Fixed scale = convert((int32)movieTimeScale, mediaTimeScale, editList->rate, fault);
		for (int32 i = 0; i < count; i++)
			entries[i].start = fixedMul(entries[i].start, scale);
		entries[count - 1].start = movieDuration;
		result = entries;
		return true;
	}

	Common::Array<Normalized> normalized;
	normalized.resize(numberOfEdits);
	int32 outputSamples = 0;
	int32 movieTime = 0;

	for (int32 e = 0; e < numberOfEdits; e++) {
		int32 entryDuration = (int32)editList[e].duration;
		int32 entryMediaTime = editList[e].mediaTime;
		uint32 entryMediaRate = editList[e].rate;
		Normalized &edit = normalized[e];

		edit.movieTime = movieTime;
		edit.mediaTime = entryMediaTime;
		edit.numNonDisplayableFrames = 1;
		if (entryMediaTime == -1) {
			edit.startSampleId = 0;
			edit.endSampleId = 0;
		} else {
			edit.mediaRate = convert((int32)movieTimeScale, mediaTimeScale, entryMediaRate, fault);
			int32 scaledDuration;
			if (correctedEnd) {
				Fixed scaledMediaRate = fixedMul((Fixed)mediaTimeScale, (Fixed)entryMediaRate);
				Fixed durationScale = convert(scaledMediaRate, movieTimeScale, 0x10000u, fault);
				scaledDuration = fixedMul(entryDuration, durationScale);
			} else {
				scaledDuration = fixedMul(entryDuration, edit.mediaRate);
			}

			edit.startSampleId = find(entries, entryMediaTime, 0, 0, qt2);
			edit.endSampleId = find(entries, (int32)((uint32)scaledDuration + (uint32)entryMediaTime), 0, 0, qt2);

			if ((int32)((uint32)movieTime + (uint32)entryDuration) < movieDuration) {
				int32 lastIndex = edit.endSampleId - 1;

				if (edit.startSampleId < edit.endSampleId) {
					do {
						int32 offset = (int32)((uint32)entries[lastIndex].start - (uint32)edit.mediaTime);
						int32 shown = (int32)((uint32)fixedMul(offset, edit.mediaRate) + (uint32)edit.movieTime);
						if (shown < (int32)((uint32)movieTime + (uint32)entryDuration))
							break;

						--lastIndex;
						--edit.endSampleId;
					} while (edit.startSampleId < edit.endSampleId);
				}
			}

			int32 keyIndex = edit.startSampleId - 1;
			while (!(entries[keyIndex].flags & 4) && keyIndex > 0) {
				--keyIndex;
				--edit.startSampleId;
				++edit.numNonDisplayableFrames;
			}
		}

		movieTime = (int32)((uint32)movieTime + (uint32)entryDuration);
		outputSamples += edit.endSampleId - edit.startSampleId + 1;
	}

	if ((int32)((uint32)movieTime + 1u) < movieDuration)
		++outputSamples;

	Table out;
	out.resize(outputSamples + 1);
	int32 written = 0;

	for (int32 e = 0; e < numberOfEdits; e++) {
		const Normalized &edit = normalized[e];
		int32 position = written;

		if (edit.mediaTime == -1) {
			out[position].start = edit.movieTime;
			out[position].flags |= 1;
		} else {
			int32 covered = edit.endSampleId - edit.startSampleId + 1;
			int32 hidden = edit.numNonDisplayableFrames - 1;
			int32 passed = 0;

			for (int32 k = 0; k < covered; k++)
				out[position + k] = entries[edit.startSampleId - 1 + k];

			int32 cursor = position;
			for (; hidden > 0; hidden--) {
				out[cursor].start = edit.movieTime;
				out[cursor].flags |= 1;
				cursor++;
				passed++;
			}

			out[cursor].start = edit.movieTime;
			cursor++;
			passed++;

			for (int32 rest = covered - passed; rest > 0; rest--) {
				int32 offset = (int32)((uint32)out[cursor].start - (uint32)edit.mediaTime);
				out[cursor].start = (int32)((uint32)fixedMul(offset, edit.mediaRate) + (uint32)edit.movieTime);
				cursor++;
			}
		}

		written += edit.endSampleId - edit.startSampleId + 1;
	}

	if ((int32)((uint32)movieTime + 1u) < movieDuration) {
		out[written].start = movieTime;
		out[written].flags |= 1;
		written++;
	}

	out[written].start = movieDuration;
	out[written].flags |= 2;
	out.resize(written + 1);
	result = out;
	return true;
}

inline bool hidden(const Table &t, int32 id) {
	return id >= 1 && id <= (int32)t.size() && (t[id - 1].flags & 1) != 0;
}

inline bool visibleKey(const Table &t, int32 id) {
	return (t[id - 1].flags & 4) != 0 && (t[id - 1].flags & 1) == 0;
}

// The step of a record by displayed frames; false when the original would have read outside the
// table.
inline bool step(const Table &t, int32 sampleId, int32 frameStep, bool quickTime2, int32 &answer) {
	int32 count = t.size();
	int32 last = count - 1;
	int32 result = sampleId;

	if (sampleId < 1) {
		answer = 1;
		return true;
	}
	if (last < sampleId) {
		answer = last;
		return true;
	}
	if (frameStep == 0) {
		answer = result;
		return true;
	}

	if (frameStep > 0) {
		if (last > result) {
			for (;;) {
				bool skipped = hidden(t, result + 1) && (!quickTime2 || count - 2 > result);
				if (!skipped && --frameStep == 0) {
					answer = result + 1;
					return true;
				}
				++result;
				if (last <= result)
					break;
			}
		}

		if (hidden(t, result + 1) && (!quickTime2 || count - 2 > result)) {
			do {
				--result;
			} while (hidden(t, result + 1));
		}
		answer = result + 1;
		return answer >= 1;
	}

	if (result > 1) {
		for (;;) {
			if (!hidden(t, result - 1) && ++frameStep == 0) {
				answer = result - 1;
				return true;
			}
			--result;
			if (result <= 1)
				break;
		}
	}

	if (quickTime2) {
		answer = 1;
		return true;
	}

	result = 1;
	while (hidden(t, result))
		++result;
	answer = result;
	return true;
}

// The start time of the key frame a number of key frames away from a record.
inline int32 keyFrameStep(const Table &t, int32 sampleId, int32 time, int32 stepCount) {
	int32 remaining = stepCount;
	int32 recordCount = t.size();
	int32 id = sampleId;
	int32 found;

	if (stepCount > 0) {
		if (!(t[id - 1].start == time && visibleKey(t, id))) {
			if (id >= recordCount)
				return -1;

			do {
				if (visibleKey(t, id))
					break;
				id++;
			} while (id < recordCount);

			if (id >= recordCount)
				return -1;

			remaining = stepCount - 1;
		}

		found = id;
		for (; remaining > 0; id++) {
			if (id >= recordCount)
				break;
			if (visibleKey(t, id)) {
				remaining--;
				found = id;
			}
		}
		return t[found - 1].start;
	}

	if (id <= 0)
		return -1;

	do {
		if (visibleKey(t, id))
			break;
		id--;
	} while (id > 0);

	if (id <= 0)
		return -1;

	found = id;
	if (stepCount < 0) {
		do {
			if (id <= 0)
				break;
			if (visibleKey(t, id)) {
				remaining++;
				found = id;
			}
			id--;
		} while (remaining < 0);
	}
	return t[found - 1].start;
}

inline int32 displayableAtTime(const Table &t, int32 time, bool qt2) {
	int32 count = t.size();
	int32 id = find(t, time, 0, 0, qt2);

	if (id <= 1)
		return 1;
	if (id >= count)
		return count;

	if (count - id != 1 && (t[id - 1].flags & 1) != 0) {
		do {
			if (id <= 1)
				break;
			--id;
		} while ((t[id - 1].flags & 1) != 0);
	}
	return id;
}

inline int32 prevKey(const Table &t, int32 sampleId, int32 floorSampleId) {
	int32 result = sampleId;
	int32 walkFloor = floorSampleId;

	if (walkFloor > sampleId || walkFloor <= 0)
		walkFloor = 1;

	while (walkFloor < result) {
		if (t[result - 1].flags & 4)
			break;
		--result;
	}
	return result;
}

inline int32 nextKey(const Table &t, int32 sampleId, int32 limit) {
	int32 result = sampleId;
	int32 walkLimit = limit;

	if (walkLimit < sampleId || (int32)t.size() < walkLimit)
		walkLimit = t.size();

	while (walkLimit > result) {
		if (t[result - 1].flags & 4)
			break;
		++result;
	}
	return result;
}

inline int32 countDisplayable(const Table &t, int32 first, int32 last) {
	int32 count = 0;
	for (int32 id = first; id <= last; ++id) {
		if ((t[id - 1].flags & 3) == 0)
			++count;
	}
	return count;
}

// The start of a sample: the first or the closing record for ids outside the table.
inline int32 startOf(const Table &t, int32 id) {
	if (id < 1)
		return t[0].start;
	if ((int32)t.size() < id)
		id = t.size();
	return t[id - 1].start;
}

// The time after a frame step as the original answers it: 2.x with its checks of 0 and of the end,
// 1.1 without.
inline int32 timeAfterFrameStep(const Table &t, int32 time, int32 stepCount, int32 movieDuration, bool qt2, bool &valid) {
	int32 id = find(t, time, 0, 0, qt2);
	int32 stepped;
	valid = true;

	if (qt2 && stepCount == 0)
		return time;

	int32 count = stepCount;
	if (qt2 && stepCount < 0 && movieDuration <= time)
		count = stepCount + 1;

	valid = step(t, id, count, qt2, stepped);
	return startOf(t, stepped);
}

struct SoundChunk {
	int32 firstSample;
	int32 chunkOffset;
	int32 sampleCount;
};

struct SoundSegment {
	int32 startTime;
	int32 duration;
	int32 mediaTime;
	int32 mediaRate;
};

struct SoundPiece {
	int32 position;
	int32 offset;
	int32 frames;
	int32 rate;
};

struct SoundTrack {
	Common::Array<SoundChunk> chunks;  // no closing record: the searches below use the table size
	int32 movieTimeScale;
	int32 integerSampleRate;     // what the frames of an edit are measured at: the media time scale in 1.1, the sample rate of the description in 2.x
	uint32 sampleRate;           // the integer rate of the description
	uint32 audioFrameShift;
	uint32 channelShift;
	bool ima4;
};

inline int32 soundFrames(const SoundTrack &t, int32 duration, bool qt2) {
	return mulDiv(duration, t.integerSampleRate, t.movieTimeScale, qt2);
}

// 1/rate in 16.16 as the unsigned 64 by 32 division of the original gives it; false where the
// original faults.
inline bool inverseRate(int32 rate, int32 &result) {
	uint32 divisor = (uint32)rate;
	if (divisor <= 1)
		return false;
	result = (int32)(((uint64)1 << 32) / divisor);
	return true;
}

// The pieces of a sound track as 2.12 makes them (2.01 without its 16 bit loops); false for the
// cases that the original does not survive.
inline bool pieces212(const SoundTrack &t, const Common::Array<SoundSegment> &segments, Common::Array<SoundPiece> &out) {
	const uint32 audioFrameShift = t.audioFrameShift;
	const int32 movieTimeScale = t.movieTimeScale;
	const uint32 channelShift = t.channelShift;
	const uint32 sampleRateInt = t.sampleRate;
	int32 guard = 0;

	out.clear();
	int32 chunkCount = t.chunks.size();
	Common::Array<SoundChunk> records = t.chunks;
	SoundChunk sentinel;
	sentinel.firstSample = -1;
	sentinel.chunkOffset = 0;
	sentinel.sampleCount = 0;
	records.push_back(sentinel);

	for (uint si = 0; si < segments.size(); si++) {
		const SoundSegment &segment = segments[si];
		int32 previousChunk = -1;
		int32 editFrames = soundFrames(t, segment.duration, true);
		int32 pieceCount = 0;
		uint32 mediaTime = (uint32)segment.mediaTime;
		int32 movieTimePosition = segment.startTime;
		int32 mediaRate = segment.mediaRate;
		int32 inverse;
		if (!inverseRate(mediaRate, inverse))
			return false;
		int32 chunk = -1;
		int32 offsetInChunk = 0;

		while (editFrames != 0) {
			int32 availableFrames;
			if (mediaTime == (uint32)-1) {
				previousChunk = -1;
				availableFrames = fixedMul(editFrames, mediaRate);
			} else {
				int32 low = 1;
				int32 high = chunkCount + 1;
				int32 middle = high / 2;

				for (;;) {
					if (++guard > 2000000 || middle < 1 || middle > chunkCount)
						return false;
					const SoundChunk &record = records[middle];
					if (mediaTime >= (uint32)record.firstSample) {
						if (middle == low)
							++low;
						else
							low = middle;
					} else {
						if ((uint32)records[middle - 1].firstSample <= mediaTime)
							break;
						high = middle;
					}
					middle = low + (high - low) / 2;
				}

				chunk = middle - 1;
				offsetInChunk = (int32)(mediaTime - (uint32)records[chunk].firstSample);
				int32 chunkFramesToEnd;

				if (inverse == 0x10000)
					chunkFramesToEnd = records[chunk].sampleCount - offsetInChunk;
				else
					chunkFramesToEnd = fixedMul(records[chunk].sampleCount - offsetInChunk, inverse);

				if (editFrames >= chunkFramesToEnd)
					availableFrames = records[chunk].sampleCount - offsetInChunk;
				else
					availableFrames = fixedMul(editFrames, mediaRate);

				if (chunk == previousChunk) {
					availableFrames = 0;
					editFrames = 0;
				}

				previousChunk = chunk;
			}

			if (availableFrames < 0)
				return false;

			while (availableFrames != 0) {
				if (++guard > 2000000)
					return false;

				int32 pieceBytes = availableFrames << (audioFrameShift & 31);
				if (pieceBytes > 0x1F00)
					pieceBytes = 0x1F00;

				int32 pieceFrames = pieceBytes >> (audioFrameShift & 31);

				SoundPiece piece;
				piece.position = movieTimePosition;
				if (mediaTime == (uint32)-1) {
					piece.offset = -1;
				} else {
					int32 bytesFrames;
					uint32 shift;
					if (t.ima4) {
						shift = channelShift;
						int32 packetFrames = (int32)(((uint32)offsetInChunk & ~0x3Fu) + 63);
						bytesFrames = ((packetFrames & ~0x3E) >> 1) + ((packetFrames & ~0x20) >> 5);
					} else {
						bytesFrames = offsetInChunk;
						shift = audioFrameShift;
					}

					piece.offset = (bytesFrames << (shift & 31)) + records[chunk].chunkOffset;
				}

				piece.frames = pieceFrames;
				piece.rate = mediaRate;
				out.push_back(piece);

				int32 editStep;
				if (inverse == 0x10000)
					editStep = pieceFrames;
				else
					editStep = fixedMul(pieceFrames, inverse);

				pieceCount += editStep;
				movieTimePosition = segment.startTime + mulDiv(pieceCount, movieTimeScale, (int32)sampleRateInt, true);
				if (mediaTime != (uint32)-1) {
					mediaTime += (uint32)pieceFrames;
					offsetInChunk += pieceFrames;
				}

				editFrames -= editStep;
				availableFrames -= pieceFrames;
			}
		}
	}
	return true;
}

// The pieces of a sound track as 1.1 makes them, with the 16 bit words of the original as 32 bit
// ones.
inline bool pieces11(const SoundTrack &t, const Common::Array<SoundSegment> &segments, Common::Array<SoundPiece> &out) {
	const uint32 shift = t.audioFrameShift;
	const int32 movieTimeScale = t.movieTimeScale;
	const int32 integerRate = (int32)t.sampleRate;
	int32 guard = 0;

	out.clear();
	Common::Array<SoundChunk> records = t.chunks;
	SoundChunk sentinel;
	sentinel.firstSample = -1;
	sentinel.chunkOffset = 0;
	sentinel.sampleCount = 0;
	records.push_back(sentinel);

	for (uint si = 0; si < segments.size(); si++) {
		const SoundSegment &edit = segments[si];
		int32 previousChunk = -1;
		int32 editFrames = soundFrames(t, edit.duration, false);
		int32 movieTimePosition = edit.startTime;
		int32 mediaTime = edit.mediaTime;
		int32 mediaRate = edit.mediaRate;
		int32 inverse;
		if (!inverseRate(mediaRate, inverse))
			return false;
		int32 offsetInChunk = 0;
		int32 chunk = -1;

		while (editFrames != 0) {
			int32 availableFrames;
			if (mediaTime == -1) {
				previousChunk = -1;
				availableFrames = fixedMul(editFrames, mediaRate);
			} else {
				// a linear search: the records end with one whose first sample is -1, and the first
				// record is never tested
				int32 record = 1;
				while (records[record].firstSample != -1 && (uint32)records[record].firstSample <= (uint32)mediaTime)
					record++;
				chunk = record - 1;

				offsetInChunk = (int32)((uint32)mediaTime - (uint32)records[chunk].firstSample);
				int32 chunkRemaining = records[chunk].sampleCount - offsetInChunk;
				int32 durationToChunkEnd = chunkRemaining;

				if (inverse != 0x10000)
					durationToChunkEnd = fixedMul(chunkRemaining, inverse);

				if (editFrames >= durationToChunkEnd)
					availableFrames = records[chunk].sampleCount - offsetInChunk;
				else
					availableFrames = fixedMul(editFrames, mediaRate);

				if (chunk == previousChunk) {
					availableFrames = 0;
					editFrames = 0;
				}

				previousChunk = chunk;
			}

			if (availableFrames < 0)
				return false;

			while (availableFrames != 0) {
				if (++guard > 2000000)
					return false;

				int32 pieceBytes = availableFrames << shift;
				if (pieceBytes > 0xB3B0)
					pieceBytes = 0xB3B0;

				int32 pieceFrames = pieceBytes >> shift;
				SoundPiece piece;
				piece.position = movieTimePosition;
				if (mediaTime == -1)
					piece.offset = -1;
				else
					piece.offset = (offsetInChunk << shift) + records[chunk].chunkOffset;

				piece.frames = pieceFrames;
				piece.rate = mediaRate;
				out.push_back(piece);

				int32 editStep = pieceFrames;
				if (inverse != 0x10000)
					editStep = fixedMul(pieceFrames, inverse);

				movieTimePosition += mulDiv(editStep + 1, movieTimeScale, integerRate, false);
				if (mediaTime != -1) {
					mediaTime += pieceFrames;
					offsetInChunk += pieceFrames;
				}

				editFrames -= editStep;
				availableFrames -= pieceFrames;
			}
		}
	}
	return true;
}

} // End of namespace QuickTimeTimeMapRef

class QuickTimeAtomsTimeMapTestSuite : public CxxTest::TestSuite {
public:
	typedef QuickTimeTestAtoms::Random Random;

	void test_mul_div() {
		using QuickTime::legacyMulDiv;

		TS_ASSERT_EQUALS(legacyMulDiv(10, 3, 4, true), 8);    // 7.5 rounds up
		TS_ASSERT_EQUALS(legacyMulDiv(10, 3, 4, false), 7);   // 1.1 cuts
		TS_ASSERT_EQUALS(legacyMulDiv(10, 3, 5, true), 6);
		TS_ASSERT_EQUALS(legacyMulDiv(600, 44100, 600, false), 44100);
		TS_ASSERT_EQUALS(legacyMulDiv(5, 7, 0, true), (int32)0x80000000u);
		TS_ASSERT_EQUALS(legacyMulDiv(0x7FFFFFFF, 0x7FFFFFFF, 1, true), (int32)0x80000000u);
		TS_ASSERT_EQUALS(legacyMulDiv(0, 5, 3, true), 0);
		// a negative result is the complement of the magnitude
		TS_ASSERT_EQUALS(legacyMulDiv(-10, 3, 4, false), ~7);
		TS_ASSERT_EQUALS(legacyMulDiv(-10, 3, 4, true), ~8);
		TS_ASSERT_EQUALS(legacyMulDiv(-10, -3, 4, true), 8);
		TS_ASSERT_EQUALS(legacyMulDiv(10, 3, -4, true), ~8);

		Random rng(77);
		for (int i = 0; i < 20000; i++) {
			int32 a = (int32)rng.next() >> (rng.below(20));
			int32 b = (int32)rng.next() >> (rng.below(20));
			int32 c = (int32)rng.next() >> (rng.below(24));
			TS_ASSERT_EQUALS(legacyMulDiv(a, b, c, true), QuickTimeTimeMapRef::mulDiv(a, b, c, true));
			TS_ASSERT_EQUALS(legacyMulDiv(a, b, c, false), QuickTimeTimeMapRef::mulDiv(a, b, c, false));
		}
	}

	void test_fixed_mul() {
		using QuickTime::legacyFixedMul;

		TS_ASSERT_EQUALS(legacyFixedMul(0x10000, 0x20000), 0x20000);
		TS_ASSERT_EQUALS(legacyFixedMul(100, 0x8000), 50);
		TS_ASSERT_EQUALS(legacyFixedMul(101, 0x8000), 50);   // cut toward zero
		TS_ASSERT_EQUALS(legacyFixedMul(-101, 0x8000), -50);
		TS_ASSERT_EQUALS(legacyFixedMul(-1, 0x8000), 0);

		Random rng(5);
		for (int i = 0; i < 20000; i++) {
			int32 a = (int32)rng.next() >> rng.below(12);
			int32 b = (int32)(rng.next() * 256u) >> rng.below(16);
			TS_ASSERT_EQUALS(legacyFixedMul(a, b), QuickTimeTimeMapRef::fixedMul(a, b));
		}
	}

	void test_time_scale_factor() {
		using QuickTime::legacyTimeScaleFactor;

		TS_ASSERT_EQUALS(legacyTimeScaleFactor(600, 600, 0x10000), 0x10000);
		TS_ASSERT_EQUALS(legacyTimeScaleFactor(600, 15, 0x10000), 40 << 16);
		TS_ASSERT_EQUALS(legacyTimeScaleFactor(600, 600, 0x20000), 0x8000);   // twice as fast: half the ticks
		TS_ASSERT_EQUALS(legacyTimeScaleFactor(600, 600, 0x8000), 0x20000);
		// 26.666... in 16.16 is 1747626.67: cut and then one more
		TS_ASSERT_EQUALS(legacyTimeScaleFactor(600, 15, 0x18000), 1747627);
		TS_ASSERT_EQUALS(legacyTimeScaleFactor(600, 600, (uint32)-0x10000), -0x10000);
		// a rate of 0, a product of rate and scale that needs more than 32 bits (a media time scale
		// of 44100 at rate 1.0) or that is at most twice the destination scale saturate to 1, with
		// a negative rate to -1
		TS_ASSERT_EQUALS(legacyTimeScaleFactor(600, 600, 0), 1);
		TS_ASSERT_EQUALS(legacyTimeScaleFactor(600, 44100, 0x10000), 1);
		TS_ASSERT_EQUALS(legacyTimeScaleFactor(600, 22050, 0x10000), 0x100000000LL * 600 / (22050 * 0x10000LL) + 1);
		TS_ASSERT_EQUALS(legacyTimeScaleFactor(600, 600, (uint32)-1), -1);
		TS_ASSERT_EQUALS(legacyTimeScaleFactor(600, 0, 0x10000), 1);
		TS_ASSERT_EQUALS(legacyTimeScaleFactor(0x7FFFFFFF, 1, 1), 1);

		Random rng(9);
		static const uint32 scales[] = {1, 15, 24, 25, 30, 44100, 600, 1000, 90000, 22050, 11025, 8000};
		static const uint32 rates[] = {0, 0x1000, 0x8000, 0x10000, 0x18000, 0x20000, 0x30000, 0x7FFFFFFF, 0xFFFF0000u, 3};
		for (int i = 0; i < 5000; i++) {
			int32 dest = scales[rng.below(12)];
			uint32 src = scales[rng.below(12)];
			uint32 rate = rates[rng.below(10)];
			bool fault = false;
			QuickTime::Fixed expected = QuickTimeTimeMapRef::convert(dest, src, rate, fault);
			if (!fault)
				TS_ASSERT_EQUALS(legacyTimeScaleFactor(dest, src, rate), expected);
		}
	}

	void test_inverse_rate() {
		TS_ASSERT_EQUALS(QuickTime::legacyInverseRate(0x10000), 0x10000u);
		TS_ASSERT_EQUALS(QuickTime::legacyInverseRate(0x20000), 0x8000u);
		TS_ASSERT_EQUALS(QuickTime::legacyInverseRate(0x8000), 0x20000u);
		TS_ASSERT_EQUALS(QuickTime::legacyInverseRate(0), 0xFFFFFFFFu);
		TS_ASSERT_EQUALS(QuickTime::legacyInverseRate(1), 0xFFFFFFFFu);
		TS_ASSERT_EQUALS(QuickTime::legacyInverseRate(2), 0x80000000u);
	}

	void test_earliest_and_latest_time() {
		const uint32 after[] = {5, 20, 0xFFFFFFF0u, 30};
		TS_ASSERT_EQUALS(QuickTime::earliestTimeAfter(10, after, 4), 20u);
		TS_ASSERT_EQUALS(QuickTime::earliestTimeAfter(20, after, 4), 30u);
		TS_ASSERT_EQUALS(QuickTime::earliestTimeAfter(30, after, 4), 30u);   // nothing later: the time itself
		TS_ASSERT_EQUALS(QuickTime::earliestTimeAfter(30, after, 0), 30u);

		const int32 before[] = {5, 20, -3, 30};
		TS_ASSERT_EQUALS(QuickTime::latestTimeBefore(25, before, 4), 20);
		TS_ASSERT_EQUALS(QuickTime::latestTimeBefore(5, before, 4), 5);     // nothing earlier (a negative candidate does not count)
		TS_ASSERT_EQUALS(QuickTime::latestTimeBefore(100, before, 4), 30);
		TS_ASSERT_EQUALS(QuickTime::latestTimeBefore(100, before, 0), 100);
	}

	void test_edit_segments() {
		Common::Array<QuickTime::EditEntry> edits;
		QuickTime::EditEntry a;
		a.duration = 100;
		a.mediaTime = -1;
		a.rate = 0x10000;
		edits.push_back(a);
		a.duration = 250;
		a.mediaTime = 40;
		a.rate = 0x20000;
		edits.push_back(a);

		Common::Array<QuickTime::EditSegment> segments;
		QuickTime::makeEditSegments(edits, true, 999, segments);
		TS_ASSERT_EQUALS(segments.size(), 2u);
		TS_ASSERT_EQUALS(segments[0].movieStart, 0);
		TS_ASSERT_EQUALS(segments[0].duration, 100);
		TS_ASSERT_EQUALS(segments[0].mediaTime, -1);
		TS_ASSERT_EQUALS(segments[1].movieStart, 100);
		TS_ASSERT_EQUALS(segments[1].duration, 250);
		TS_ASSERT_EQUALS(segments[1].rate, 0x20000);

		// without a list: one edit of the whole duration; an empty list stays empty
		QuickTime::makeEditSegments(Common::Array<QuickTime::EditEntry>(), false, 777, segments);
		TS_ASSERT_EQUALS(segments.size(), 1u);
		TS_ASSERT_EQUALS(segments[0].movieStart, 0);
		TS_ASSERT_EQUALS(segments[0].duration, 777);
		TS_ASSERT_EQUALS(segments[0].mediaTime, 0);
		TS_ASSERT_EQUALS(segments[0].rate, 0x10000);

		QuickTime::makeEditSegments(Common::Array<QuickTime::EditEntry>(), true, 777, segments);
		TS_ASSERT_EQUALS(segments.size(), 0u);
	}

	// A table of the media: count samples with the given durations, the closing record last.
	static QuickTime::SampleTable makeSamples(const Common::Array<uint32> &durations, uint32 keyEvery) {
		QuickTime::SampleTable t;
		t.hasStsz = true;
		t.hasStts = true;
		t.constantSize = 10;
		t.declaredSamples = durations.size();
		for (uint i = 0; i < durations.size(); i++) {
			QuickTime::TimeToSampleEntry e;
			e.count = 1;
			e.duration = durations[i];
			t.timeToSample.push_back(e);
		}
		if (keyEvery) {
			t.hasStss = true;
			for (uint32 i = 0; i < durations.size(); i += keyEvery)
				t.syncSamples.push_back(i);
		}
		t.finish();
		return t;
	}

	static Common::Array<uint32> uniform(uint32 count, uint32 duration) {
		Common::Array<uint32> d;
		for (uint32 i = 0; i < count; i++)
			d.push_back(duration);
		return d;
	}

	static QuickTime::EditSegment segment(QuickTime::TimeValue movieStart, QuickTime::TimeValue duration, QuickTime::TimeValue mediaTime,
			QuickTime::Fixed rate = 0x10000) {
		QuickTime::EditSegment s;
		s.movieStart = movieStart;
		s.duration = duration;
		s.mediaTime = mediaTime;
		s.rate = rate;
		return s;
	}

	// The records as a string: the start, then h for hidden, k for key, L for the closing one, and
	// the sample.
	static Common::String describe(const QuickTime::FrameSchedule &s) {
		Common::String text;
		for (uint32 i = 0; i < s.count(); i++) {
			const QuickTime::FrameSchedule::Record &r = s.record(i);
			text += Common::String::format("%d%s%s%s", r.start, (r.flags & QuickTime::FrameSchedule::kHidden) ? "h" : "",
					(r.flags & QuickTime::FrameSchedule::kKey) ? "k" : "", (r.flags & QuickTime::FrameSchedule::kLast) ? "L" : "");
			if (r.sample != QuickTime::FrameSchedule::kNoSample)
				text += Common::String::format(":%u", r.sample);
			text += " ";
		}
		return text;
	}

	void test_a_track_without_edits_is_scaled() {
		// 10 frames of 40 media units at 15 per second in a movie of 600 per second
		QuickTime::SampleTable t = makeSamples(uniform(10, 40), 0);
		Common::Array<QuickTime::EditSegment> edits;
		edits.push_back(segment(0, 6000, 0));

		QuickTime::FrameSchedule s;
		TS_ASSERT(s.build(t, edits, 600, 400, 600, 6000, true, QuickTime::kVersion2_12));
		TS_ASSERT_EQUALS(s.count(), 11u);
		TS_ASSERT_EQUALS(s.record(0).start, 0);
		TS_ASSERT_EQUALS(s.record(3).start, 120);
		TS_ASSERT_EQUALS(s.record(3).sample, 3u);
		TS_ASSERT(s.isKey(3));
		TS_ASSERT_EQUALS(s.record(10).start, 6000);   // the closing record starts at the movie's end
		TS_ASSERT(s.isLast(10));
		TS_ASSERT_EQUALS(s.record(10).sample, QuickTime::FrameSchedule::kNoSample);

		// the media time scale 15 against the movie's 600: 40 movie ticks per frame
		QuickTime::FrameSchedule slow;
		QuickTime::SampleTable frames = makeSamples(uniform(10, 1), 0);
		edits.clear();
		edits.push_back(segment(0, 400, 0));
		TS_ASSERT(slow.build(frames, edits, 15, 10, 600, 400, true, QuickTime::kVersion2_12));
		TS_ASSERT_EQUALS(slow.record(1).start, 40);
		TS_ASSERT_EQUALS(slow.record(9).start, 360);
		TS_ASSERT_EQUALS(slow.recordAtTime(39), 0u);
		TS_ASSERT_EQUALS(slow.recordAtTime(40), 1u);
		TS_ASSERT_EQUALS(slow.recordAtTime(399), 9u);
		TS_ASSERT_EQUALS(slow.recordAtTime(400), 9u);
		TS_ASSERT_EQUALS(slow.recordAtTime(100000), 9u);
		TS_ASSERT_EQUALS(slow.recordAtTime(-5), 0u);
		TS_ASSERT_EQUALS(slow.recordAtTime(0), 0u);
	}

	void test_edits_that_reorder_the_media() {
		// 8 key frames of 100, second half first
		QuickTime::SampleTable t = makeSamples(uniform(8, 100), 0);
		Common::Array<QuickTime::EditSegment> edits;
		edits.push_back(segment(0, 400, 400));
		edits.push_back(segment(400, 400, 0));

		QuickTime::FrameSchedule s;
		TS_ASSERT(s.build(t, edits, 100, 800, 100, 800, true, QuickTime::kVersion2_12));
		// the second edit ends with the movie and keeps the sample at its end; the first ends
		// before it and gives that one up
		TS_ASSERT(describe(s) == "0k:4 100k:5 200k:6 300k:7 400k:0 500k:1 600k:2 700k:3 800k:4 800L ");

		QuickTime::FrameSchedule first;
		edits.clear();
		edits.push_back(segment(0, 800, 0));
		TS_ASSERT(first.build(t, edits, 100, 800, 100, 800, true, QuickTime::kVersion2_12));
		TS_ASSERT(describe(first) == "0k:0 100k:1 200k:2 300k:3 400k:4 500k:5 600k:6 700k:7 800L ");
	}

	void test_empty_edits_and_gaps() {
		QuickTime::SampleTable t = makeSamples(uniform(4, 100), 0);
		Common::Array<QuickTime::EditSegment> edits;
		edits.push_back(segment(0, 150, -1));
		edits.push_back(segment(150, 400, 0));

		QuickTime::FrameSchedule s;
		TS_ASSERT(s.build(t, edits, 100, 400, 100, 750, true, QuickTime::kVersion2_12));

		// the empty edit, the four samples from 150 on, the gap from where the edits end (550) to
		// the movie's end, the closing record
		TS_ASSERT(describe(s) == "0h 150k:0 250k:1 350k:2 450k:3 550h 750L ");
		TS_ASSERT_EQUALS(s.record(0).sample, QuickTime::FrameSchedule::kNoSample);
		TS_ASSERT_EQUALS(s.recordAtTime(100), 0u);
		TS_ASSERT_EQUALS(s.recordAtTime(160), 1u);
		TS_ASSERT_EQUALS(s.recordAtTime(600), 5u);
		TS_ASSERT_EQUALS(s.recordAtTime(750), 5u);
	}

	void test_rate_zero_freezes_the_sample() {
		QuickTime::SampleTable t = makeSamples(uniform(10, 100), 0);
		Common::Array<QuickTime::EditSegment> edits;
		edits.push_back(segment(0, 400, 0));
		edits.push_back(segment(400, 300, 500, 0));
		edits.push_back(segment(700, 300, 600));

		QuickTime::FrameSchedule s;
		TS_ASSERT(s.build(t, edits, 100, 1000, 100, 1000, true, QuickTime::kVersion2_12));
		// the frozen edit shows the sample at its start for the whole edit
		TS_ASSERT(describe(s) == "0k:0 100k:1 200k:2 300k:3 400k:5 700k:6 800k:7 900k:8 1000k:9 1000L ");
		TS_ASSERT_EQUALS(s.recordAtTime(650), 4u);
	}

	void test_rate_two_and_a_half() {
		QuickTime::SampleTable t = makeSamples(uniform(10, 100), 0);
		Common::Array<QuickTime::EditSegment> edits;
		edits.push_back(segment(0, 500, 0, 0x20000));   // twice as fast: 1000 of media in 500 of movie

		QuickTime::FrameSchedule fast;
		TS_ASSERT(fast.build(t, edits, 100, 1000, 100, 500, true, QuickTime::kVersion2_12));
		TS_ASSERT_EQUALS(fast.record(1).start, 50);
		TS_ASSERT_EQUALS(fast.record(9).start, 450);

		edits.clear();
		edits.push_back(segment(0, 2000, 0, 0x8000));   // half speed
		QuickTime::FrameSchedule slow;
		TS_ASSERT(slow.build(t, edits, 100, 1000, 100, 2000, true, QuickTime::kVersion2_12));
		TS_ASSERT_EQUALS(slow.record(1).start, 200);
		TS_ASSERT_EQUALS(slow.record(9).start, 1800);
	}

	void test_hidden_frames_before_an_edit_that_starts_between_key_frames() {
		// key frames every 4 samples; the edit starts at sample 6
		QuickTime::SampleTable t = makeSamples(uniform(12, 100), 4);
		Common::Array<QuickTime::EditSegment> edits;
		edits.push_back(segment(0, 500, 600));
		edits.push_back(segment(500, 300, 0));

		QuickTime::FrameSchedule s;
		TS_ASSERT(s.build(t, edits, 100, 1200, 100, 800, true, QuickTime::kVersion2_12));
		TS_ASSERT(describe(s) == "0hk:4 0h:5 0:6 100:7 200k:8 300:9 400:10 500k:0 600:1 700:2 800:3 800L ");
		TS_ASSERT(s.isHidden(0));
		TS_ASSERT(s.isHidden(1));
		TS_ASSERT(!s.isHidden(2));
		TS_ASSERT_EQUALS(s.recordAtTime(0), 2u);   // of records that start together the last, the one to show
		TS_ASSERT_EQUALS(s.recordAtTime(150), 3u);
		TS_ASSERT_EQUALS(s.displayedRecordAtTime(0), 2u);
		TS_ASSERT_EQUALS(s.previousKey(2, 0), 0u);
		TS_ASSERT_EQUALS(s.previousKey(6, 0), 4u);
		TS_ASSERT_EQUALS(s.previousKey(5, 0), 4u);
		TS_ASSERT_EQUALS(s.previousKey(5, 5), 5u);   // the floor answers itself
		TS_ASSERT_EQUALS(s.nextKey(1, 0), 4u);
		TS_ASSERT_EQUALS(s.nextKey(1, 3), 3u);       // the limit stops the walk
		TS_ASSERT_EQUALS(s.displayableInRange(0, 3), 2u);
		TS_ASSERT_EQUALS(s.displayableInRange(0, 100), 9u);   // 11 records, 2 hidden, and the closing record is no frame
	}

	void test_the_media_end_of_edit_follows_the_release() {
		// 10 samples of 0.1 s with a media time scale of 600 in a movie of 15 per second; the edits
		// cut it at 8/15 s
		QuickTime::SampleTable t = makeSamples(uniform(10, 60), 0);
		Common::Array<QuickTime::EditSegment> edits;
		edits.push_back(segment(0, 8, 0));
		edits.push_back(segment(8, 7, 300));

		// from 2.01 on a video edit is measured with the media rate: the first edit takes the 6
		// samples that start before 320
		QuickTime::FrameSchedule video;
		TS_ASSERT(video.build(t, edits, 600, 600, 15, 15, true, QuickTime::kVersion2_12));
		TS_ASSERT(describe(video) == "0k:0 1k:1 3k:2 4k:3 6k:4 7k:5 8k:5 9k:6 11k:7 12k:8 14k:9 15L ");

		QuickTime::FrameSchedule video201;
		TS_ASSERT(video201.build(t, edits, 600, 600, 15, 15, true, QuickTime::kVersion2_01));
		TS_ASSERT(describe(video201) == describe(video));

		// 1.1 and the other visual tracks scale the duration with the media to movie factor, which
		// is 40 times too small here
		QuickTime::FrameSchedule old;
		TS_ASSERT(old.build(t, edits, 600, 600, 15, 15, true, QuickTime::kVersion1_1));
		TS_ASSERT(describe(old) == "0k:0 8k:5 15L ");

		QuickTime::FrameSchedule text;
		TS_ASSERT(text.build(t, edits, 600, 600, 15, 15, false, QuickTime::kVersion2_12));
		TS_ASSERT(describe(text) == "0k:0 8k:5 15L ");
	}

	// differential tests against the algorithms of the original

	struct Case {
		QuickTime::SampleTable table;
		QuickTimeTimeMapRef::Table media;  // the media table of the original, the closing record last
		Common::Array<QuickTimeTimeMapRef::Edit> edits;
		uint32 mediaTimeScale;
		uint32 movieTimeScale;
		int32 movieDuration;
		int32 mediaDuration;
	};

	static void makeCase(Random &rng, Case &c, bool plainRates = false) {
		static const uint32 mediaScales[] = {15, 24, 30, 100, 600, 1000, 90000, 44100};
		static const uint32 movieScales[] = {15, 30, 600, 1000, 100};
		static const uint32 rates[] = {0x10000, 0x10000, 0x10000, 0x20000, 0x8000, 0, 0x18000, 0x30000};

		c.mediaTimeScale = mediaScales[rng.below(8)];
		c.movieTimeScale = movieScales[rng.below(5)];

		uint32 count = 1 + rng.below(30);
		Common::Array<uint32> durations;
		uint32 unit = 1 + rng.below(5);
		uint32 keyEvery = rng.below(4) == 0 ? 0 : 1 + rng.below(6);
		int32 start = 0;
		c.media.clear();
		for (uint32 i = 0; i < count; i++) {
			uint32 duration = rng.below(10) == 0 ? 0 : unit * (1 + rng.below(3));
			durations.push_back(duration);

			QuickTimeTimeMapRef::Entry e;
			e.start = start;
			e.sample = i + 1;
			e.flags = (!keyEvery || i % keyEvery == 0) ? 4 : 0;
			c.media.push_back(e);
			start += duration;
		}
		c.mediaDuration = start;

		QuickTimeTimeMapRef::Entry closing;
		closing.start = start;
		closing.flags = 2;
		c.media.push_back(closing);

		c.table = makeSamples(durations, keyEvery);

		// edits: some empty, some out of order, some beyond the media
		uint32 editCount = rng.below(7);
		int32 total = 0;
		c.edits.clear();
		for (uint32 e = 0; e < editCount; e++) {
			QuickTimeTimeMapRef::Edit edit;
			uint32 movieLength = (uint32)((uint64)(start + 3) * c.movieTimeScale / c.mediaTimeScale) + 2;
			edit.duration = rng.below(movieLength + 2);
			edit.mediaTime = rng.below(5) == 0 ? -1 : (int32)rng.below(start + 6);
			edit.rate = plainRates ? 0x10000 : rates[rng.below(8)];
			total += (int32)edit.duration;
			c.edits.push_back(edit);
		}

		uint32 kind = rng.below(5);
		c.movieDuration = kind == 0 ? total + (int32)rng.below(30) : (kind == 1 && total > 3 ? total - (int32)rng.below(3) : total);
		if (c.movieDuration < 1)
			c.movieDuration = 1;

		// a single edit that starts at 0 and lasts the whole movie takes the short way
		if (rng.below(6) == 0) {
			c.edits.clear();
			QuickTimeTimeMapRef::Edit whole;
			whole.duration = (uint32)c.movieDuration;
			whole.mediaTime = 0;
			whole.rate = plainRates ? 0x10000 : rates[rng.below(8)];
			c.edits.push_back(whole);
		}
	}

	static uint8 mineFlags(uint16 original) {
		return (uint8)(((original & 1) ? QuickTime::FrameSchedule::kHidden : 0) | ((original & 4) ? QuickTime::FrameSchedule::kKey : 0) |
				((original & 2) ? QuickTime::FrameSchedule::kLast : 0));
	}

	static void toSegments(const Case &c, Common::Array<QuickTime::EditSegment> &segments) {
		Common::Array<QuickTime::EditEntry> entries;
		for (uint i = 0; i < c.edits.size(); i++) {
			QuickTime::EditEntry e;
			e.duration = c.edits[i].duration;
			e.mediaTime = c.edits[i].mediaTime;
			e.rate = (QuickTime::Fixed)c.edits[i].rate;
			entries.push_back(e);
		}
		QuickTime::makeEditSegments(entries, true, 0, segments);
	}

	// The table that the original makes for these edits, unless it faults or an edit ends before it
	// starts.
	static bool referenceTable(const Case &c, QuickTime::Version version, bool video, QuickTimeTimeMapRef::Table &table) {
		bool qt2 = version >= QuickTime::kVersion2_01;
		bool corrected = video && qt2;
		bool fault = false;

		for (uint e = 0; e < c.edits.size(); e++) {
			if (c.edits[e].mediaTime == -1)
				continue;

			bool unused = false;
			int32 factor = QuickTimeTimeMapRef::convert(c.movieTimeScale, c.mediaTimeScale, c.edits[e].rate, unused);
			int32 length;
			if (corrected) {
				int32 scaledRate = QuickTimeTimeMapRef::fixedMul((int32)c.mediaTimeScale, (int32)c.edits[e].rate);
				int32 scale = QuickTimeTimeMapRef::convert(scaledRate, c.movieTimeScale, 0x10000u, unused);
				length = QuickTimeTimeMapRef::fixedMul((int32)c.edits[e].duration, scale);
			} else {
				length = QuickTimeTimeMapRef::fixedMul((int32)c.edits[e].duration, factor);
			}
			int32 first = QuickTimeTimeMapRef::find(c.media, c.edits[e].mediaTime, 0, 0, qt2);
			int32 last = QuickTimeTimeMapRef::find(c.media, (int32)((uint32)length + (uint32)c.edits[e].mediaTime), 0, 0, qt2);
			if (last < first)
				return false;
		}

		QuickTimeTimeMapRef::convertEdits(c.media, c.edits.data(), c.edits.size(), c.mediaTimeScale, c.movieTimeScale, c.movieDuration,
				corrected, qt2, table, fault);
		return !fault && !c.edits.empty();
	}

	void test_the_search_agrees_with_the_original() {
		Random rng(2024);
		uint32 compared = 0;
		uint32 differing = 0;

		for (int round = 0; round < 3000; round++) {
			Case c;
			makeCase(rng, c, true);

			// a schedule that is the media table itself: one edit of the whole movie at the same
			// time scale
			Common::Array<QuickTime::EditSegment> whole;
			whole.push_back(segment(0, c.mediaDuration, 0));
			QuickTime::FrameSchedule s;
			if (!s.build(c.table, whole, 100, c.mediaDuration, 100, c.mediaDuration, true, QuickTime::kVersion2_12))
				continue;

			TS_ASSERT_EQUALS(s.count(), c.media.size());
			for (uint i = 0; i < c.media.size(); i++)
				TS_ASSERT_EQUALS(s.record(i).start, c.media[i].start);

			int32 horizon = c.mediaDuration + 12;
			for (int32 time = -3; time < horizon; time++) {
				int32 expected = QuickTimeTimeMapRef::find(c.media, time, 0, 0, true);
				TS_ASSERT_EQUALS((int32)s.recordAtTime(time) + 1, expected);
				compared++;

				// from the record that is showing, with the slack of the playback, the original
				// answers the same, mostly: see below
				int32 hint = (int32)rng.below(c.media.size() + 1);
				int32 slack = (int32)rng.below(6);
				int32 walked = QuickTimeTimeMapRef::find(c.media, time, hint, slack, true);
				TS_ASSERT_EQUALS(QuickTimeTimeMapRef::find(c.media, time, hint, slack, false), walked);
				TS_ASSERT_EQUALS((int32)s.recordAtTime(time, hint ? (uint32)(hint - 1) : QuickTime::FrameSchedule::kNoRecord, slack) + 1, walked);
				if (walked != expected)
					differing++;
			}
		}
		TS_ASSERT(compared > 10000);
		// the walk back from the record that is showing answers that record for times just before
		// its start: it does happen
		TS_ASSERT(differing > 0);
	}

	void test_the_walk_from_the_current_record() {
		// records at 0, 10, 20, 30; the closing one at 40
		QuickTime::SampleTable t = makeSamples(uniform(4, 10), 0);
		Common::Array<QuickTime::EditSegment> whole;
		whole.push_back(segment(0, 40, 0));
		QuickTime::FrameSchedule s;
		TS_ASSERT(s.build(t, whole, 100, 40, 100, 40, true, QuickTime::kVersion2_12));

		const uint32 none = QuickTime::FrameSchedule::kNoRecord;
		TS_ASSERT_EQUALS(s.recordAtTime(18), 1u);
		TS_ASSERT_EQUALS(s.recordAtTime(18, none, 0), 1u);
		TS_ASSERT_EQUALS(s.recordAtTime(18, 1, 4), 1u);
		// playing backward over the start of record 2 (20): the next four ticks still show it
		TS_ASSERT_EQUALS(s.recordAtTime(19, 2, 4), 2u);
		TS_ASSERT_EQUALS(s.recordAtTime(17, 2, 4), 2u);
		TS_ASSERT_EQUALS(s.recordAtTime(16, 2, 4), 2u);
		TS_ASSERT_EQUALS(s.recordAtTime(15, 2, 4), 1u);
		TS_ASSERT_EQUALS(s.recordAtTime(19, 2, 0), 1u);
		// forward it is exact
		TS_ASSERT_EQUALS(s.recordAtTime(22, 2, 4), 2u);
		TS_ASSERT_EQUALS(s.recordAtTime(24, 2, 4), 2u);
		TS_ASSERT_EQUALS(s.recordAtTime(26, 2, 4), 2u);
		TS_ASSERT_EQUALS(s.recordAtTime(31, 0, 4), 3u);
	}

	void test_the_schedule_agrees_with_the_original_conversion() {
		Random rng(31337);
		static const QuickTime::Version versions[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		uint32 built = 0;

		for (int round = 0; round < 6000; round++) {
			Case c;
			makeCase(rng, c);

			QuickTime::Version version = versions[rng.below(3)];
			bool video = rng.below(3) != 0;
			QuickTimeTimeMapRef::Table expected;
			if (!referenceTable(c, version, video, expected))
				continue;

			Common::Array<QuickTime::EditSegment> segments;
			toSegments(c, segments);
			QuickTime::FrameSchedule s;
			TS_ASSERT(s.build(c.table, segments, c.mediaTimeScale, c.mediaDuration, c.movieTimeScale, c.movieDuration, video, version));
			built++;

			TS_ASSERT_EQUALS(s.count(), expected.size());
			if (s.count() != expected.size())
				continue;

			for (uint i = 0; i < expected.size(); i++) {
				TS_ASSERT_EQUALS(s.record(i).start, expected[i].start);
				TS_ASSERT_EQUALS(s.record(i).flags, mineFlags(expected[i].flags));
				// the records of an empty edit, of a gap and the closing one have no sample
				uint32 sample = expected[i].sample ? (uint32)(expected[i].sample - 1) : QuickTime::FrameSchedule::kNoSample;
				TS_ASSERT_EQUALS(s.record(i).sample, sample);
			}
		}

		TS_ASSERT(built > 3000);
	}

	void test_the_steps_and_the_keys_agree_with_the_original() {
		Random rng(99);
		static const QuickTime::Version versions[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		uint32 compared = 0;

		for (int round = 0; round < 2500; round++) {
			Case c;
			makeCase(rng, c);

			QuickTime::Version version = versions[rng.below(3)];
			bool qt2 = version >= QuickTime::kVersion2_01;
			QuickTimeTimeMapRef::Table t;
			if (!referenceTable(c, version, true, t) || t.size() < 3)
				continue;

			Common::Array<QuickTime::EditSegment> segments;
			toSegments(c, segments);
			QuickTime::FrameSchedule s;
			if (!s.build(c.table, segments, c.mediaTimeScale, c.mediaDuration, c.movieTimeScale, c.movieDuration, true, version) ||
					s.count() != t.size())
				continue;

			int32 count = t.size();
			bool monotonic = true;
			for (int32 i = 0; i + 2 < count; i++)
				monotonic = monotonic && t[i].start <= t[i + 1].start;

			for (int32 id = 1; id <= count; id++) {
				for (int32 frames = -5; frames <= 5; frames++) {
					int32 expected;
					if (!QuickTimeTimeMapRef::step(t, id, frames, qt2, expected))
						continue;
					TS_ASSERT_EQUALS((int32)s.stepRecord(id - 1, frames) + 1, expected);
					compared++;
				}

				// the floor and the limit are numbers of records, with a floor below 1 and a limit
				// beyond the table meaning none
				uint32 floorIndex = rng.below(count);
				TS_ASSERT_EQUALS((int32)s.previousKey(id - 1, floorIndex) + 1, QuickTimeTimeMapRef::prevKey(t, id, (int32)floorIndex + 1));
				TS_ASSERT_EQUALS((int32)s.previousKey(id - 1, 0) + 1, QuickTimeTimeMapRef::prevKey(t, id, 1));
				uint32 limitIndex = rng.below(count + 2);
				TS_ASSERT_EQUALS((int32)s.nextKey(id - 1, limitIndex) + 1, QuickTimeTimeMapRef::nextKey(t, id, (int32)limitIndex + 1));

				uint32 last = id - 1 + rng.below(count - id + 1);
				TS_ASSERT_EQUALS((int32)s.displayableInRange(id - 1, last), QuickTimeTimeMapRef::countDisplayable(t, id, (int32)last + 1));
			}

			if (!monotonic)
				continue;

			int32 horizon = c.movieDuration + 10;
			for (int32 time = -2; time < horizon; time += 1 + rng.below(3)) {
				int32 id = QuickTimeTimeMapRef::find(t, time, 0, 0, qt2);
				TS_ASSERT_EQUALS((int32)s.recordAtTime(time) + 1, id);
				TS_ASSERT_EQUALS((int32)s.displayedRecordAtTime(time) + 1, QuickTimeTimeMapRef::displayableAtTime(t, time, qt2));

				for (int32 frames = -3; frames <= 3; frames++) {
					bool valid;
					int32 expected = QuickTimeTimeMapRef::timeAfterFrameStep(t, time, frames, c.movieDuration, qt2, valid);
					if (valid)
						TS_ASSERT_EQUALS(s.timeAfterFrameStep(time, frames), expected);

					TS_ASSERT_EQUALS(s.timeAfterKeyFrameStep(time, frames), QuickTimeTimeMapRef::keyFrameStep(t, id, time, frames));
					compared++;
				}
			}
		}
		TS_ASSERT(compared > 20000);
	}

	// the pieces of a sound track

	static void audioCase(Random &rng, QuickTime::SampleTable &table, QuickTimeTimeMapRef::SoundTrack &ref, QuickTime::AudioFormat &format,
			Common::Array<QuickTimeTimeMapRef::SoundSegment> &refSegments, Common::Array<QuickTime::EditSegment> &segments, uint32 &totalFrames,
			bool qt2) {
		static const uint32 rates[] = {8000, 11025, 22050, 44100};
		static const uint32 movieScales[] = {600, 1000, 30, 90000};
		static const uint32 editRates[] = {0x10000, 0x10000, 0x10000, 0x10000, 0x20000, 0x8000, 0xC000, 0x30000};

		uint32 channels = 1 + rng.below(2);
		bool ima4 = qt2 && rng.below(4) == 0;
		uint32 shift = ima4 ? channels : rng.below(3);

		format.frameShift = shift;
		format.channels = channels;
		format.ima4 = ima4;
		format.sampleRate = rates[rng.below(4)];
		format.movieTimeScale = movieScales[rng.below(4)];
		format.editRate = qt2 ? format.sampleRate : rates[rng.below(4)];

		table = QuickTime::SampleTable();
		table.hasStsz = true;
		table.hasStsc = true;
		table.hasStco = true;
		table.constantSize = 1;
		uint32 chunkCount = 1 + rng.below(6);
		uint32 frames = 0;
		uint32 perChunk = rng.below(3) == 0 ? 1 + rng.below(40000) : 1 + rng.below(9000);
		for (uint32 i = 0; i < chunkCount; i++) {
			table.chunkOffsets.push_back(1000 + i * 100000);
			frames += perChunk;
		}
		QuickTime::SampleToChunkEntry entry;
		entry.firstChunk = 0;
		entry.samplesPerChunk = perChunk;
		entry.descriptionId = 1;
		table.sampleToChunk.push_back(entry);
		table.declaredSamples = frames;
		table.finish();
		totalFrames = frames;

		ref.chunks.clear();
		for (uint32 i = 0; i < chunkCount; i++) {
			QuickTimeTimeMapRef::SoundChunk c;
			c.firstSample = i * perChunk;
			c.chunkOffset = 1000 + i * 100000;
			c.sampleCount = perChunk;
			ref.chunks.push_back(c);
		}
		ref.movieTimeScale = format.movieTimeScale;
		ref.integerSampleRate = format.editRate;
		ref.sampleRate = format.sampleRate;
		ref.audioFrameShift = shift;
		ref.channelShift = channels - 1;
		ref.ima4 = ima4;

		uint32 editCount = 1 + rng.below(4);
		int32 start = 0;
		refSegments.clear();
		segments.clear();
		for (uint32 e = 0; e < editCount; e++) {
			QuickTimeTimeMapRef::SoundSegment r;
			r.startTime = start;
			r.duration = 1 + rng.below(format.movieTimeScale * 3);
			uint32 kind = rng.below(6);
			r.mediaTime = kind == 0 ? -1 : (int32)rng.below(frames);
			r.mediaRate = (int32)editRates[rng.below(8)];
			if (kind == 0)
				r.mediaRate = 0x10000;
			start += r.duration;
			refSegments.push_back(r);

			QuickTime::EditSegment m;
			m.movieStart = r.startTime;
			m.duration = r.duration;
			m.mediaTime = r.mediaTime;
			m.rate = r.mediaRate;
			segments.push_back(m);
		}
	}

	static bool samePieces(const Common::Array<QuickTime::AudioPiece> &mine, const Common::Array<QuickTimeTimeMapRef::SoundPiece> &ref) {
		if (mine.size() != ref.size())
			return false;
		for (uint i = 0; i < mine.size(); i++) {
			if (mine[i].movieTime != ref[i].position || mine[i].offset != (int64)ref[i].offset || (int32)mine[i].frames != ref[i].frames ||
					mine[i].rate != ref[i].rate)
				return false;
		}
		return true;
	}

	void test_the_pieces_agree_with_the_original() {
		Random rng(555);
		uint32 compared = 0;
		uint32 manyPieces = 0;

		for (int round = 0; round < 4000; round++) {
			bool qt2 = rng.below(3) != 0;
			QuickTime::Version version = qt2 ? (rng.below(2) ? QuickTime::kVersion2_12 : QuickTime::kVersion2_01) : QuickTime::kVersion1_1;

			QuickTime::SampleTable table;
			QuickTimeTimeMapRef::SoundTrack ref;
			QuickTime::AudioFormat format;
			Common::Array<QuickTimeTimeMapRef::SoundSegment> refSegments;
			Common::Array<QuickTime::EditSegment> segments;
			uint32 frames;
			audioCase(rng, table, ref, format, refSegments, segments, frames, qt2);

			Common::Array<QuickTimeTimeMapRef::SoundPiece> expected;
			bool ok = qt2 ? QuickTimeTimeMapRef::pieces212(ref, refSegments, expected) : QuickTimeTimeMapRef::pieces11(ref, refSegments, expected);
			if (!ok)
				continue;

			Common::Array<QuickTime::AudioPiece> pieces;
			TS_ASSERT(QuickTime::buildAudioPieces(table, segments, format, version, pieces));
			bool same = samePieces(pieces, expected);
			TS_ASSERT(same);
			if (!same && compared < 5) {
				TS_FAIL(Common::String::format("round %d: %u pieces, original %u", round, pieces.size(), expected.size()).c_str());
				return;
			}
			compared++;
			if (pieces.size() > 8)
				manyPieces++;
		}

		TS_ASSERT(compared > 2500);
		TS_ASSERT(manyPieces > 500);
	}

	void test_the_pieces_of_a_plain_sound_track() {
		// 12000 frames of 8-bit mono sound at 8000 Hz in chunks of 4000, in a movie of 600 per
		// second: 2.x cuts a piece at 0x1F00 = 7936 bytes
		QuickTime::SampleTable table;
		table.hasStsz = true;
		table.hasStsc = true;
		table.hasStco = true;
		table.constantSize = 1;
		table.declaredSamples = 12000;
		QuickTime::SampleToChunkEntry entry;
		entry.firstChunk = 0;
		entry.samplesPerChunk = 4000;
		entry.descriptionId = 1;
		table.sampleToChunk.push_back(entry);
		table.chunkOffsets.push_back(100);
		table.chunkOffsets.push_back(5000);
		table.chunkOffsets.push_back(9000);
		table.finish();

		QuickTime::AudioFormat format;
		format.frameShift = 0;
		format.channels = 1;
		format.ima4 = false;
		format.sampleRate = 8000;
		format.editRate = 8000;
		format.movieTimeScale = 600;

		Common::Array<QuickTime::EditSegment> edits;
		edits.push_back(segment(0, 900, 0));   // 1.5 s: 12000 frames

		Common::Array<QuickTime::AudioPiece> pieces;
		TS_ASSERT(QuickTime::buildAudioPieces(table, edits, format, QuickTime::kVersion2_12, pieces));
		TS_ASSERT_EQUALS(pieces.size(), 3u);
		TS_ASSERT_EQUALS(pieces[0].offset, 100);
		TS_ASSERT_EQUALS(pieces[0].frames, 4000u);
		TS_ASSERT_EQUALS(pieces[0].movieTime, 0);
		TS_ASSERT_EQUALS(pieces[1].offset, 5000);
		TS_ASSERT_EQUALS(pieces[1].movieTime, 300);   // 4000 frames at 8000 Hz in 600ths
		TS_ASSERT_EQUALS(pieces[2].offset, 9000);
		TS_ASSERT_EQUALS(pieces[2].movieTime, 600);

		// a rate of 2 plays twice as many frames in the same time: the first piece is cut by the
		// chunk
		edits.clear();
		edits.push_back(segment(0, 450, 1000, 0x20000));
		TS_ASSERT(QuickTime::buildAudioPieces(table, edits, format, QuickTime::kVersion2_12, pieces));
		TS_ASSERT_EQUALS(pieces[0].offset, 100 + 1000);
		TS_ASSERT_EQUALS(pieces[0].frames, 3000u);
		TS_ASSERT_EQUALS(pieces[0].rate, 0x20000);
		TS_ASSERT_EQUALS(pieces[0].movieTime, 0);
		TS_ASSERT_EQUALS(pieces[1].offset, 5000);
		TS_ASSERT_EQUALS(pieces[1].movieTime, 113);   // the 3000 frames took 1500 frames of the edit: 112.5 ticks, rounded up

		// an empty edit is silence, cut like any other
		edits.clear();
		edits.push_back(segment(0, 600, -1));
		edits.push_back(segment(600, 300, 0));
		TS_ASSERT(QuickTime::buildAudioPieces(table, edits, format, QuickTime::kVersion2_12, pieces));
		TS_ASSERT_EQUALS(pieces[0].offset, -1);
		TS_ASSERT_EQUALS(pieces[0].frames, 7936u);
		TS_ASSERT_EQUALS(pieces[1].offset, -1);
		TS_ASSERT_EQUALS(pieces[1].frames, 64u);
		TS_ASSERT_EQUALS(pieces[2].offset, 100);
		TS_ASSERT_EQUALS(pieces[2].movieTime, 600);
		TS_ASSERT_EQUALS(QuickTime::audioPieceAtTime(pieces, 599), 1u);
		TS_ASSERT_EQUALS(QuickTime::audioPieceAtTime(pieces, 600), 2u);
		TS_ASSERT_EQUALS(QuickTime::audioPieceAtTime(pieces, 0), 0u);
		TS_ASSERT_EQUALS(QuickTime::audioPieceAtTime(pieces, 100000), 2u);
		TS_ASSERT_EQUALS(QuickTime::audioFramesInto(pieces[2], 630, format, QuickTime::kVersion2_12), 400);

		// an edit that starts after the last frame, and a rate of 0, give nothing to read
		edits.clear();
		edits.push_back(segment(0, 600, 20000));
		TS_ASSERT(QuickTime::buildAudioPieces(table, edits, format, QuickTime::kVersion2_12, pieces));
		TS_ASSERT_EQUALS(pieces.size(), 0u);
		edits.clear();
		edits.push_back(segment(0, 100, 0, 0));
		TS_ASSERT(QuickTime::buildAudioPieces(table, edits, format, QuickTime::kVersion2_12, pieces));
		TS_ASSERT(pieces.size() > 0);
		TS_ASSERT_EQUALS(pieces[0].offset, -1);
	}

	void test_ima4_pieces_start_at_a_packet() {
		QuickTime::SampleTable table;
		table.hasStsz = true;
		table.hasStsc = true;
		table.hasStco = true;
		table.constantSize = 1;
		table.declaredSamples = 6400;
		QuickTime::SampleToChunkEntry entry;
		entry.firstChunk = 0;
		entry.samplesPerChunk = 3200;
		entry.descriptionId = 1;
		table.sampleToChunk.push_back(entry);
		table.chunkOffsets.push_back(1000);
		table.chunkOffsets.push_back(9000);
		table.finish();

		QuickTime::AudioFormat format;
		format.frameShift = 2;
		format.channels = 2;
		format.ima4 = true;
		format.sampleRate = 22050;
		format.editRate = 22050;
		format.movieTimeScale = 600;

		// from frame 130 of the first chunk: the packet that holds it is the third (frames 128 to
		// 191), 2 channels of 34 bytes each
		Common::Array<QuickTime::EditSegment> edits;
		edits.push_back(segment(0, 100, 130));
		Common::Array<QuickTime::AudioPiece> pieces;
		TS_ASSERT(QuickTime::buildAudioPieces(table, edits, format, QuickTime::kVersion2_12, pieces));
		TS_ASSERT_EQUALS(pieces[0].offset, 1000 + 2 * 34 * 2);

		// the same frame without 'ima4' is a plain frame offset
		format.ima4 = false;
		TS_ASSERT(QuickTime::buildAudioPieces(table, edits, format, QuickTime::kVersion2_12, pieces));
		TS_ASSERT_EQUALS(pieces[0].offset, 1000 + 130 * 4);
	}

	void test_garbage_never_crashes() {
		// edits, time scales and tables of any value: the answers do not matter, the calls must
		// come back
		Random rng(808);
		static const QuickTime::Version versions[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};

		for (int round = 0; round < 3000; round++) {
			uint32 count = 1 + rng.below(20);
			Common::Array<uint32> durations;
			for (uint32 i = 0; i < count; i++)
				durations.push_back(rng.below(3) == 0 ? rng.next() * 256u : rng.below(50));
			QuickTime::SampleTable table = makeSamples(durations, rng.below(4));

			Common::Array<QuickTime::EditSegment> edits;
			uint32 editCount = rng.below(6);
			for (uint32 e = 0; e < editCount; e++) {
				QuickTime::EditSegment edit;
				edit.movieStart = (int32)(rng.next() * 256u);
				edit.duration = rng.below(3) == 0 ? (int32)(rng.next() * 256u) : (int32)rng.below(100);
				edit.mediaTime = rng.below(3) == 0 ? (int32)(rng.next() * 256u) : (int32)rng.below(100) - 1;
				edit.rate = (QuickTime::Fixed)(rng.below(2) ? rng.next() * 256u : rng.below(0x40000));
				edits.push_back(edit);
			}

			QuickTime::Version version = versions[rng.below(3)];
			QuickTime::TimeScale mediaScale = (QuickTime::TimeScale)(rng.below(3) == 0 ? rng.next() * 256u : rng.below(100));
			QuickTime::TimeScale movieScale = (QuickTime::TimeScale)(rng.below(3) == 0 ? rng.next() * 256u : rng.below(100));
			QuickTime::FrameSchedule schedule;
			bool built = schedule.build(table, edits, mediaScale, (int32)rng.next(), movieScale, (int32)(rng.next() * 256u),
					rng.below(2) != 0, version);

			if (built) {
				for (int probe = 0; probe < 20; probe++) {
					QuickTime::TimeValue time = (int32)(rng.next() * 256u) >> rng.below(20);
					uint32 record = schedule.recordAtTime(time);
					TS_ASSERT(record < schedule.count());
					TS_ASSERT(schedule.recordAtTime(time, rng.below(schedule.count() + 2), (int32)rng.below(8)) < schedule.count());
					TS_ASSERT(schedule.displayedRecordAtTime(time) < schedule.count());
					schedule.timeAfterFrameStep(time, (int32)rng.below(9) - 4);
					schedule.timeAfterKeyFrameStep(time, (int32)rng.below(9) - 4);
					TS_ASSERT(schedule.stepRecord(record, (int32)rng.below(9) - 4) < schedule.count());
					schedule.previousKey(record, rng.below(schedule.count() + 3));
					schedule.nextKey(record, rng.below(schedule.count() + 3));
					schedule.displayableInRange(rng.below(schedule.count() + 3), rng.below(schedule.count() + 3));
					schedule.startTime((int32)rng.next());
				}
			}

			QuickTime::AudioFormat format;
			format.frameShift = rng.below(40);
			format.channels = rng.below(4);
			format.ima4 = rng.below(2) != 0;
			format.sampleRate = rng.below(3) == 0 ? rng.next() * 256u : rng.below(50000);
			format.editRate = rng.below(3) == 0 ? rng.next() * 256u : rng.below(50000);
			format.movieTimeScale = movieScale;

			QuickTime::SampleTable audio;
			audio.hasStsz = audio.hasStsc = audio.hasStco = true;
			audio.constantSize = 1 + rng.below(4);
			audio.declaredSamples = rng.next() * 256u;
			QuickTime::SampleToChunkEntry run;
			run.firstChunk = 0;
			run.samplesPerChunk = rng.below(3) == 0 ? rng.next() * 256u : rng.below(20000);
			run.descriptionId = 1;
			audio.sampleToChunk.push_back(run);
			for (uint32 i = 0; i < 1 + rng.below(5); i++)
				audio.chunkOffsets.push_back((uint64)rng.next() * 256u);
			audio.finish();

			Common::Array<QuickTime::AudioPiece> pieces;
			QuickTime::buildAudioPieces(audio, edits, format, version, pieces, 5000);
			QuickTime::audioPieceAtTime(pieces, (int32)rng.next());
			if (!pieces.empty())
				QuickTime::audioFramesInto(pieces[0], (int32)rng.next(), format, version);

			QuickTime::legacyMulDiv((int32)rng.next(), (int32)rng.next(), (int32)rng.next(), rng.below(2) != 0);
			QuickTime::legacyFixedMul((int32)rng.next(), (int32)rng.next());
			QuickTime::legacyTimeScaleFactor((int32)(rng.next() * 256u), rng.next() * 256u, rng.next() * 256u);
			QuickTime::legacyInverseRate(rng.next() * 256u);
		}
	}

	void test_unusable_tables_are_refused() {
		QuickTime::FrameSchedule s;
		Common::Array<QuickTime::EditSegment> edits;
		edits.push_back(segment(0, 100, 0));

		QuickTime::SampleTable none = makeSamples(Common::Array<uint32>(), 0);
		TS_ASSERT(!s.build(none, edits, 100, 100, 100, 100, true, QuickTime::kVersion2_12));
		TS_ASSERT_EQUALS(s.count(), 0u);

		// fewer start times than samples
		QuickTime::SampleTable t = makeSamples(uniform(5, 10), 0);
		t.declaredSamples = 9;
		t.finish();
		TS_ASSERT(!s.build(t, edits, 100, 50, 100, 100, true, QuickTime::kVersion2_12));

		// more records than allowed
		QuickTime::SampleTable many = makeSamples(uniform(50, 10), 0);
		TS_ASSERT(!s.build(many, edits, 100, 500, 100, 500, true, QuickTime::kVersion2_12, 40));
		TS_ASSERT(s.build(many, edits, 100, 500, 100, 500, true, QuickTime::kVersion2_12, 60));

		// an edit list that repeats the whole media cannot blow up
		Common::Array<QuickTime::EditSegment> repeated;
		for (int i = 0; i < 100; i++)
			repeated.push_back(segment(i * 10, 10, 0));
		TS_ASSERT(!s.build(many, repeated, 100, 500, 100, 1000, true, QuickTime::kVersion2_12, 90));
		TS_ASSERT(s.build(many, repeated, 100, 500, 100, 1000, true, QuickTime::kVersion2_12, 400));
	}
};
