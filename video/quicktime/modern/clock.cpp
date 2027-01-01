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

#include "common/util.h"

namespace QuickTimeModern {

using namespace QuickTime;

SystemClockComponent::SystemClockComponent(Clock &host) : _host(host), _lastMillis(0), _wraps(0), _firstMillis(0), _started(false), _held(false),
		_heldMillis(0) {
}

int64 SystemClockComponent::microseconds() {
	const uint32 millis = _held ? _heldMillis : _host.millis();

	if (!_started) {
		_started = true;
		_firstMillis = millis;
	} else if (millis < _lastMillis && !_held) {
		_wraps++;
	}

	if (!_held)
		_lastMillis = millis;

	const int64 total = ((int64)_wraps << 32) + millis - _firstMillis;
	return total * 1000;
}

void SystemClockComponent::hold(uint32 millis) {
	_held = true;
	_heldMillis = millis;
}

void SystemClockComponent::release() {
	_held = false;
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

ComponentResult SystemClockComponent::getTime(ComponentInstance *instance, ClockTime &time) {
	time.value = microseconds();
	time.scale = kClockTimeScale;
	return kNoErr;
}

SoundClockComponent::SoundClockComponent(SystemClockComponent &system) : _system(system), _anchorHost(0), _anchorClock(0), _lastReturned(0) {
}

void SoundClockComponent::recordOutputProgress(uint32 frames, Fixed rate) {
}

void SoundClockComponent::reset() {
	_anchorHost = _system.microseconds();
	_anchorClock = 0;
	_lastReturned = 0;
}

ComponentResult SoundClockComponent::getTime(ComponentInstance *instance, ClockTime &time) {
	// No correction yet: the sound clock is the system clock until the output reports progress
	time.value = _system.microseconds();
	time.scale = kClockTimeScale;
	return kNoErr;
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

ClockSource::ClockSource(QuickTime::ComponentManager &manager, ComponentInstance *instance) : _manager(manager), _instance(instance) {
}

ClockSource::~ClockSource() {
	if (_instance)
		_manager.close(_instance);
}

ClockSource *ClockSource::openDefault(QuickTime::ComponentManager &manager) {
	// The rate linear clock that the original asks for first, the 60th of a second clock when there is none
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

} // End of namespace QuickTimeModern
