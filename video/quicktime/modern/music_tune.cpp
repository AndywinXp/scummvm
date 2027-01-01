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

#include "video/quicktime/modern/music_tune.h"

#include "common/endian.h"
#include "common/ptr.h"

#include "video/quicktime/common/fixmath.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

enum EventType {
	kEventRest = 0,
	kEventNote = 1,
	kEventControl = 2,
	kEventMarker = 3,
	kEventExtendedNote = 9,
	kEventExtendedControl = 10,
	kEventKnob = 11,
	kEventGeneral = 15
};

enum GeneralEvent {
	kGeneralNoteRequest = 1,
	kGeneralDifference = 5,
	kGeneralPartKey = 4,
	kGeneralAtomicInstrument = 6,
	kGeneralKnob = 7,
	kGeneralMidiChannel = 8,
	kGeneralPartChange = 9,
	kGeneralPartMix = 12,
	kGeneralLoopStart = 20,
	kGeneralLoopEnd = 21,
	kGeneralLoopCondition = 22,
	kGeneralInvertSkip = 23,
	kGeneralClearSkip = 24
};

const uint32 kEndMarker = 0x60000000;
const uint32 kInfiniteDuration = 0x3FFFFF;
const uint32 kMuteFlag = 1;

// The size of a note request, as it is in a header
const uint32 kNoteRequestSize = 84;

// The most events that one call plays without a rest in them: a damaged tune whose loops never end
// must not stop the host
const int kMaxEventsPerSchedule = 1 << 20;

uint32 eventType(byte first) {
	const uint32 masked = first & 0xE0;
	return masked > 0x60 ? (uint32)first >> 4 : masked >> 5;
}

// The number of 32 bit words of an event, 0 for one that does not fit in what is left of the stream
uint32 eventWords(const byte *event, const byte *end) {
	if (end - event < 4)
		return 0;

	const uint32 kind = (event[0] & 0xC0) >> 6;
	uint32 count;
	if (kind != 3) {
		count = kind < 2 ? 1 : 2;
	} else {
		count = READ_BE_UINT16(event + 2);
		if (count < 2) {
			if (end - event < 8)
				return 0;

			count = READ_BE_UINT32(event + 4);
		}
	}

	return count && count <= (uint32)(end - event) / 4 ? count : 0;
}

// The kind of a general event: the last word has it split in two
uint32 generalSubtype(const byte *event, uint32 words) {
	const uint32 last = READ_BE_UINT32(event + 4 * (words - 1));
	return (((last >> 24) & 0x3F) << 8) | ((last >> 16) & 0xFF);
}

uint32 generalPart(const byte *event) {
	return (READ_BE_UINT32(event) >> 16) & 0xFFF;
}

} // End of anonymous namespace

TunePlayer::TunePlayer(TuneSink *sink) : _sink(sink), _position(nullptr), _positionEnd(nullptr), _loopDepth(0), _currentTime(0), _clock(0), _armed(false),
		_rate(0x10000), _volume(0x10000), _balance(0) {
	memset(_sharedChannel, 0, sizeof(_sharedChannel));
	memset(_sharedOwner, 0, sizeof(_sharedOwner));
	memset(_loops, 0, sizeof(_loops));
}

TunePlayer::~TunePlayer() {
	releaseParts();
}

void TunePlayer::releaseParts() {
	stop(false);

	for (uint i = 1; i < _parts.size(); i++) {
		if (_parts[i].channel)
			_sink->closeChannel(_parts[i].channel);
	}

	for (uint i = 0; i < kSharedChannels; i++) {
		if (_sharedChannel[i])
			_sink->closeChannel(_sharedChannel[i]);

		_sharedChannel[i] = 0;
		_sharedOwner[i] = 0;
	}

	_parts.clear();
	_partIndexByNumber.clear();
}

