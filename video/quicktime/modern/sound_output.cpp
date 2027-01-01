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

#include "common/noncopyable.h"
#include "common/system.h"
#include "common/util.h"

#include "video/quicktime/modern/sound_filter.h"

namespace QuickTimeModern {

namespace {

// The stream has a lock where a system exists to make one. A test of the pure parts runs without
// one.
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

const int16 kUnityVolume = 256;

// What the sound channel makes of a volume before the mixer uses it: the volume times the amplitude
// of the channel (255) brought up to the next whole number of 255ths, kept in 16 bits
int16 channelVolume(int16 volume) {
	return (int16)((uint32)((int32)volume * 255 + 254) / 255u);
}

// The volume tables of the mixer for 8 bit samples scale a sample around the middle of the unsigned
// range; a volume above the unity can leave the range and is held to it
uint8 scaleByte(uint8 sample, int16 volume) {
	if (volume == kUnityVolume)
		return sample;

	const int32 value = ((((int32)sample - 128) * (int32)volume) >> 8) + 128;
	if (volume < 0 || volume > kUnityVolume)
		return (uint8)CLIP<int32>(value, 0, 255);

	return (uint8)value;
}

// The mixer widens a byte of the 8 bit mix to 16 bits by writing it twice
int16 widenByte(uint8 sample) {
	const uint32 flipped = sample ^ 0x80u;
	return (int16)(uint16)((flipped << 8) | flipped);
}

int16 clampSample(int32 value) {
	return (int16)CLIP<int32>(value, -32768, 32767);
}

const uint32 kMixBlock = 1024;

} // End of anonymous namespace

SoundOutput::SoundOutput(SoundClockComponent *soundClock) : _clock(soundClock), _lock(g_system ? new Common::Mutex() : nullptr), _rate(22050),
		_filtered(false), _lastBits(16), _lastChannels(1), _volume(0x100), _balance(0), _leftVolume(kUnityVolume),
		_rightVolume(kUnityVolume), _framesOut(0), _loopMarked(false), _oldFrames(0), _origin(0), _timelineSet(false), _currentEditRate(0x10000),
		_currentSourceRate16(0), _currentRate16(0), _toneAvailable(false), _meterOn(false), _peakLeft(0), _peakRight(0), _heldFirst(0), _heldRate16(0), _heldBits(16), _heldChannels(1) {
	makeConverter();
}

SoundOutput::~SoundOutput() {
	delete _lock;
}

void SoundOutput::makeConverter() {
	_held.clear();
	_heldFirst = 0;

	// The filter that the original gives a processor that it does not know has 60 taps
	if (_filtered)
		_converter.reset(new FilteredRateConverter(60));
	else
		_converter.reset(new LinearRateConverter(true));
}

void SoundOutput::setOutputRate(uint32 rate) {
	ScopedLock lock(_lock);
	_rate = rate;
}

void SoundOutput::setFilteredConversion(bool filtered) {
	ScopedLock lock(_lock);
	_filtered = filtered;
	makeConverter();
}

void SoundOutput::setToneRelease(QuickTime::Version version) {
	ScopedLock lock(_lock);
	_toneAvailable = version >= QuickTime::kVersion4_12;
	_tone.setVersion(version);
	_spectrum.setVersion(version);
}

void SoundOutput::setSpectrumOn(bool on) {
	ScopedLock lock(_lock);
	if (_toneAvailable)
		_spectrum.setOn(on);
}

bool SoundOutput::spectrumOn() const {
	ScopedLock lock(_lock);
	return _spectrum.isOn();
}

int32 SoundOutput::setSpectrumBands(int16 count, const uint32 *frequencies) {
	ScopedLock lock(_lock);
	return _spectrum.setBands(count, frequencies);
}

int32 SoundOutput::spectrumBands(Common::Array<uint32> &frequencies) const {
	ScopedLock lock(_lock);
	return _spectrum.bands(frequencies);
}

int32 SoundOutput::spectrumLevels(Common::Array<uint8> &levels) {
	ScopedLock lock(_lock);
	return _spectrum.levels(levels);
}

void SoundOutput::setLevelMeter(bool on) {
	ScopedLock lock(_lock);
	if (_toneAvailable)
		_meterOn = on;
}

bool SoundOutput::levelMeter() const {
	ScopedLock lock(_lock);
	return _meterOn;
}

// The mixer keeps the largest sample of what it took from the stream, and a sound that does not play has no levels
int32 SoundOutput::levelMeterInfo(LevelMeter &meter) const {
	ScopedLock lock(_lock);
	if (queuedFramesLocked() == 0)
		return -211;

	uint8 left;
	uint8 right;
	if (_lastBits == 8) {
		left = (uint8)(2 * ((uint8)_peakLeft ^ 0x80));
		right = (uint8)(2 * ((uint8)_peakRight ^ 0x80));
	} else {
		left = (uint8)(_peakLeft >> 7);
		right = (uint8)(_peakRight >> 7);
	}

	meter.channels = 2;
	if (_lastChannels == 1) {
		right = left;
		if (_leftVolume == _rightVolume)
			meter.channels = 1;
	}

	// The volume of the channel scales the levels, unless the result would not fit
	uint32 scaled = (uint32)((int32)_leftVolume * left);
	if (scaled <= 0xFF00u)
		left = (uint8)(scaled >> 8);

	scaled = (uint32)((int32)_rightVolume * right);
	if (scaled <= 0xFF00u)
		right = (uint8)(scaled >> 8);

	meter.left = left;
	meter.right = right;
	return 0;
}

void SoundOutput::setToneControls(int16 bass, int16 treble) {
	ScopedLock lock(_lock);
	if (_toneAvailable)
		_tone.setControls(bass, treble);
}

uint64 SoundOutput::framesOut() const {
	ScopedLock lock(_lock);
	return _framesOut;
}

void SoundOutput::queue(const SoundPiece &piece) {
	ScopedLock lock(_lock);

	if (piece.frames() == 0)
		return;

	// The times of the pieces count from the moment that the first of them was queued
	if (!_timelineSet) {
		_origin = _framesOut;
		_timelineSet = true;
	}

	if (piece.afterLoop && !_loopMarked) {
		_oldFrames = queuedFramesLocked();
		_loopMarked = true;
	}

	_waiting.push_back(piece);
}

void SoundOutput::flush() {
	ScopedLock lock(_lock);
	_waiting.clear();
	_converter->flush();
	_spectrum.clear();
	_held.clear();
	_heldFirst = 0;
	_framesOut = 0;
	_origin = 0;
	_timelineSet = false;
	_loopMarked = false;
	_oldFrames = 0;
}

void SoundOutput::appendToConverter(const SoundPiece &piece) {
	const uint32 rate16 = piece.rate16 ? piece.rate16 : piece.rate << 16;
	_converter->setFormat(piece.sampleBits, piece.channels);
	_lastBits = piece.sampleBits;
	_lastChannels = piece.channels;
	const RateParameters parameters(rate16, piece.rateMultiplier, _rate << 16);
	if (_toneAvailable) {
		_held = piece.pcm;
		_heldFirst = 0;
		_heldParameters = parameters;
		_heldRate16 = rate16;
		_heldBits = piece.sampleBits;
		_heldChannels = piece.channels;
		_tone.startSound(rate16);
		_spectrum.startSound(rate16);
		feedHeld();
	} else {
		_converter->append(piece.pcm.data(), piece.frames(), parameters);
	}

	_currentEditRate = piece.editRate;
	_currentSourceRate16 = piece.sourceRate16;
	_currentRate16 = rate16;
}

// The next block of the piece in progress goes to the rate conversion, through the tone filter when
// it is on
bool SoundOutput::feedHeld() {
	const uint32 total = _heldChannels ? _held.size() / _heldChannels : 0;
	if (_heldFirst >= total)
		return false;

	const uint32 frames = MIN<uint32>(total - _heldFirst, _tone.blockFrames(_heldRate16));
	const int16 *first = _held.data() + _heldFirst * _heldChannels;
	if (_tone.isOn()) {
		_block.resize(frames * _heldChannels);
		if (_spectrum.isOn()) {
			_toneBlock.resize(frames * _heldChannels);
			_tone.process(first, _block.data(), frames, _heldBits, _heldChannels, _toneBlock.data());
			_spectrum.append(_toneBlock.data(), frames, _heldChannels);
		} else {
			_tone.process(first, _block.data(), frames, _heldBits, _heldChannels);
		}

		_converter->append(_block.data(), frames, _heldParameters);
	} else {
		if (_spectrum.isOn())
			_spectrum.store(first, _heldBits, _heldChannels, total - _heldFirst, frames);

		_converter->append(first, frames, _heldParameters);
	}

	_heldFirst += frames;
	if (_heldFirst >= total) {
		_held.clear();
		_heldFirst = 0;
	}

	return true;
}

uint32 SoundOutput::heldFrames() const {
	return _heldChannels ? _held.size() / _heldChannels - _heldFirst : 0;
}

uint32 SoundOutput::pendingTotal() const {
	return _converter->pendingFrames() + heldFrames();
}

bool SoundOutput::appendNextContiguous() {
	if (_waiting.empty() || !_waiting[0].contiguous)
		return false;

	appendToConverter(_waiting[0]);
	_waiting.remove_at(0);
	return true;
}

int64 SoundOutput::retune(QuickTime::Fixed previousRate, QuickTime::Fixed rate) {
	ScopedLock lock(_lock);
	if (rate == 0 || previousRate == rate)
		return 0;

	// The sound that is being converted takes the pitch of the new rate from the next block; it
	// keeps the rate that it was handed over with
	if (_currentSourceRate16 != 0 && pendingTotal() > 0) {
		if (_converter->pendingFrames() == 0)
			feedHeld();

		const RateParameters retuned(_currentRate16, retunedMultiplier(_currentEditRate, rate, _currentSourceRate16, _currentRate16), _rate << 16);
		_converter->retune(retuned);
		_heldParameters = retuned;
	}

	// What waits is worked out for the new rate, and the times that it waits for count from here
	for (uint i = 0; i < _waiting.size(); i++) {
		SoundPiece &piece = _waiting[i];
		EntryRates rates;
		if (piece.sourceRate16 != 0 && entryRates(piece.editRate, rate, piece.sourceRate16, rates)) {
			piece.rate16 = rates.rate16;
			piece.rate = rates.rate16 >> 16;
			piece.rateMultiplier = rates.multiplier;
		}

		if (piece.contiguous)
			continue;

		const int64 startFrame = (int64)_origin + (piece.startMicros * (int64)_rate + 500000) / 1000000;
		int64 remaining = startFrame - (int64)_framesOut;
		if (remaining > 0)
			remaining = (remaining * (int64)previousRate + (int64)rate / 2) / (int64)rate;

		piece.startMicros = remaining * 1000000 / (int64)_rate;
	}

	const int64 elapsed = ((int64)_framesOut - (int64)_origin) * 1000000 / (int64)_rate;
	_origin = _framesOut;
	return elapsed;
}

uint SoundOutput::queuedFrames() const {
	ScopedLock lock(_lock);
	return (uint)queuedFramesLocked();
}

uint SoundOutput::oldFramesLeft() const {
	ScopedLock lock(_lock);
	return _loopMarked ? (uint)_oldFrames : 0;
}

void SoundOutput::playedFrames(uint32 frames) {
	if (_loopMarked)
		_oldFrames = _oldFrames > frames ? _oldFrames - frames : 0;
}

// In frames of the output, as far as the rates tell
uint64 SoundOutput::queuedFramesLocked() const {
	uint64 frames = pendingTotal();
	for (uint i = 0; i < _waiting.size(); i++) {
		const SoundPiece &piece = _waiting[i];
		const uint32 rate16 = piece.rate16 ? piece.rate16 : piece.rate << 16;
		const uint32 step = rateStepFor(rate16, piece.rateMultiplier, _rate << 16);
		frames += step ? ((uint64)piece.frames() << 16) / step : piece.frames();
	}

	return frames;
}

// The handler gives its channel the volume of the track (8.8) and the balance; the left volume of
// the channel is the right one that the handler works out, as the command that carries them packs
// them
void SoundOutput::setVolume(int16 volume, int16 balance) {
	ScopedLock lock(_lock);
	_volume = volume;
	_balance = balance;

	int16 handlerLeft = volume;
	int16 handlerRight = volume;
	if (balance < 0)
		handlerLeft = (int16)(volume + (int32)volume * balance / 128);

	if (balance > 0)
		handlerRight = (int16)(volume - (int32)volume * balance / 128);

	if (handlerLeft == 255)
		handlerLeft = kUnityVolume;

	if (handlerRight == 255)
		handlerRight = kUnityVolume;

	// The two volumes travel in one 32 bit number, the one for the right on the low half: a
	// negative one fills the upper half with ones, which becomes the volume of the other side
	const uint32 packed = (uint32)(int32)handlerRight | ((uint32)(int32)handlerLeft << 16);
	_leftVolume = channelVolume((int16)(packed & 0xFFFF));
	_rightVolume = channelVolume((int16)(packed >> 16));
}

// A mono sound goes to both sides.
void SoundOutput::addFrames(int32 *accumulator, const int16 *samples, uint32 frames) {
	const bool scaled = _leftVolume != kUnityVolume || _rightVolume != kUnityVolume;
	const bool stereo = _lastChannels == 2;

	if (_lastBits == 16) {
		for (uint32 i = 0; i < frames; i++) {
			const int32 first = samples[stereo ? 2 * i : i];
			const int32 second = stereo ? samples[2 * i + 1] : first;
			if (_meterOn) {
				_peakLeft = MAX(_peakLeft, first);
				_peakRight = MAX(_peakRight, second);
			}

			accumulator[2 * i] += scaled ? (first * _leftVolume) >> 8 : first;
			accumulator[2 * i + 1] += scaled ? (second * _rightVolume) >> 8 : second;
		}

		return;
	}

	for (uint32 i = 0; i < frames; i++) {
		uint8 left = (uint8)samples[stereo ? 2 * i : i];
		uint8 right = stereo ? (uint8)samples[2 * i + 1] : left;
		if (_meterOn) {
			_peakLeft = MAX<int32>(_peakLeft, left);
			_peakRight = MAX<int32>(_peakRight, right);
		}

		if (scaled) {
			left = scaleByte(left, _leftVolume);
			right = scaleByte(right, _rightVolume);
		}

		accumulator[2 * i] += widenByte(left);
		accumulator[2 * i + 1] += widenByte(right);
	}
}

uint32 SoundOutput::convert(int32 *accumulator, uint32 frames) {
	uint32 total = 0;

	for (;;) {
		_scratch.resize((frames - total) * _lastChannels);
		const uint32 made = _converter->generate(_scratch.data(), frames - total);
		addFrames(accumulator + 2 * total, _scratch.data(), made);
		playedFrames(made);
		total += made;

		// The rest of the piece comes to the conversion when it has run dry
		if (total >= frames || !feedHeld())
			break;
	}

	return total;
}

void SoundOutput::mixLocked(int32 *accumulator, uint32 frames) {
	uint32 done = 0;

	// The meter shows the frames of the last mixing
	if (_meterOn) {
		_peakLeft = 0;
		_peakRight = 0;
	}

	while (done < frames) {
		const uint32 wanted = frames - done;

		if (pendingTotal() > 0) {
			const uint32 made = convert(accumulator + 2 * done, wanted);
			if (made > 0) {
				_framesOut += made;
				done += made;
				continue;
			}

			// What is left cannot make a frame yet: the piece that goes on from it gives it the
			// rest, or the next frames are silence
			if (appendNextContiguous())
				continue;

			_framesOut += wanted;
			done += wanted;
			break;
		}

		if (_waiting.empty()) {
			// Nothing to play: silence for what was asked, and the chain has no frames for the analysis
			_spectrum.clear();
			_framesOut += wanted;
			done += wanted;
			break;
		}

		const int64 startFrame = _waiting[0].contiguous ? (int64)_framesOut : (int64)_origin + (_waiting[0].startMicros * (int64)_rate + 500000) / 1000000;
		if (startFrame > (int64)_framesOut) {
			const uint32 gap = (uint32)MIN<int64>(wanted, startFrame - (int64)_framesOut);
			_framesOut += gap;
			done += gap;
			continue;
		}

		// Its time came: it plays, without the frames of the time that passed already
		uint64 late = (uint64)((int64)_framesOut - startFrame);
		if (!_waiting[0].contiguous)
			_converter->flush();

		appendToConverter(_waiting[0]);
		_waiting.remove_at(0);

		while (late > 0 && pendingTotal() > 0) {
			const uint32 chunk = (uint32)MIN<uint64>(late, kMixBlock);
			_scratch.resize(chunk * _lastChannels);
			const uint32 skipped = _converter->generate(_scratch.data(), chunk);
			if (skipped == 0) {
				if (feedHeld() || appendNextContiguous())
					continue;

				break;
			}

			playedFrames(skipped);
			late -= skipped;
		}
	}
}

void SoundOutput::mixInto(int32 *accumulator, uint32 frames) {
	ScopedLock lock(_lock);
	mixLocked(accumulator, frames);
}

int SoundOutput::readBuffer(int16 *buffer, const int numSamples) {
	const uint32 frames = (uint32)numSamples / 2;

	{
		ScopedLock lock(_lock);
		_sums.resize(frames * 2);
		for (uint32 i = 0; i < frames * 2; i++)
			_sums[i] = 0;

		mixLocked(_sums.data(), frames);
		for (uint32 i = 0; i < frames * 2; i++)
			buffer[i] = clampSample(_sums[i]);
	}

	// The sound card took the frames: the sound clock follows it
	if (_clock && frames > 0)
		_clock->recordOutputProgress(frames, (QuickTime::Fixed)(_rate << 16));

	return (int)(frames * 2);
}

MovieAudio::MovieAudio() : _lock(g_system ? new Common::Mutex() : nullptr) {
}

MovieAudio::~MovieAudio() {
	delete _lock;
}

void MovieAudio::addSource(SoundOutput *source) {
	ScopedLock lock(_lock);
	_sources.push_back(source);
}

void MovieAudio::removeSource(SoundOutput *source) {
	ScopedLock lock(_lock);
	for (uint i = 0; i < _sources.size(); i++) {
		if (_sources[i] == source) {
			_sources.remove_at(i);
			return;
		}
	}
}

int MovieAudio::getRate() const {
	ScopedLock lock(_lock);
	return _sources.empty() ? 22050 : _sources[0]->getRate();
}

// The sources are summed before the sum is clamped, as the mixer of the Sound Manager did with its
// channels
int MovieAudio::readBuffer(int16 *buffer, const int numSamples) {
	ScopedLock lock(_lock);
	const uint32 frames = (uint32)numSamples / 2;
	_sums.resize(frames * 2);
	for (uint32 i = 0; i < frames * 2; i++)
		_sums[i] = 0;

	for (uint i = 0; i < _sources.size(); i++)
		_sources[i]->mixInto(_sums.data(), frames);

	for (uint32 i = 0; i < frames * 2; i++)
		buffer[i] = clampSample(_sums[i]);

	// All the tracks go through one device: the first of them tells the clock
	if (!_sources.empty() && _sources[0]->soundClock() && frames > 0)
		_sources[0]->soundClock()->recordOutputProgress(frames, (QuickTime::Fixed)(_sources[0]->getRate() << 16));

	return (int)(frames * 2);
}

} // End of namespace QuickTimeModern
