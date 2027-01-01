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

#include "video/quicktime/modern/sound.h"

#include "common/textconsole.h"

#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

class SoundHandlerComponent : public MediaHandlerComponent {
public:
	explicit SoundHandlerComponent(SoundClockComponent *soundClock) : _clock(soundClock) {}

	MediaHandler *createHandler() override {
		return new SoundMediaHandler(_clock);
	}

private:
	SoundClockComponent *_clock;
};

} // End of anonymous namespace

SoundOutput::SoundOutput(SoundClockComponent *soundClock) : _clock(soundClock), _rate(22050), _channels(2), _volume(0x100), _balance(0), _framesOut(0) {
}

SoundOutput::~SoundOutput() {
}

void SoundOutput::queue(const SoundPiece &piece) {
	_pieces.push_back(piece);
}

void SoundOutput::flush() {
	_pieces.clear();
	_framesOut = 0;
}

uint SoundOutput::queuedFrames() const {
	uint frames = 0;
	for (uint i = 0; i < _pieces.size(); i++)
		frames += _pieces[i].frames();

	return frames;
}

void SoundOutput::setVolume(int16 volume, int16 balance) {
	_volume = volume;
	_balance = balance;
}

int SoundOutput::readBuffer(int16 *buffer, const int numSamples) {
	// The pieces are not played yet: the stream answers that nothing is there
	return 0;
}

MovieAudio::MovieAudio() {
}

MovieAudio::~MovieAudio() {
}

void MovieAudio::addSource(SoundOutput *source) {
	_sources.push_back(source);
}

void MovieAudio::removeSource(SoundOutput *source) {
	for (uint i = 0; i < _sources.size(); i++) {
		if (_sources[i] == source) {
			_sources.remove_at(i);
			return;
		}
	}
}

int MovieAudio::readBuffer(int16 *buffer, const int numSamples) {
	return 0;
}

int MovieAudio::getRate() const {
	return _sources.empty() ? 22050 : _sources[0]->getRate();
}

SoundMediaHandler::SoundMediaHandler(SoundClockComponent *soundClock) : _clock(soundClock), _output(new SoundOutput(soundClock)), _queuedUntil(0),
		_volume(0x100), _balance(0) {
}

SoundMediaHandler::~SoundMediaHandler() {
}

ComponentResult SoundMediaHandler::initialize(MediaHost &host, const MediaInit &init) {
	return GenericMediaHandler::initialize(host, init);
}

ComponentResult SoundMediaHandler::setActive(bool active) {
	if (!active)
		_output->flush();

	return GenericMediaHandler::setActive(active);
}

ComponentResult SoundMediaHandler::setRate(Fixed rate) {
	_output->flush();
	_queuedUntil = 0;
	return GenericMediaHandler::setRate(rate);
}

ComponentResult SoundMediaHandler::preroll(TimeValue movieTime, Fixed rate) {
	return kNoErr;
}

void SoundMediaHandler::timeJumped() {
	_output->flush();
	_queuedUntil = 0;
	GenericMediaHandler::timeJumped();
}

void SoundMediaHandler::setVolume(int16 volume) {
	_volume = volume;
	_output->setVolume(_volume, _balance);
}

void SoundMediaHandler::setBalance(int16 balance) {
	_balance = balance;
	_output->setVolume(_volume, _balance);
}

void SoundMediaHandler::trackEdited() {
	_output->flush();
	_queuedUntil = 0;
	GenericMediaHandler::trackEdited();
}

ComponentResult SoundMediaHandler::idle(TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) {
	warning("QuickTimeModern: the sound handler does not prepare sound yet");
	result = 0;
	return kNoErr;
}

ComponentID SoundMediaHandler::offeredClock() const {
	if (!_clock || !isInitialized())
		return 0;

	return host().components().findNext(0, ComponentDescription(kClockComponentType, kClockSound, 0));
}

MediaHandlerComponent *createSoundHandlerComponent(const MediaServices &services) {
	return new SoundHandlerComponent(services.soundClock);
}

} // End of namespace QuickTimeModern