uint32 TunePlayer::setHeader(const byte *data, uint32 size) {
	releaseParts();

	// The parts are numbered in the order that their note requests come in: a part is made for each
	// of them
	_partIndexByNumber.resize(kPartNumbers);
	for (uint i = 0; i < kPartNumbers; i++)
		_partIndexByNumber[i] = 0;

	const byte *end = data + size;
	uint total = 0;
	for (const byte *event = data; event + 4 <= end;) {
		const uint32 words = eventWords(event, end);
		if (!words)
			break;

		const uint32 type = eventType(event[0]);
		if (type == kEventGeneral) {
			const uint32 subtype = generalSubtype(event, words);
			if (subtype == kGeneralNoteRequest || subtype == kGeneralAtomicInstrument)
				_partIndexByNumber[generalPart(event)] = (uint16)++total;
		} else if (type == kEventMarker && READ_BE_UINT32(event) == kEndMarker) {
			break;
		}

		event += 4 * words;
	}

	if (!total) {
		_partIndexByNumber.clear();
		return 0;
	}

	_parts.resize(total + 1);
	for (const byte *event = data; event + 4 <= end;) {
		const uint32 words = eventWords(event, end);
		if (!words)
			break;

		const uint32 type = eventType(event[0]);
		if (type == kEventMarker && READ_BE_UINT32(event) == kEndMarker)
			break;

		const byte *next = event + 4 * words;
		if (type != kEventGeneral || words < 2) {
			event = next;
			continue;
		}

		const uint32 number = generalPart(event);
		const uint16 index = _partIndexByNumber[number];
		if (!index) {
			event = next;
			continue;
		}

		Part &part = _parts[index];
		const byte *body = event + 4;
		part.number = (uint16)number;
		switch (generalSubtype(event, words)) {
		case kGeneralNoteRequest: {
			if (words < 2 + kNoteRequestSize / 4)
				break;

			TuneNoteRequest request;
			request.polyphony = (int16)READ_BE_UINT16(body + 2);
			request.synthesizerType = READ_BE_UINT32(body + 8);
			request.hasInstrumentName = body[44] != 0;
			request.instrumentNumber = READ_BE_UINT32(body + 76);
			request.gmNumber = READ_BE_UINT32(body + 80);
			part.transpose = 0;

			if (part.sharedChannel) {
				// Parts of one shared channel play on one channel of the sink, and the instrument
				// is set when another part takes it over
				const bool listed = request.instrumentNumber >= 1 && request.instrumentNumber <= 16512;
				part.instrument = (uint16)(listed ? request.instrumentNumber : request.gmNumber);
				if (!_sharedChannel[part.sharedChannel]) {
					_sharedChannel[part.sharedChannel] = _sink->openChannel(request);
					_sharedOwner[part.sharedChannel] = (int16)index;
				}
			} else {
				part.channel = _sink->openChannel(request);
			}

			break;
		}
		case kGeneralPartKey:
			if (words < 4)
				break;

			if (number == kPartNumbers - 1) {
				for (uint i = 1; i < _parts.size(); i++)
					_parts[i].transpose = READ_BE_UINT16(body + 6);
			} else {
				part.transpose = READ_BE_UINT16(body + 6);
			}

			break;
		case kGeneralMidiChannel: {
			if (words < 3)
				break;

			const uint32 channel = READ_BE_UINT32(body);
			part.sharedChannel = channel < kSharedChannels ? (uint8)channel : 0;
			break;
		}
		case kGeneralPartMix:
			if (words >= 6) {
				part.volume = (Fixed)READ_BE_UINT32(body + 4);
				part.balance = (int32)READ_BE_UINT32(body + 8);
				part.mixFlags = READ_BE_UINT32(body + 12);
			}

			break;
		default:
			break;
		}

		event = next;
	}

	return total;
}

QuickTime::TimeValue TunePlayer::queueTime() const {
	int64 total = 0;
	for (uint i = 0; i < _queue.size(); i++) {
		const Piece &piece = _queue[i];
		if (piece.rate)
			total += (int64)(int32)(piece.stop - piece.start) * 0x10000 / piece.rate;
	}

	return (TimeValue)total;
}

void TunePlayer::insertEvent(TimeValue key, uint8 kind, int32 subject, int32 value, int32 second) {
	QueuedEvent event;
	event.key = key;
	event.kind = kind;
	event.subject = subject;
	event.value = value;
	event.second = second;

	// After the entries of the same time
	uint place = _events.size();
	while (place > 0 && _events[place - 1].key > key)
		place--;

	_events.insert_at(place, event);
}

