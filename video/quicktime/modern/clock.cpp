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

#include "video/quicktime/modern/clock.h"

#include "common/noncopyable.h"
#include "common/system.h"
#include "common/util.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The two clocks have a lock where a system exists to make one. A test of the pure parts runs
// without one.
Common::Mutex *makeLock() {
	return g_system ? new Common::Mutex() : nullptr;
}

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

SystemClockComponent::SystemClockComponent(Clock &host) : _host(host), _lock(makeLock()), _total(0), _firstMillis(0), _started(false), _held(false),
		_heldMillis(0) {
}

SystemClockComponent::~SystemClockComponent() {
	delete _lock;
}

// The host counts milliseconds in 32 bits and wraps every 49 days: each reading is placed within
// half a wrap of the last one that moved forward. A held reading is the host time of the start of a
// task, a little behind the live ones.
int64 SystemClockComponent::reading(uint32 millis) {
	if (!_started) {
		_started = true;
		_firstMillis = millis;
		_total = millis;
		return 0;
	}

	const int32 step = (int32)(millis - (uint32)_total);
	const int64 total = _total + step;
	if (step > 0)
		_total = total;

	return (total - _firstMillis) * 1000;
}

int64 SystemClockComponent::microseconds() {
	ScopedLock lock(_lock);
	return reading(_held ? _heldMillis : _host.millis());
}

int64 SystemClockComponent::liveMicroseconds() {
	ScopedLock lock(_lock);
	return reading(_host.millis());
}

void SystemClockComponent::hold(uint32 millis) {
	ScopedLock lock(_lock);
	_held = true;
	_heldMillis = millis;
}

void SystemClockComponent::release() {
	ScopedLock lock(_lock);
	_held = false;
}

ComponentResult SystemClockComponent::getTime(ComponentInstance *instance, ClockTime &time) {
	time.value = microseconds();
	time.scale = kClockTimeScale;
	return kNoErr;
}

// The reading is the host time since the last anchor added to the time of the clock at that anchor.
// A correction moves the anchor: the clock gains or loses the microseconds that the sound output
// ran ahead or behind the host clock.

SoundClockComponent::SoundClockComponent(SystemClockComponent &system) : _system(system), _lock(makeLock()), _anchorHost(0), _anchorClock(0),
		_lastReturned(0), _correctionHost(0), _requested(0), _applied(0), _write(0), _oldest(0), _resetPending(true), _firstPending(true), _quantum(0),
		_cachedRate(0), _cachedFrames(0), _cachedDuration(0) {
}

SoundClockComponent::~SoundClockComponent() {
	delete _lock;
}

ComponentResult SoundClockComponent::getTime(ComponentInstance *instance, ClockTime &time) {
	const int64 host = _system.microseconds();
	ScopedLock lock(_lock);

	int64 clock = host < _anchorHost ? _anchorClock : _anchorClock + (host - _anchorHost);
	if (_lastReturned != 0 && _lastReturned >= clock)
		clock = _lastReturned + 1;

	_lastReturned = clock;
	time.value = clock;
	time.scale = kClockTimeScale;
	return kNoErr;
}

void SoundClockComponent::reset() {
	ScopedLock lock(_lock);
	_resetPending = true;
	_quantum = 0;
}

// The sound that a report covers, in microseconds, rounded to the nearest. The last answer is kept:
// a mixer asks for the same quantity at the same rate again and again.
uint32 SoundClockComponent::progressDuration(uint32 frames, Fixed rate) {
	if (_cachedFrames == frames && _cachedRate == rate)
		return _cachedDuration;

	uint64 scaled;
	uint32 divisor;
	if (((uint32)rate & 0xFFFF) == 0) {
		scaled = (uint64)frames * 1000000u + (((uint32)rate + 0x10000u) >> 17);
		divisor = (uint32)rate >> 16;
	} else {
		scaled = (uint64)frames * 65536000000ull + (((uint32)rate + 1u) >> 1);
		divisor = (uint32)rate;
	}

	const uint32 duration = divisor ? (uint32)(scaled / divisor) : 0;
	_cachedFrames = frames;
	_cachedRate = rate;
	_cachedDuration = duration;
	return duration;
}

// Move the anchor to `host` and add the correction to the time of the clock there
void SoundClockComponent::applyCorrection(int64 host, int32 correction) {
	const uint32 magnitude = correction < 0 ? (uint32)0 - (uint32)correction : (uint32)correction;
	const int64 elapsed = host - _anchorHost;
	_anchorHost = host;
	_anchorClock += elapsed;
	if (correction >= 0)
		_anchorClock += magnitude;
	else
		_anchorClock -= magnitude;
}

// The first report after a reset: the ring starts again, and what was still to be corrected is
// corrected now
void SoundClockComponent::startHistory(int64 host) {
	for (uint i = 0; i < kProgressCount; i++)
		_ring[i] = Progress();

	_write = 0;
	_oldest = 0;
	_ring[0].hostTime = host;

	_anchorClock += host - _anchorHost;
	_anchorHost = host;

	const int32 correction = (int32)((uint32)_requested - (uint32)_applied);
	if (correction) {
		applyCorrection(host, correction);
		_applied = 0;
		_requested = 0;
	}
}

