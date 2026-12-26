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

#include "audio/decoders/mp3.h"
#include "common/memstream.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "zerocomico/sound/sound_driver.h"

namespace ZeroComico {

SoundSample::SoundSample()
	: _data(nullptr), _frames(0), _channels(1), _rate(SoundDriver::kMixRate), _loopMode(kSoundLoopOff),
	  _loopStart(0), _loopLength(0), _defaultFrequency(SoundDriver::kMixRate), _defaultVolume(255),
	  _defaultPan(128), _defaultPriority(255), _isStream(false), _mpegBytes(0), _streamPlaying(false),
	  _streamHandle(-1), _streamChannel(-1) {
}

SoundSample::~SoundSample() {
	delete[] _data;
	_data = nullptr;
}

SoundChannel::SoundChannel()
	: _sample(nullptr), _index(0), _handle(0), _generation(1), _bus(kSoundBusSfx), _requestedVolume(255),
	  _volume(255), _requestedFrequency(SoundDriver::kMixRate), _frequency(SoundDriver::kMixRate),
	  _requestedPan(128), _pan(128), _priority(0), _reservedByStream(false), _position(0), _fraction(0),
	  _stepInteger(1), _stepFraction(0), _gainLeft(0), _gainRight(0), _rampTargetLeft(0),
	  _rampTargetRight(0), _mixedLeft(0), _mixedRight(0), _rampStepLeft(0.0f), _rampStepRight(0.0f),
	  _rampRemaining(0) {
}

SoundBus::SoundBus(SoundDriver *driver, int bus)
	: _driver(driver), _bus(bus) {
}

int SoundBus::readBuffer(int16 *buffer, const int numSamples) {
	int frames = numSamples / 2;

	_driver->mixBus(_bus, buffer, frames);

	return frames * 2;
}

bool SoundBus::isStereo() const {
	return true;
}

int SoundBus::getRate() const {
	return _driver->_mixRate;
}

bool SoundBus::endOfData() const {
	return false;
}

SoundDriver::SoundDriver()
	: _mixer(nullptr), _initialized(false), _channels(nullptr), _channelCount(0), _cursor(0),
	  _masterVolume(255), _mixRate(kMixRate), _rampFrames(kRampFrames), _mixerKind(kSoundMixerFloat) {
	for (int i = 0; i < kSoundBusCount; i++) {
		_buses[i] = nullptr;
	}

	for (int i = 0; i < 2 * kMixBlockFrames; i++) {
		_mixBuffer[i] = 0.0f;
		_mixBufferInteger[i] = 0;
	}
}

SoundDriver::~SoundDriver() {
	close();
}

bool SoundDriver::init(Audio::Mixer *mixer, int maxChannels, int quality) {
#ifdef USE_MAD
	close();

	if (mixer == nullptr || maxChannels < 1) {
		warning("SoundDriver::init(): invalid parameters");
		return false;
	}

	{
		Common::StackLock lock(_mutex);

		if (quality == 0) {
			_mixRate = kMixRate;
			_mixerKind = kSoundMixerFloat;
		} else if (quality == 1) {
			_mixRate = kMixRate / 2;
			_mixerKind = kSoundMixerInterpolated;
		} else if (quality == 2) {
			_mixRate = kMixRate / 2;
			_mixerKind = kSoundMixerNearest;
		} else {
			_mixRate = kMixRate;
			_mixerKind = kSoundMixerInterpolated;
		}

		_rampFrames = (_mixRate << 7) / 44100;

		_channels = new SoundChannel[maxChannels];
		_channelCount = maxChannels;

		for (int i = 0; i < maxChannels; i++) {
			_channels[i]._index = i;
		}

		_cursor = 0;
		_masterVolume = 255;
		_mixer = mixer;
		_initialized = true;

		for (int i = 0; i < kSoundBusCount; i++) {
			_buses[i] = new SoundBus(this, i);
		}
	}

	_mixer->playStream(Audio::Mixer::kMusicSoundType, &_busHandles[kSoundBusMusic], _buses[kSoundBusMusic], -1,
	                   Audio::Mixer::kMaxChannelVolume, 0, DisposeAfterUse::NO, true);
	_mixer->playStream(Audio::Mixer::kSpeechSoundType, &_busHandles[kSoundBusSpeech], _buses[kSoundBusSpeech], -1,
	                   Audio::Mixer::kMaxChannelVolume, 0, DisposeAfterUse::NO, true);
	_mixer->playStream(Audio::Mixer::kSFXSoundType, &_busHandles[kSoundBusSfx], _buses[kSoundBusSfx], -1,
	                   Audio::Mixer::kMaxChannelVolume, 0, DisposeAfterUse::NO, true);

	return true;
#else
	warning("SoundDriver::init(): no MP3 decoder available, the game stays silent");

	return false;
#endif
}

void SoundDriver::close() {
	if (_mixer != nullptr) {
		for (int i = 0; i < kSoundBusCount; i++) {
			_mixer->stopHandle(_busHandles[i]);
		}
	}

	Common::StackLock lock(_mutex);

	_initialized = false;

	for (int i = 0; i < _channelCount; i++) {
		stopChannel(&_channels[i]);
	}

	for (uint i = 0; i < _samples.size(); i++) {
		delete _samples[i];
	}

	_samples.clear();

	for (int i = 0; i < kSoundBusCount; i++) {
		delete _buses[i];
		_buses[i] = nullptr;
	}

	delete[] _channels;
	_channels = nullptr;
	_channelCount = 0;
	_mixer = nullptr;
}

bool SoundDriver::isInitialized() const {
	return _initialized;
}

SoundSample *SoundDriver::decodeMpeg(Common::SeekableReadStream *file) {
#ifdef USE_MAD
	if (file == nullptr) {
		warning("SoundDriver::decodeMpeg(): no file");

		return nullptr;
	}

	uint32 mpegBytes = (uint32)file->size();
	byte *padded = (byte *)calloc(mpegBytes + kMpegGuardBytes, 1);
	uint32 bytesRead = padded ? file->read(padded, mpegBytes) : 0;

	delete file;

	if (bytesRead != mpegBytes) {
		warning("SoundDriver::decodeMpeg(): cannot read the MPEG file");
		free(padded);

		return nullptr;
	}

	// libmad needs zero bytes after the last frame to decode it; without them the last frame is lost.
	Common::MemoryReadStream *paddedStream = new Common::MemoryReadStream(padded, mpegBytes + kMpegGuardBytes, DisposeAfterUse::YES);
	Audio::SeekableAudioStream *decoder = Audio::makeMP3Stream(paddedStream, DisposeAfterUse::YES);
	if (decoder == nullptr) {
		warning("SoundDriver::decodeMpeg(): not a valid MPEG file");

		return nullptr;
	}

	int channels = decoder->isStereo() ? 2 : 1;
	int rate = decoder->getRate();
	int estimate = decoder->getLength().totalNumberOfFrames();
	if (estimate < 0) {
		estimate = 0;
	}

	uint32 capacity = (uint32)estimate * channels + 2 * kDecodeChunk;
	int16 *data = new int16[capacity];
	uint32 used = 0;

	for (;;) {
		if (capacity - used < (uint32)kDecodeChunk) {
			uint32 newCapacity = capacity * 2;
			int16 *grown = new int16[newCapacity];

			memcpy(grown, data, used * sizeof(int16));
			delete[] data;
			data = grown;
			capacity = newCapacity;
		}

		int got = decoder->readBuffer(data + used, kDecodeChunk);
		if (got <= 0) {
			break;
		}

		used += got;
	}

	delete decoder;

	uint32 frames = used / channels;
	if (frames == 0) {
		warning("SoundDriver::decodeMpeg(): the MPEG file has no frames");
		delete[] data;

		return nullptr;
	}

	SoundSample *sample = new SoundSample();

	sample->_data = data;
	sample->_frames = frames;
	sample->_channels = channels;
	sample->_rate = rate;
	sample->_loopStart = 0;
	sample->_loopLength = frames;
	sample->_defaultFrequency = rate;
	sample->_defaultVolume = 255;
	sample->_defaultPan = 128;
	sample->_defaultPriority = 255;
	sample->_mpegBytes = mpegBytes;

	return sample;
#else
	warning("SoundDriver::decodeMpeg(): no MP3 decoder available");
	delete file;

	return nullptr;
#endif
}

SoundSample *SoundDriver::loadSample(Common::SeekableReadStream *file) {
	SoundSample *sample = decodeMpeg(file);
	if (sample == nullptr) {
		return nullptr;
	}

	sample->_loopMode = kSoundLoopOff;

	Common::StackLock lock(_mutex);

	_samples.push_back(sample);

	return sample;
}

SoundSample *SoundDriver::openMusicStream(Common::SeekableReadStream *file, bool loop) {
	SoundSample *stream = decodeMpeg(file);
	if (stream == nullptr) {
		return nullptr;
	}

	stream->_isStream = true;
	stream->_loopMode = loop ? kSoundLoopNormal : kSoundLoopOff;
	stream->_defaultPan = stream->_channels == 2 ? -1 : 128;

	Common::StackLock lock(_mutex);

	_samples.push_back(stream);

	return stream;
}

void SoundDriver::freeSampleInternal(SoundSample *sample) {
	if (sample == nullptr) {
		return;
	}

	int found = -1;

	for (uint i = 0; i < _samples.size(); i++) {
		if (_samples[i] == sample) {
			found = (int)i;
			break;
		}
	}

	if (found < 0) {
		warning("SoundDriver::freeSample(): unknown sample");

		return;
	}

	if (sample->_isStream) {
		stopStreamInternal(sample);
	}

	for (int i = 0; i < _channelCount; i++) {
		if (_channels[i]._sample == sample) {
			stopChannel(&_channels[i]);
		}
	}

	_samples.remove_at(found);
	delete sample;
}

void SoundDriver::freeSample(SoundSample *sample) {
	Common::StackLock lock(_mutex);

	freeSampleInternal(sample);
}

void SoundDriver::closeStream(SoundSample *stream) {
	Common::StackLock lock(_mutex);

	if (stream == nullptr) {
		warning("SoundDriver::closeStream(): no stream");

		return;
	}

	freeSampleInternal(stream);
}

uint32 SoundDriver::getSampleLength(const SoundSample *sample) const {
	if (sample == nullptr) {
		warning("SoundDriver::getSampleLength(): no sample");

		return 0;
	}

	return sample->_frames;
}

uint32 SoundDriver::getStreamLength(const SoundSample *stream) const {
	if (stream == nullptr) {
		warning("SoundDriver::getStreamLength(): no stream");

		return 0;
	}

	return stream->_mpegBytes;
}

bool SoundDriver::getSampleDefaults(const SoundSample *sample, int *frequency, int *volume, int *pan, int *priority) const {
	if (sample == nullptr) {
		warning("SoundDriver::getSampleDefaults(): no sample");

		return false;
	}

	if (frequency != nullptr) {
		*frequency = sample->_defaultFrequency;
	}

	if (volume != nullptr) {
		*volume = sample->_defaultVolume;
	}

	if (pan != nullptr) {
		*pan = sample->_defaultPan;
	}

	if (priority != nullptr) {
		*priority = sample->_defaultPriority;
	}

	return true;
}

bool SoundDriver::setSampleLoopMode(SoundSample *sample, int mode) {
	if (sample == nullptr) {
		warning("SoundDriver::setSampleLoopMode(): no sample");

		return false;
	}

	if (mode == kSoundLoopBidirectional) {
		warning("SoundDriver::setSampleLoopMode(): bidirectional loops are not supported");

		return false;
	}

	if (mode != kSoundLoopOff && mode != kSoundLoopNormal) {
		return false;
	}

	Common::StackLock lock(_mutex);

	sample->_loopMode = mode;

	return true;
}

SoundChannel *SoundDriver::resolveHandle(int handle) const {
	if (_channels == nullptr) {
		return nullptr;
	}

	int index = handle & 0xFFF;
	if (index >= _channelCount) {
		return nullptr;
	}

	SoundChannel *channel = &_channels[index];
	if ((handle & 0x7FFFF000) != 0 && handle != channel->_handle) {
		return nullptr;
	}

	return channel;
}

SoundChannel *SoundDriver::allocateChannel(int priority) {
	if (!_initialized || _channels == nullptr) {
		return nullptr;
	}

	if (priority < 0) {
		priority = 0;
	}

	if (priority > 255) {
		priority = 255;
	}

	int first = 0;
	int last = _channelCount - 1;
	int cursor = _cursor;
	int chosen = -1;
	int bestPriority = 256;

	for (int scanned = first; scanned <= last; scanned++) {
		SoundChannel *candidate = &_channels[cursor];

		if (!candidate->_reservedByStream) {
			if (candidate->_sample == nullptr) {
				chosen = cursor;
				bestPriority = 0;
				break;
			}

			if (candidate->_priority < bestPriority) {
				chosen = cursor;
				bestPriority = candidate->_priority;
			}
		}

		cursor++;

		if (cursor > last) {
			cursor = first;
		}
	}

	if (chosen >= 0 && bestPriority <= priority) {
		_cursor = chosen + 1;

		if (_cursor > last) {
			_cursor = first;
		}
	}

	if (chosen < 0) {
		return nullptr;
	}

	return &_channels[chosen];
}

int SoundDriver::makeHandle(SoundChannel *channel) {
	channel->_handle = channel->_index | (channel->_generation << 12);
	channel->_generation++;

	if (channel->_generation > 0x7FFFF) {
		channel->_generation = 1;
	}

	return channel->_handle;
}

void SoundDriver::startChannel(SoundChannel *channel) {
	channel->_fraction = 0;
	channel->_position = 0;
	channel->_mixedLeft = 0;
	channel->_mixedRight = 0;
	channel->_rampRemaining = 0;
}

void SoundDriver::stopChannel(SoundChannel *channel) {
	channel->_fraction = 0;
	channel->_position = 0;
	channel->_sample = nullptr;
	channel->_priority = 0;
}

void SoundDriver::applyFrequency(SoundChannel *channel, int frequency) {
	channel->_requestedFrequency = frequency;

	if (frequency < 100) {
		frequency = 100;
	}

	if (frequency > 705600) {
		frequency = 705600;
	}

	channel->_frequency = frequency;
	channel->_stepInteger = frequency / _mixRate;
	channel->_stepFraction = (uint32)(int64)((double)(frequency % _mixRate) / (double)_mixRate * 4294967296.0);
}

void SoundDriver::applyVolume(SoundChannel *channel, int volume) {
	if (volume > 255) {
		volume = 255;
	}

	if (volume < 0) {
		volume = 0;
	}

	channel->_requestedVolume = volume;
	channel->_volume = volume * _masterVolume / 255;

	if (channel->_pan == -1) {
		channel->_gainLeft = (byte)channel->_volume;
		channel->_gainRight = (byte)channel->_volume;
	} else {
		channel->_gainRight = (byte)(channel->_volume * channel->_pan / 255);
		channel->_gainLeft = (byte)(channel->_volume * (255 - channel->_pan) / 255);
	}
}

void SoundDriver::applyPan(SoundChannel *channel, int pan) {
	if (pan != -1) {
		if (pan > 255) {
			pan = 255;
		}

		if (pan < 0) {
			pan = 0;
		}
	}

	channel->_requestedPan = pan;
	channel->_pan = pan;

	if (pan == -1) {
		channel->_gainLeft = (byte)channel->_volume;
		channel->_gainRight = (byte)channel->_volume;
	} else {
		channel->_gainRight = (byte)(pan * channel->_volume / 255);
		channel->_gainLeft = (byte)(channel->_volume * (255 - pan) / 255);
	}
}

int SoundDriver::playSample(SoundSample *sample, int frequency, int volume, int pan, int bus) {
	if (!_initialized) {
		return -1;
	}

	if (sample == nullptr) {
		warning("SoundDriver::playSample(): no sample");

		return -1;
	}

	if (bus < 0 || bus >= kSoundBusCount) {
		warning("SoundDriver::playSample(): invalid bus %d", bus);
		bus = kSoundBusSfx;
	}

	SoundChannel *channel = allocateChannel(sample->_defaultPriority);
	if (channel == nullptr) {
		return -1;
	}

	channel->_sample = sample;
	channel->_bus = bus;
	channel->_priority = sample->_defaultPriority;

	if (frequency == -1) {
		applyFrequency(channel, sample->_defaultFrequency);
	} else {
		applyFrequency(channel, frequency);
	}

	if (volume == -1) {
		applyVolume(channel, sample->_defaultVolume);
	} else {
		applyVolume(channel, volume);
	}

	if (pan == -1) {
		applyPan(channel, sample->_defaultPan);
	} else {
		applyPan(channel, pan);
	}

	startChannel(channel);

	return makeHandle(channel);
}

int SoundDriver::playSound(SoundSample *sample, int bus) {
	Common::StackLock lock(_mutex);

	return playSample(sample, -1, -1, -1, bus);
}

int SoundDriver::playSoundAttrib(SoundSample *sample, int frequency, int volume, int pan, int bus) {
	Common::StackLock lock(_mutex);

	return playSample(sample, frequency, volume, pan, bus);
}

int SoundDriver::playStream(SoundSample *stream, int bus) {
	Common::StackLock lock(_mutex);

	if (!_initialized) {
		return -1;
	}

	if (stream == nullptr) {
		warning("SoundDriver::playStream(): no stream");

		return -1;
	}

	if (stream->_streamPlaying) {
		SoundChannel *current = resolveHandle(stream->_streamHandle);
		if (current != nullptr && current->_sample == stream) {
			return stream->_streamHandle;
		}
	}

	int handle = playSample(stream, -1, -1, -1, bus);
	if (handle < 0) {
		stream->_streamPlaying = false;
		stream->_streamHandle = -1;
		stream->_streamChannel = -1;

		return -1;
	}

	SoundChannel *channel = resolveHandle(handle);

	channel->_reservedByStream = true;
	stream->_streamPlaying = true;
	stream->_streamHandle = handle;
	stream->_streamChannel = channel->_index;

	return handle;
}

bool SoundDriver::stopStreamInternal(SoundSample *stream) {
	if (!stream->_streamPlaying) {
		return true;
	}

	SoundChannel *channel = resolveHandle(stream->_streamHandle);
	if (channel != nullptr) {
		stopChannel(channel);
	}

	if (stream->_streamChannel >= 0 && stream->_streamChannel < _channelCount) {
		_channels[stream->_streamChannel]._reservedByStream = false;
	}

	stream->_streamPlaying = false;
	stream->_streamHandle = -1;
	stream->_streamChannel = -1;

	return true;
}

bool SoundDriver::stopStream(SoundSample *stream) {
	Common::StackLock lock(_mutex);

	if (stream == nullptr) {
		warning("SoundDriver::stopStream(): no stream");

		return false;
	}

	return stopStreamInternal(stream);
}

bool SoundDriver::stopSound(int handle) {
	Common::StackLock lock(_mutex);

	if (!_initialized) {
		return false;
	}

	SoundChannel *channel = resolveHandle(handle);
	if (channel == nullptr) {
		return false;
	}

	stopChannel(channel);

	return true;
}

void SoundDriver::stopAllChannels() {
	Common::StackLock lock(_mutex);

	for (int i = 0; i < _channelCount; i++) {
		stopChannel(&_channels[i]);
	}
}

bool SoundDriver::isPlaying(int handle) const {
	Common::StackLock lock(_mutex);

	if (!_initialized) {
		return false;
	}

	SoundChannel *channel = resolveHandle(handle);
	if (channel == nullptr) {
		return false;
	}

	return channel->_sample != nullptr;
}

bool SoundDriver::setVolume(int handle, int volume) {
	Common::StackLock lock(_mutex);

	if (!_initialized) {
		return false;
	}

	SoundChannel *channel = resolveHandle(handle);
	if (channel == nullptr) {
		return false;
	}

	applyVolume(channel, volume);

	return true;
}

int SoundDriver::getMasterVolume() const {
	return _masterVolume;
}

void SoundDriver::setMasterVolume(int volume) {
	Common::StackLock lock(_mutex);

	if (volume < 0) {
		volume = 0;
	}

	if (volume > 255) {
		volume = 255;
	}

	_masterVolume = volume;

	for (int i = 0; i < _channelCount; i++) {
		if (_channels[i]._sample != nullptr) {
			applyVolume(&_channels[i], _channels[i]._requestedVolume);
		}
	}
}

int32 SoundDriver::roundToNearestEven(double value) {
	if (value > 1000000000.0) {
		value = 1000000000.0;
	}

	if (value < -1000000000.0) {
		value = -1000000000.0;
	}

	int32 whole = (int32)value;
	double difference = value - (double)whole;
	if (difference > 0.5 || (difference == 0.5 && (whole & 1) != 0)) {
		whole++;
	} else if (difference < -0.5 || (difference == -0.5 && (whole & 1) != 0)) {
		whole--;
	}

	return whole;
}

void SoundDriver::mixBus(int bus, int16 *buffer, int32 frames) {
	Common::StackLock lock(_mutex);

	if (_mixerKind != kSoundMixerFloat) {
		mixBusInteger(bus, buffer, frames);

		return;
	}

	int32 done = 0;

	while (done < frames) {
		int32 block = MIN<int32>(frames - done, kMixBlockFrames);
		for (int32 i = 0; i < 2 * block; i++) {
			_mixBuffer[i] = 0.0f;
		}

		if (_initialized) {
			for (int i = 0; i < _channelCount; i++) {
				if (_channels[i]._bus == bus && _channels[i]._sample != nullptr) {
					mixChannel(&_channels[i], _mixBuffer, block);
				}
			}
		}

		for (int32 i = 0; i < 2 * block; i++) {
			int32 value = roundToNearestEven((double)_mixBuffer[i]);
			if (value > 32767) {
				value = 32767;
			}

			if (value < -32768) {
				value = -32768;
			}

			buffer[2 * done + i] = (int16)value;
		}

		done += block;
	}
}

void SoundDriver::mixChannel(SoundChannel *channel, float *buffer, int32 frames) {
	SoundSample *sample = channel->_sample;

	if (sample == nullptr) {
		return;
	}

	const float gainScale = 1.0f / 255.0f;
	const float rampScale = 1.0f / (float)_rampFrames;
	uint32 remaining = (uint32)frames;
	float *out = buffer;
	bool mono = (sample->_channels == 1);

	while (remaining > 0) {
		uint32 loopEnd = sample->_loopStart + sample->_loopLength;
		uint32 count = remaining;
		bool endReached = false;

		if (channel->_position >= loopEnd) {
			warning("SoundDriver::mixChannel(): position out of range");
			stopChannel(channel);

			return;
		}

		uint64 distance = ((uint64)(loopEnd - channel->_position) << 32) - channel->_fraction;
		uint32 step = ((channel->_stepFraction >> 8) & 0xFFFFFF) | (channel->_stepInteger << 24);
		if (step == 0) {
			warning("SoundDriver::mixChannel(): division by zero");
		} else if ((distance >> 32) < 0x1000000) {
			uint64 scaled = distance >> 8;
			uint64 quotient = scaled / step;
			if ((scaled % step) != 0) {
				quotient++;
			}

			if (quotient == 0) {
				warning("SoundDriver::mixChannel(): less than one step left before the loop end");
				quotient = 1;
			}

			if (quotient <= count) {
				count = (uint32)quotient;
				endReached = true;
			}
		}

		uint32 fullCount = count;
		uint32 rampFrames = 0;
		float stepLeft = 0.0f;
		float stepRight = 0.0f;

		if (mono) {
			if (channel->_rampRemaining != 0 && channel->_gainLeft == channel->_rampTargetLeft && channel->_gainRight == channel->_rampTargetRight) {
				rampFrames = channel->_rampRemaining;
			} else {
				channel->_rampTargetLeft = channel->_gainLeft;
				channel->_rampStepLeft = 0.0f;

				int differenceLeft = (int)channel->_gainLeft - (int)channel->_mixedLeft;
				if (differenceLeft != 0) {
					channel->_rampStepLeft = (float)((double)differenceLeft * gainScale * rampScale);
					rampFrames = _rampFrames;
				}

				channel->_rampTargetRight = channel->_gainRight;
				channel->_rampStepRight = 0.0f;

				int differenceRight = (int)channel->_gainRight - (int)channel->_mixedRight;
				if (differenceRight != 0) {
					channel->_rampStepRight = (float)((double)differenceRight * gainScale * rampScale);
					rampFrames = _rampFrames;
				}
			}

			stepLeft = channel->_rampStepLeft;
			stepRight = channel->_rampStepRight;

			if (rampFrames != 0) {
				channel->_rampRemaining = rampFrames;

				if (count > rampFrames) {
					count = rampFrames;
				}
			}
		}

		float targetLeft = (float)((double)channel->_gainLeft * gainScale);
		float targetRight = (float)((double)channel->_gainRight * gainScale);
		uint32 position = channel->_position;
		uint32 fraction = channel->_fraction;
		uint32 stepInteger = channel->_stepInteger;
		uint32 stepFraction = channel->_stepFraction;
		double currentLeft = targetLeft;
		double currentRight = targetRight;

		if (rampFrames == 0 && targetLeft == 0.0f && targetRight == 0.0f) {
			uint64 total = (uint64)count * stepFraction + fraction;

			fraction = (uint32)total;
			position += count * stepInteger + (uint32)(total >> 32);
		} else if (mono) {
			const int16 *data = sample->_data;
			int guard = 0;

			if (sample->_loopMode == kSoundLoopNormal) {
				guard = data[sample->_loopStart];
			}

			if (rampFrames != 0) {
				currentLeft = (float)((double)channel->_mixedLeft * gainScale);
				currentRight = (float)((double)channel->_mixedRight * gainScale);
			}

			for (uint32 i = 0; i < count; i++) {
				double blend = (double)(fraction >> 1) * (1.0 / 2147483648.0);
				double first = data[position];
				double second = (position + 1 < sample->_frames) ? (double)data[position + 1] : (double)guard;
				double value = first + (second - first) * blend;

				out[2 * i] = (float)(out[2 * i] + value * currentLeft);
				out[2 * i + 1] = (float)(out[2 * i + 1] + value * currentRight);
				currentLeft += stepLeft;
				currentRight += stepRight;

				uint64 total = (uint64)((fraction >> 1) << 1) + stepFraction;

				fraction = (uint32)total;
				position += stepInteger + (uint32)(total >> 32);
			}
		} else {
			const int16 *data = sample->_data;
			int guardLeft = 0;
			int guardRight = 0;

			if (sample->_loopMode == kSoundLoopNormal) {
				guardLeft = data[2 * sample->_loopStart];
				guardRight = data[2 * sample->_loopStart + 1];
			}

			for (uint32 i = 0; i < count; i++) {
				double blend = (double)(fraction >> 1) * (1.0 / 2147483648.0);
				double firstLeft = data[2 * position];
				double firstRight = data[2 * position + 1];
				double secondLeft = (double)guardLeft;
				double secondRight = (double)guardRight;

				if (position + 1 < sample->_frames) {
					secondLeft = data[2 * (position + 1)];
					secondRight = data[2 * (position + 1) + 1];
				}

				double valueLeft = firstLeft + (secondLeft - firstLeft) * blend;
				double valueRight = firstRight + (secondRight - firstRight) * blend;

				out[2 * i] = (float)(out[2 * i] + valueLeft * targetLeft);
				out[2 * i + 1] = (float)(out[2 * i + 1] + valueRight * targetRight);

				uint64 total = (uint64)((fraction >> 1) << 1) + stepFraction;

				fraction = (uint32)total;
				position += stepInteger + (uint32)(total >> 32);
			}
		}

		channel->_position = position;
		channel->_fraction = fraction;
		out += 2 * count;
		remaining -= count;

		if (rampFrames != 0) {
			channel->_mixedLeft = (byte)roundToNearestEven(currentLeft * 255.0);
			channel->_mixedRight = (byte)roundToNearestEven(currentRight * 255.0);
			channel->_rampRemaining = rampFrames - count;

			if (channel->_rampRemaining == 0 && fullCount != count) {
				continue;
			}
		}

		if (!endReached) {
			break;
		}

		if ((sample->_loopMode & kSoundLoopNormal) != 0) {
			while (channel->_position >= loopEnd) {
				channel->_position -= sample->_loopLength;
			}

			continue;
		}

		stopChannel(channel);

		return;
	}
}

int16 SoundDriver::applyGain(int32 sample, byte gain) {
	int32 gainWord = (int16)(gain << 8);
	int32 high = (int32)((sample * gainWord) >> 16);

	if (gainWord < 0) {
		high += sample;
	}

	return (int16)high;
}

void SoundDriver::addSaturated(int16 *destination, int16 value) {
	int32 sum = (int32)*destination + (int32)value;
	if (sum > 32767) {
		sum = 32767;
	}

	if (sum < -32768) {
		sum = -32768;
	}

	*destination = (int16)sum;
}

void SoundDriver::mixBusInteger(int bus, int16 *buffer, int32 frames) {
	int32 done = 0;
	while (done < frames) {
		int32 block = MIN<int32>(frames - done, kMixBlockFrames);
		for (int32 i = 0; i < 2 * block; i++) {
			_mixBufferInteger[i] = 0;
		}

		if (_initialized) {
			for (int i = 0; i < _channelCount; i++) {
				if (_channels[i]._bus != bus || _channels[i]._sample == nullptr) {
					continue;
				}

				if (_mixerKind == kSoundMixerInterpolated) {
					mixChannelInterpolated(&_channels[i], _mixBufferInteger, block);
				} else {
					mixChannelNearest(&_channels[i], _mixBufferInteger, block);
				}
			}
		}

		for (int32 i = 0; i < 2 * block; i++) {
			buffer[2 * done + i] = _mixBufferInteger[i];
		}

		done += block;
	}
}

void SoundDriver::mixChannelInterpolated(SoundChannel *channel, int16 *buffer, int32 frames) {
	SoundSample *sample = channel->_sample;
	if (sample == nullptr) {
		return;
	}

	uint32 remaining = (uint32)frames;
	int16 *out = buffer;
	bool mono = (sample->_channels == 1);

	channel->_fraction &= 0xFFFF0000;
	channel->_stepFraction &= 0xFFFF0000;

	while (remaining > 0) {
		uint32 loopEnd = sample->_loopStart + sample->_loopLength;
		uint32 count = remaining;
		bool endReached = false;

		if (channel->_position >= loopEnd) {
			warning("SoundDriver::mixChannelInterpolated(): position out of range");
			stopChannel(channel);

			return;
		}

		uint64 distance = ((uint64)(loopEnd - channel->_position) << 32) - channel->_fraction;
		uint32 step = ((channel->_stepFraction >> 8) & 0xFFFFFF) | (channel->_stepInteger << 24);
		if (step == 0) {
			warning("SoundDriver::mixChannelInterpolated(): division by zero");
		} else if ((distance >> 32) < 0x1000000) {
			uint64 scaled = distance >> 8;
			uint64 quotient = scaled / step;
			if ((scaled % step) != 0) {
				quotient++;
			}

			if (quotient == 0) {
				warning("SoundDriver::mixChannelInterpolated(): less than one step left before the loop end");
				quotient = 1;
			}

			if (quotient <= count) {
				count = (uint32)quotient;
				endReached = true;
			}
		}

		uint32 position = channel->_position;
		uint32 fraction = channel->_fraction;
		uint32 stepInteger = channel->_stepInteger;
		uint32 stepFraction = channel->_stepFraction;
		byte gainLeft = channel->_gainLeft;
		byte gainRight = channel->_gainRight;
		if (gainLeft == 0 && gainRight == 0) {
			uint64 total = (uint64)count * stepFraction + fraction;

			fraction = (uint32)total;
			position += count * stepInteger + (uint32)(total >> 32);
		} else if (mono) {
			const int16 *data = sample->_data;
			int32 guard = 0;

			if (sample->_loopMode == kSoundLoopNormal) {
				guard = data[sample->_loopStart];
			}

			for (uint32 i = 0; i < count; i++) {
				int32 fraction16 = (int32)(fraction >> 16);
				int32 weightNext = fraction16 >> 1;
				int32 weightCurrent = ((~fraction16) & 0xFFFF) >> 1;
				int32 first = data[position];
				int32 second = (position + 1 < sample->_frames) ? (int32)data[position + 1] : guard;
				int32 value = (first + weightNext * second + weightCurrent * first) >> 15;

				addSaturated(&out[2 * i], applyGain(value, gainLeft));
				addSaturated(&out[2 * i + 1], applyGain(value, gainRight));

				uint64 total = (uint64)fraction + stepFraction;

				fraction = (uint32)total;
				position += stepInteger + (uint32)(total >> 32);
			}
		} else {
			const int16 *data = sample->_data;

			for (uint32 i = 0; i < count; i++) {
				addSaturated(&out[2 * i], applyGain(data[2 * position], gainLeft));
				addSaturated(&out[2 * i + 1], applyGain(data[2 * position + 1], gainRight));

				uint64 total = (uint64)fraction + stepFraction;

				fraction = (uint32)total;
				position += stepInteger + (uint32)(total >> 32);
			}
		}

		channel->_position = position;
		channel->_fraction = fraction;
		out += 2 * count;
		remaining -= count;

		if (!endReached) {
			break;
		}

		if ((sample->_loopMode & kSoundLoopNormal) != 0) {
			while (channel->_position >= loopEnd) {
				channel->_position -= sample->_loopLength;
			}

			continue;
		}

		stopChannel(channel);

		return;
	}
}

void SoundDriver::mixChannelNearest(SoundChannel *channel, int16 *buffer, int32 frames) {
	SoundSample *sample = channel->_sample;
	if (sample == nullptr) {
		return;
	}

	uint32 remaining = (uint32)frames;
	int16 *out = buffer;
	bool mono = (sample->_channels == 1);

	while (remaining > 0) {
		uint32 loopEnd = sample->_loopStart + sample->_loopLength;
		uint32 count = remaining;
		bool endReached = false;

		if (channel->_position >= loopEnd) {
			warning("SoundDriver::mixChannelNearest(): position out of range");
			stopChannel(channel);

			return;
		}

		uint64 distance = ((uint64)(loopEnd - channel->_position) << 32) - channel->_fraction;
		uint32 step = ((channel->_stepFraction >> 8) & 0xFFFFFF) | (channel->_stepInteger << 24);
		if (step == 0) {
			warning("SoundDriver::mixChannelNearest(): division by zero");
		} else if ((distance >> 32) < 0x1000000) {
			uint64 scaled = distance >> 8;
			uint64 quotient = scaled / step;
			if ((scaled % step) != 0) {
				quotient++;
			}

			if (quotient == 0) {
				warning("SoundDriver::mixChannelNearest(): less than one step left before the loop end");
				quotient = 1;
			}

			if (quotient <= count) {
				count = (uint32)quotient;
				endReached = true;
			}
		}

		uint32 position = channel->_position;
		uint32 fraction = channel->_fraction;
		uint32 stepInteger = channel->_stepInteger;
		uint32 stepFraction = channel->_stepFraction;
		byte gainLeft = channel->_gainLeft;
		byte gainRight = channel->_gainRight;
		if (gainLeft == 0 && gainRight == 0) {
			uint64 total = (uint64)count * stepFraction + fraction;

			fraction = (uint32)total;
			position += count * stepInteger + (uint32)(total >> 32);
		} else {
			const int16 *data = sample->_data;

			for (uint32 i = 0; i < count; i++) {
				if (mono) {
					addSaturated(&out[2 * i], applyGain(data[position], gainLeft));
					addSaturated(&out[2 * i + 1], applyGain(data[position], gainRight));
				} else {
					addSaturated(&out[2 * i], applyGain(data[2 * position], gainLeft));
					addSaturated(&out[2 * i + 1], applyGain(data[2 * position + 1], gainRight));
				}

				uint64 total = (uint64)fraction + stepFraction;

				fraction = (uint32)total;
				position += stepInteger + (uint32)(total >> 32);
			}
		}

		channel->_position = position;
		channel->_fraction = fraction;
		out += 2 * count;
		remaining -= count;

		if (!endReached) {
			break;
		}

		if ((sample->_loopMode & kSoundLoopNormal) != 0) {
			while (channel->_position >= loopEnd) {
				channel->_position -= sample->_loopLength;
			}

			continue;
		}

		stopChannel(channel);

		return;
	}
}

} // End of namespace ZeroComico