uint32 TunePlayer::channelOf(uint32 partIndex) const {
	if (partIndex >= _parts.size())
		return 0;

	const Part &part = _parts[partIndex];
	return part.channel ? part.channel : _sharedChannel[part.sharedChannel];
}

void TunePlayer::selectInstrument(uint32 partIndex, uint32 channel) {
	const Part &part = _parts[partIndex];
	if (part.sharedChannel && _sharedOwner[part.sharedChannel] != (int16)partIndex) {
		_sink->setInstrument(channel, part.instrument);
		_sharedOwner[part.sharedChannel] = (int16)partIndex;
	}
}

void TunePlayer::applyPartVolume(uint32 partIndex) {
	const Part &part = _parts[partIndex];
	Fixed volume = part.volume;
	if (part.mixFlags & kMuteFlag)
		volume = 0;

	const Fixed scaled = fixMul(_volume, volume);
	if (part.channel) {
		_sink->setVolume(part.channel, scaled);
		return;
	}

	for (uint i = 0; i < kSharedChannels; i++) {
		if (_sharedOwner[i] == (int16)partIndex)
			_sink->setVolume(_sharedChannel[i], scaled);
	}
}

void TunePlayer::setVolume(Fixed volume) {
	_volume = volume;
	for (uint i = 1; i < _parts.size(); i++)
		applyPartVolume(i);
}

void TunePlayer::setBalance(int32 balance) {
	_balance = balance;
	for (uint i = 1; i < _parts.size(); i++)
		_sink->setBalance(_parts[i].channel, balance);

	for (uint i = 0; i < kSharedChannels; i++)
		_sink->setBalance(_sharedChannel[i], balance);
}

void TunePlayer::resetAllChannels() {
	for (uint i = 0; i < _parts.size(); i++)
		_sink->resetChannel(_parts[i].channel);

	for (uint i = 0; i < kSharedChannels; i++)
		_sink->resetChannel(_sharedChannel[i]);

	setVolume(_volume);
}

bool TunePlayer::queue(const byte *tune, uint32 size, Fixed rate, uint32 startPosition, uint32 stopPosition, uint32 flags) {
	if (_queue.size() >= kQueueDepth)
		return false;

	int32 stop = (int32)stopPosition;
	if (stop < 0)
		stop = 0x7FFFFFFF;

	const bool startNow = (flags & kTuneStartNow) != 0 || _queue.empty();
	_armed = false;
	if (flags & kTuneStartNow) {
		resetAllChannels();
		_events.clear();
		_queue.clear();
	}

	Piece piece;
	if (tune) {
		piece.tune.reset(new Common::Array<byte>());
		piece.tune->resize(size);
		memcpy(piece.tune->data(), tune, size);
	} else {
		// Silence is a rest as long as the piece and the end marker
		piece.tune.reset(new Common::Array<byte>());
		piece.tune->resize(8);
		WRITE_BE_UINT32(piece.tune->data(), (uint32)stop & 0xFFFFFF);
		WRITE_BE_UINT32(piece.tune->data() + 4, kEndMarker);
	}

	piece.start = startPosition;
	piece.stop = (uint32)stop;
	piece.rate = rate;
	piece.flags = flags;
	piece.duration = (TimeValue)((uint32)stop - startPosition);
	_queue.push_back(piece);

	if (startNow) {
		// The first piece starts the clock; one that starts again goes on from where the clock is
		TimeValue key = 0;
		if (_events.empty())
			_clock = 0;
		else
			key = (TimeValue)(_clock >> 16);

		insertEvent(key, kQueuedStartPiece, 0, 0);
	}

	if (!_events.empty())
		_currentTime = _events[0].key;

	if (startNow)
		_rate = rate;

	_armed = !_events.empty();
	pump();
	return true;
}

void TunePlayer::stop(bool resetChannels) {
	_armed = false;
	if (resetChannels)
		resetAllChannels();

	_events.clear();
	_queue.clear();
	_position = nullptr;
	_positionEnd = nullptr;
}

void TunePlayer::advance(int64 ticks) {
	// A step is at most 32768 ticks, so that the products below stay in 64 bits whatever the rate
	// of the piece is
	const int64 step = (int64)1 << 31;
	while (_armed && ticks > 0) {
		const int64 part = ticks < step ? ticks : step;
		advanceStep(part);
		ticks -= part;
	}
}

