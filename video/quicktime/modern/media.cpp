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

#include "video/quicktime/modern/media.h"

#include "common/textconsole.h"
#include "common/util.h"

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/sound.h"
#include "video/quicktime/modern/video.h"

namespace QuickTimeModern {

using namespace QuickTime;

GenericMediaHandler::GenericMediaHandler() : _host(nullptr), _active(false), _rate(0), _hints(0), _capabilities(0), _activeStart(-1), _activeEnd(0),
		_shownSample(-1), _lastTaskTime(-1), _nextInterestingTime(-1), _needsUpdate(true), _endOfMediaNotified(false) {
}

ComponentResult GenericMediaHandler::initialize(MediaHost &host, const MediaInit &init) {
	_host = &host;
	_rate = init.effectiveRate;
	return kNoErr;
}

ComponentResult GenericMediaHandler::setActive(bool active) {
	_active = active;
	return kNoErr;
}

ComponentResult GenericMediaHandler::setRate(Fixed rate) {
	_rate = rate;
	return kNoErr;
}

void GenericMediaHandler::timeJumped() {
	invalidate();
}

void GenericMediaHandler::setActiveSegment(TimeValue start, TimeValue end) {
	_activeStart = start;
	_activeEnd = end;
}

void GenericMediaHandler::setPlayHints(uint32 hints, uint32 mask) {
	_hints = (_hints & ~mask) | (hints & mask);
}

void GenericMediaHandler::displayStateChanged(bool matrix, bool clip) {
	invalidate();
}

void GenericMediaHandler::graphicsModeChanged() {
	invalidate();
}

void GenericMediaHandler::trackEdited() {
	invalidate();
}

ComponentResult GenericMediaHandler::task(uint32 flags, TimeValue movieTime, uint32 &result) {
	// The cache of the sample on show, the end of media and the next interesting time are not written yet
	result = 0;
	return kNoErr;
}

ComponentResult GenericMediaHandler::forceUpdate(TimeValue mediaTime, TimeValue movieTime) {
	return kNoErr;
}

TimeValue GenericMediaHandler::nextInterestingTime(uint32 flags, TimeValue mediaTime, Fixed rate, TimeValue *duration) const {
	return -1;
}

int32 GenericMediaHandler::sampleAt(TimeValue mediaTime) const {
	uint32 sample = 0;
	if (!_host || !_host->samples().sampleAtTime(mediaTime, sample))
		return -1;

	return (int32)sample;
}

void GenericMediaHandler::setCapabilities(uint32 flags, uint32 mask) {
	_capabilities = (_capabilities & ~mask) | (flags & mask);
}

void GenericMediaHandler::invalidate() {
	_shownSample = -1;
	_lastTaskTime = -1;
	_nextInterestingTime = -1;
	_needsUpdate = true;
	_endOfMediaNotified = false;
}

ComponentResult MediaHandlerComponent::open(ComponentInstance *instance) {
	MediaHandler *handler = createHandler();
	if (!handler)
		return kCantOpenHandler;

	setStorage(instance, handler);
	return kNoErr;
}

void MediaHandlerComponent::close(ComponentInstance *instance) {
	delete handlerOf(instance);
	setStorage(instance, nullptr);
}

bool MediaHandlerComponent::canDo(int16 selector) const {
	return false;
}

ComponentResult MediaHandlerComponent::dispatch(ComponentInstance *instance, int16 selector, void *params) {
	// The raw selectors of MediaHandlers.h are not decoded yet: the typed protocol is the way in
	return kBadComponentSelector;
}

MediaHandler *MediaHandlerComponent::handlerOf(ComponentInstance *instance) {
	return static_cast<MediaHandler *>(storage(instance));
}

ComponentDescription describeMediaHandler(OSType mediaType) {
	return ComponentDescription(kMediaHandlerComponentType, mediaType, MKTAG('a', 'p', 'p', 'l'));
}

namespace {

// The handlers of 3.0 and, row by row, what a later phase adds: a row without a factory is a slot
const MediaHandlerRegistration kBuiltinHandlers[] = {
	{MKTAG('v', 'i', 'd', 'e'), "QT3 Video Media", createVideoHandlerComponent, 0},
	{MKTAG('s', 'o', 'u', 'n'), "QT3 Sound Media", createSoundHandlerComponent, 0},
	{MKTAG('t', 'e', 'x', 't'), "QT3 Text Media", nullptr, 0},
	{MKTAG('s', 'p', 'r', 't'), "QT3 Sprite Media", nullptr, 0},
	{MKTAG('t', 'w', 'e', 'n'), "QT3 Tween Media", nullptr, 0},
	{MKTAG('t', 'm', 'c', 'd'), "QT3 Timecode Media", nullptr, 0},
	{MKTAG('m', 'u', 's', 'i'), "QT3 Music Media", nullptr, 0},
	{MKTAG('M', 'P', 'E', 'G'), "QT5 MPEG Media", nullptr, kCapMpegMedia}
};

} // End of anonymous namespace

const MediaHandlerRegistration *builtinMediaHandlers(uint &count) {
	count = ARRAYSIZE(kBuiltinHandlers);
	return kBuiltinHandlers;
}

uint registerMediaHandlers(QuickTime::ComponentManager &manager, const MediaServices &services) {
	uint registered = 0;
	uint count = 0;
	const MediaHandlerRegistration *rows = builtinMediaHandlers(count);

	for (uint i = 0; i < count; i++) {
		if (!rows[i].create || (rows[i].capability && !services.capabilities->has((Capability)rows[i].capability)))
			continue;

		MediaHandlerComponent *component = rows[i].create(services);
		ComponentInfo info;
		info.name = rows[i].name;
		if (manager.registerComponent(describeMediaHandler(rows[i].mediaType), info, component, kRegisterOwned))
			registered++;
		else
			delete component;
	}

	return registered;
}

} // End of namespace QuickTimeModern