// The requested correction is spread over the quantum that follows its request: the anchor moves by
// the share of it that the time since then has earned, so that the clock does not jump
void SoundClockComponent::convergeCorrection(int64 host) {
	if (_requested == _applied)
		return;

	const int64 elapsed = host - _correctionHost;
	int32 target;
	if (_quantum != 0 && (int32)((uint32)elapsed - _quantum) < 0) {
		const uint32 magnitude = _requested < 0 ? (uint32)0 - (uint32)_requested : (uint32)_requested;
		target = (int32)(((uint64)magnitude * (uint64)elapsed) / _quantum);
		if (_requested < 0)
			target = (int32)((uint32)0 - (uint32)target);
	} else {
		target = _requested;
	}

	const int32 difference = (int32)((uint32)target - (uint32)_applied);
	if (difference == 0 || (_requested < 0) != (difference < 0))
		return;

	applyCorrection(host, difference);
	_applied = (int32)((uint32)_applied + (uint32)difference);
}

// An entry of the ring is complete: the error of the ring (the sound it covers minus the host time
// it took, averaged over its fifty entries) is added to the correction that was asked for and not
// made yet
void SoundClockComponent::advanceRing(int64 host) {
	if (_firstPending) {
		_ring[_write].elapsedHost = _ring[_write].duration;
		_firstPending = false;
	}

	const uint count = _write < _oldest ? _write + kProgressCount - _oldest + 1 : _write - _oldest + 1;
	const uint first = _oldest;
	_write = (_write + 1) % kProgressCount;

	int32 error = 0;
	for (uint i = 0; i < count; i++) {
		const Progress &entry = _ring[(first + i) % kProgressCount];
		error = (int32)(entry.duration + (uint32)error - entry.elapsedHost);
	}

	_correctionHost = host;
	_requested = (error + 25) / 50 + _requested - _applied;
	_applied = 0;
}

void SoundClockComponent::recordOutputProgress(uint32 frames, Fixed rate) {
	const int64 host = _system.liveMicroseconds();
	ScopedLock lock(_lock);

	const uint32 duration = progressDuration(frames, rate);
	if (frames != 0 && duration == 0)
		return;

	if (frames != 0 && _quantum == 0)
		_quantum = 1000000 - 1000000 % duration;

	if (_resetPending) {
		startHistory(host);
		_resetPending = false;
	} else {
		convergeCorrection(host);
	}

	Progress *entry = &_ring[_write];
	const uint32 total = duration + entry->duration;
	if (_quantum < total) {
		entry->elapsedHost = (uint32)(host - entry->hostTime);
		advanceRing(host);
		entry = &_ring[_write];
		entry->hostTime = host;
		entry->duration = duration;
		if (_write == _oldest)
			_oldest = (_oldest + 1) % kProgressCount;

		return;
	}

	entry->duration = total;
}

bool SoundClockComponent::canDo(int16 selector) const {
	return selector == kSoundClockRecordOutputProgress || selector == kSoundClockReset || ClockComponent::canDo(selector);
}

ComponentResult SoundClockComponent::dispatch(ComponentInstance *instance, int16 selector, void *params) {
	switch (selector) {
	case kSoundClockRecordOutputProgress: {
		const SoundClockProgress *progress = static_cast<const SoundClockProgress *>(params);
		recordOutputProgress(progress->frames, progress->rate);
		return kNoErr;
	}
	case kSoundClockReset:
		reset();
		return kNoErr;
	default:
		return ClockComponent::dispatch(instance, selector, params);
	}
}

RuntimeClocks registerClocks(QuickTime::ComponentManager &manager, Clock &host) {
	RuntimeClocks clocks;
	clocks.systemClock = new SystemClockComponent(host);
	ComponentInfo info;
	info.name = "MicroClock";
	manager.registerComponent(ComponentDescription(kClockComponentType, kClockMicroseconds, MKTAG('a', 'p', 'p', 'l'), kClockRateIsLinear, kClockRateIsLinear),
		info, clocks.systemClock, kRegisterOwned);

	clocks.soundClock = new SoundClockComponent(*clocks.systemClock);
	info.name = "Sound Clock";
	manager.registerComponent(
		ComponentDescription(kClockComponentType, kClockSound, MKTAG('a', 'p', 'p', 'l'), kClockRateIsLinear | kClockCanHandleIntermittentSound, 0), info,
		clocks.soundClock, kRegisterOwned);
	return clocks;
}

ClockSource::ClockSource(QuickTime::ComponentManager &manager, ComponentInstance *instance) : _manager(manager), _instance(instance) {
}

ClockSource::~ClockSource() {
	if (_instance)
		_manager.close(_instance);
}

ClockSource *ClockSource::openDefault(QuickTime::ComponentManager &manager) {
	// The rate linear clock that the original asks for first, the 60th of a second clock when there
	// is none
	ComponentDescription wanted(kClockComponentType, kClockMicroseconds, MKTAG('a', 'p', 'p', 'l'), kClockRateIsLinear, kClockRateIsLinear);
	ComponentID id = manager.findNext(0, wanted);

	if (!id) {
		wanted.subType = kClockTick;
		id = manager.findNext(0, wanted);
	}

	ComponentInstance *instance = id ? manager.open(id) : nullptr;
	return instance ? new ClockSource(manager, instance) : nullptr;
}

bool ClockSource::read(ClockTime &time) const {
	return _manager.call(_instance, kClockGetTime, &time) == kNoErr;
}

Fixed ClockSource::rate() const {
	Fixed rate = 0x10000;
	_manager.call(_instance, kClockGetRate, &rate);
	return rate;
}

void ClockSource::attach(void *timeBase) const {
	_manager.call(_instance, kClockSetTimeBase, timeBase);
}

} // End of namespace QuickTimeModern