void TunePlayer::advanceStep(int64 ticks) {
	int64 remaining = ticks;
	while (_armed && remaining >= 0) {
		const int64 wake = (int64)_currentTime << 16;
		if (_clock < wake) {
			if (_rate <= 0)
				return;

			// The time that the clock needs to get to the next event, as it would take at the rate
			// 1.0 (an event that is too far to be reached in a step is not)
			if (wake - _clock > ((int64)1 << 46))
				return;

			const int64 needed = ((wake - _clock) * 0x10000 + _rate - 1) / _rate;
			if (needed > remaining) {
				_clock += remaining * _rate / 0x10000;
				return;
			}

			remaining -= needed;
			_clock = wake;
		}

		callback();
	}
}

// Run the player while its next event is due: the callback of the time base
void TunePlayer::pump() {
	for (int guard = 0; _armed && _clock >= ((int64)_currentTime << 16) && guard < 100000; guard++)
		callback();
}

void TunePlayer::callback() {
	const TimeValue startTime = _currentTime;
	for (int guard = 0; guard < 100000; guard++) {
		int32 delay = dispatchQueued();
		if (!delay || _queue.empty()) {
			// What is queued still plays when the pieces are over
			if (_events.empty()) {
				_armed = false;
				return;
			}

			_currentTime = _events[0].key;
		} else {
			if (delay <= 0)
				delay = 0;

			const int32 scheduled = scheduleEvents(_currentTime + delay, _position, _positionEnd, _currentTime, _queue[0].duration);
			if (scheduled >= 0) {
				if (scheduled) {
					TimeValue key = scheduled + _currentTime;
					if (key < _queue[0].duration) {
						insertEvent(key, kQueuedContinue, -1, 0);
					} else {
						key = _queue[0].duration;
						insertEvent(key, kQueuedEndPiece, 0, 0);
					}

					_currentTime = _events[0].key;
				}
			} else {
				insertEvent(_currentTime, kQueuedEndPiece, 0, 0);
			}
		}

		if (_currentTime != startTime) {
			if (!_queue.empty())
				_rate = _queue[0].rate;

			return;
		}
	}

	_armed = false;
}

// Play what is queued for the current time; -1 when nothing is, and otherwise the value of the last
// continue
int32 TunePlayer::dispatchQueued() {
	int32 result = 0;
	if (_events.empty() || _events[0].key > _currentTime)
		return -1;

	while (!_events.empty() && _events[0].key == _currentTime) {
		const QueuedEvent event = _events[0];
		_events.remove_at(0);
		const uint32 channel = event.kind == kQueuedNoteOff || event.kind == kQueuedPartChange || event.kind == kQueuedKnob ? channelOf(event.subject) : 0;

		switch (event.kind) {
		case kQueuedKnob:
			_sink->setKnob(channel, event.value, event.second);
			break;
		case kQueuedNoteOff:
			_sink->playNote(channel, event.value, 0);
			break;
		case kQueuedContinue:
			result = event.subject;
			break;
		case kQueuedPartChange: {
			const uint32 newPart = event.value;
			if (newPart && newPart < _parts.size()) {
				_sink->setInstrument(channel, _parts[newPart].instrument);
				_sharedOwner[_parts[newPart].sharedChannel] = (int16)newPart;
				applyPartVolume(newPart);
			}

			break;
		}
		case kQueuedStartPiece: {
			const int32 started = startPiece();
			if (started >= 0)
				insertEvent(started + _currentTime, kQueuedContinue, -1, 0);

			break;
		}
		case kQueuedEndPiece: {
			if (_queue.size() <= 1) {
				_queue.clear();
				_position = nullptr;
				_positionEnd = nullptr;
				break;
			}

			_queue.remove_at(0);
			const int32 started = startPiece();
			if (started >= 0)
				insertEvent(started + _currentTime, kQueuedContinue, -1, 0);

			break;
		}
		default:
			break;
		}
	}

	return result;
}

