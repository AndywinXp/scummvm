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

#include "video/quicktime/modern/soft_synth_stream.h"

#include "common/mutex.h"
#include "common/noncopyable.h"
#include "common/system.h"
#include "common/util.h"

namespace QuickTimeModern {

namespace {

const uint kLatencyMilliseconds = 40;

class ScopedLock : public Common::NonCopyable {
public:
	explicit ScopedLock(Common::Mutex *mutex) : _mutex(mutex) {
		if (_mutex)
			_mutex->lock();
	}

	~ScopedLock() {
		if (_mutex)
			_mutex->unlock();
	}

private:
	Common::Mutex *_mutex;
};

} // End of anonymous namespace

SynthCommandRing::SynthCommandRing(uint capacity) : _head(0), _count(0) {
	_items.resize(capacity ? capacity : 1);
}

bool SynthCommandRing::push(const SynthCommand &command) {
	if (_count == _items.size())
		return false;

	_items[(_head + _count) % _items.size()] = command;
	_count++;
	return true;
}

void SynthCommandRing::pop() {
	if (_count == 0)
		return;

	_head = (_head + 1) % _items.size();
	_count--;
}

SoftSynthStream::SoftSynthStream(SynthRenderer *renderer) : _renderer(renderer), _rate(renderer->rate()), _sliceFrames(renderer->sliceFrames()),
		_lock(g_system ? new Common::Mutex() : nullptr), _ring(renderer->commandLimit()), _sliceUsed(0), _position(0), _lastDue(0),
		_latency(renderer->rate() * kLatencyMilliseconds / 1000), _dropped(0) {
	if (_sliceFrames == 0)
		_sliceFrames = 1;

	_slice.resize(_sliceFrames * 2);
	_sliceUsed = _sliceFrames;
}

SoftSynthStream::~SoftSynthStream() {
	delete _lock;
}

void SoftSynthStream::renderSlice() {
	ScopedLock lock(_lock);

	// What is due at the start of the slice takes effect before the slice is made
	while (!_ring.empty() && _ring.front().dueFrame <= _position) {
		_renderer->command(_ring.front());
		_ring.pop();
	}

	_renderer->render(_slice.data(), _sliceFrames);
	_position += _sliceFrames;
	_sliceUsed = 0;
}

int SoftSynthStream::readBuffer(int16 *buffer, const int numSamples) {
	const uint wanted = numSamples > 0 ? (uint)numSamples / 2 : 0;
	uint done = 0;
	while (done < wanted) {
		if (_sliceUsed == _sliceFrames)
			renderSlice();

		const uint frames = MIN(wanted - done, _sliceFrames - _sliceUsed);
		memcpy(buffer + done * 2, _slice.data() + _sliceUsed * 2, frames * 2 * sizeof(int16));
		_sliceUsed += frames;
		done += frames;
	}

	return (int)(done * 2);
}

bool SoftSynthStream::post(SynthCommand command) {
	ScopedLock lock(_lock);

	command.dueFrame = MAX(_position + _latency, _lastDue);
	if (!_ring.push(command)) {
		_dropped++;
		return false;
	}

	_lastDue = command.dueFrame;
	return true;
}

uint64 SoftSynthStream::position() const {
	ScopedLock lock(_lock);
	return _position;
}

void SoftSynthStream::setLatency(uint frames) {
	ScopedLock lock(_lock);
	_latency = frames;
}

uint SoftSynthStream::latency() const {
	ScopedLock lock(_lock);
	return _latency;
}

uint SoftSynthStream::droppedCommands() const {
	ScopedLock lock(_lock);
	return _dropped;
}

} // End of namespace QuickTimeModern