// Start the first piece of the queue: what the tune did before its start position is played to
// catch up, and the time to wait is what is left of the rest that the start position is in
int32 TunePlayer::startPiece() {
	Piece &piece = _queue[0];
	_loopDepth = 0;
	_position = piece.tune->data();
	_positionEnd = _position + piece.tune->size();

	const int32 result = prescan(_position, _positionEnd, (TimeValue)piece.start, (TimeValue)piece.stop, (piece.flags & kTunePlayDifference) != 0);
	piece.duration = (TimeValue)piece.stop;
	if (piece.stop != 0xFFFFFFFFu && piece.stop != 0x7FFFFFFFu)
		piece.duration = (TimeValue)((uint32)_currentTime - piece.start + piece.stop);

	return result;
}

int32 TunePlayer::prescan(const byte *&position, const byte *end, TimeValue startPosition, TimeValue stopPosition, bool difference) {
	const byte *event = position;
	if (difference) {
		// The sequence of the tune that sets the state of the parts comes after a general event of
		// its own
		bool finished = false;
		while (!finished && event + 4 <= end) {
			const uint32 words = eventWords(event, end);
			if (!words)
				break;

			if (eventType(event[0]) == kEventGeneral) {
				if (generalSubtype(event, words) == kGeneralDifference) {
					const byte *inside = event + 4;
					scheduleEvents(_currentTime, inside, end, startPosition + _currentTime, _currentTime + stopPosition);
					finished = true;
				}
			} else if (READ_BE_UINT32(event) == kEndMarker) {
				finished = true;
			}

			event += 4 * words;
		}
	}

	TimeValue elapsed = 0;
	event = position;
	while (elapsed < startPosition) {
		const int32 scheduled = scheduleEvents(_currentTime, event, end, startPosition + _currentTime - elapsed, _currentTime - elapsed + stopPosition);
		if (scheduled < 0)
			insertEvent(_currentTime, kQueuedEndPiece, 0, 0);

		elapsed = scheduled <= 0 ? startPosition : elapsed + scheduled;
	}

	position = event;
	return elapsed - startPosition;
}

// Play the events of the stream from a position until a rest, the end marker or the end of the
// window. The notes that end within the window have their end queued. The result is the length of
// the rest that stops it, and -1 when the tune, the window or an event that cannot be read ends the
// piece.
int32 TunePlayer::scheduleEvents(TimeValue time, const byte *&position, const byte *end, TimeValue windowStart, TimeValue windowEnd) {
	const byte *event = position;
	bool skipping = false;
	int32 result = -1;

	for (int played = 0; event + 4 <= end && played < kMaxEventsPerSchedule; played++) {
		if (time > windowEnd)
			break;

		const uint32 words = eventWords(event, end);
		if (!words)
			break;

		const uint32 first = READ_BE_UINT32(event);
		const uint32 last = READ_BE_UINT32(event + 4 * (words - 1));
		const uint32 type = eventType(event[0]);
		const byte *next = event + 4 * words;

		uint32 partNumber;
		if (words == 1 && type != kEventRest)
			partNumber = (first >> 24) & 0x1F;
		else
			partNumber = (first >> 16) & 0xFFF;

		const uint32 partIndex = _partIndexByNumber.size() ? _partIndexByNumber[partNumber] : 0;

		switch (type) {
		case kEventRest: {
			const uint32 duration = first & 0xFFFFFF;
			if (skipping || !duration)
				break;

			position = next;
			return (int32)duration;
		}
		case kEventNote:
		case kEventExtendedNote: {
			if (skipping || !partIndex)
				break;

			uint32 pitch;
			uint32 velocity;
			uint32 duration;
			if (type == kEventNote) {
				pitch = ((first >> 18) & 0x3F) + 32;
				velocity = (first >> 11) & 0x7F;
				duration = first & 0x7FF;
			} else {
				pitch = first & 0xFFFF;
				velocity = (last >> 22) & 0x7F;
				duration = last & kInfiniteDuration;
			}

			const uint32 durationField = duration;
			if (duration == kInfiniteDuration)
				duration = 0;

			const uint16 transpose = _parts[partIndex].transpose;
			if (transpose && pitch < 0x100)
				pitch <<= 8;

			pitch += transpose;

			// The part of the note that is in the window
			TimeValue windowTime = time;
			TimeValue endTime = (TimeValue)(duration + (uint32)time);
			if (windowStart > time)
				windowTime = windowStart;

			if (endTime > windowEnd)
				endTime = windowEnd;

			const TimeValue clippedLength = endTime - windowTime;
			if (clippedLength < 0)
				break;

			const uint32 channel = channelOf(partIndex);
			selectInstrument(partIndex, channel);
			_sink->playNote(channel, pitch, velocity);
			if (durationField != kInfiniteDuration)
				insertEvent(time + clippedLength, kQueuedNoteOff, (int32)partIndex, (int32)pitch);

			break;
		}
		case kEventControl:
		case kEventExtendedControl: {
			if (skipping || !partIndex)
				break;

			const uint32 controller = type == kEventControl ? (first >> 16) & 0xFF : last & 0xFFFF;
			_sink->setController(channelOf(partIndex), (int32)controller, (int32)(first & 0xFFFF));
			break;
		}
		case kEventKnob:
			if (!skipping && partIndex) {
				// The number of the knob is in the last word, as the kind of a general event is, and
				// the value is in the low halves of the two words
				const int32 knob = (int32)(((last >> 24) & 0x3F) << 8 | ((last >> 16) & 0xFF));
				const int32 value = (int32)(((first & 0xFFFF) << 16) | (last & 0xFFFF));
				insertEvent(time, kQueuedKnob, (int32)partIndex, knob, value);
			}

			break;
		case kEventMarker:
			if (first == kEndMarker) {
				position = next;
				return -1;
			}

			break;
		case kEventGeneral:
			switch (generalSubtype(event, words)) {
			case kGeneralPartChange:
				if (!skipping && partIndex && words >= 2) {
					const uint32 newPart = READ_BE_UINT32(event + 4);
					const uint32 newIndex = newPart < kPartNumbers && _partIndexByNumber.size() ? _partIndexByNumber[newPart] : 0;
					insertEvent(time, kQueuedPartChange, (int32)partIndex, (int32)newIndex);
				}

				break;
			case kGeneralKnob:
				// The words between the first and the last are pairs of a knob and its value
				if (!skipping && partIndex && words > 3) {
					uint32 pair = 1;
					do {
						const int32 knob = (int32)READ_BE_UINT32(event + 4 * pair);
						const int32 value = (int32)READ_BE_UINT32(event + 4 * (pair + 1));
						insertEvent(time, kQueuedKnob, (int32)partIndex, knob, value);
						pair += 2;
					} while (pair + 2 < words);
				}

				break;
			case kGeneralLoopStart:
				if (!skipping && _loopDepth < (int32)ARRAYSIZE(_loops) && words >= 2) {
					Loop &loop = _loops[_loopDepth++];
					loop.resume = next;
					loop.remaining = (int32)READ_LE_UINT32(event + 4);
				}

				break;
			case kGeneralLoopEnd:
				if (!skipping && _loopDepth) {
					Loop &loop = _loops[_loopDepth - 1];
					if (--loop.remaining <= 0)
						_loopDepth--;
					else
						next = loop.resume;
				}

				break;
			case kGeneralLoopCondition: {
				// The repeat counter picks a bit of the mask: the events up to the next invert or
				// clear are skipped when it is set
				const uint8 counter = _loopDepth ? (uint8)_loops[_loopDepth - 1].remaining : 0;
				skipping = words >= 2 && (READ_LE_UINT32(event + 4) & (1u << ((32 - counter) & 31))) != 0;
				break;
			}
			case kGeneralInvertSkip:
				skipping = !skipping;
				break;
			case kGeneralClearSkip:
				skipping = false;
				break;
			default:
				break;
			}

			break;
		default:
			break;
		}

		event = next;
	}

	position = event;
	return result;
}

uint32 tuneSize(const byte *tune, uint32 limit) {
	const byte *end = tune + limit;
	const byte *event = tune;
	while (event + 4 <= end) {
		const uint32 words = eventWords(event, end);
		if (!words)
			break;

		const bool last = READ_BE_UINT32(event) == kEndMarker;
		event += 4 * words;
		if (last)
			break;
	}

	return (uint32)(event - tune);
}

} // End of namespace QuickTimeModern
