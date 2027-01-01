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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_H
#define VIDEO_QUICKTIME_MODERN_SOUND_H

#include "audio/audiostream.h"
#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/modern/clock.h"
#include "video/quicktime/modern/media.h"

namespace QuickTimeModern {

static const QuickTime::OSType kSoundMediaType = MKTAG('s', 'o', 'u', 'n');

/**
 * A stretch of sound that a sound handler prepared and that is to be heard at
 * a time of the sound clock, as a scheduled sound command of the original was.
 */
struct SoundPiece {
	int64 startMicros;           // When its first frame is to be heard, on the sound clock.
	uint32 rate;                 // The frame rate of the samples, Hz, after the rate of the edit and of the movie.
	uint16 channels;             // 1 or 2.
	Common::Array<int16> pcm;    // Interleaved 16 bit samples in native endianness.

	SoundPiece() : startMicros(0), rate(0), channels(0) {}

	uint frames() const { return channels ? pcm.size() / channels : 0; }
};

/**
 * The sound of one track as a stream that the mixer pulls: a queue of pieces
 * that the sound handler fills on the thread of the host and that the audio
 * thread drains.
 *
 * It counts the frames that it has handed out, so that it knows the time of the
 * next frame on the sound clock, and plays a piece when the clock reaches its
 * start: a gap is silence, a piece that is late loses its first frames. Every
 * pull reports the frames it took to the sound clock with recordOutputProgress,
 * which is how the time of a movie with sound follows the sound card. The
 * queue is guarded by a lock; nothing else of the handler is touched from the
 * audio thread. flush() drops what was not heard yet (a stop, a seek, a change
 * of rate or of volume).
 */
class SoundOutput : public Audio::AudioStream {
public:
	/**
	 * @param soundClock  The clock that the pieces are scheduled on and that is
	 *                    told about the output; 0 when the host plays without one.
	 */
	explicit SoundOutput(SoundClockComponent *soundClock);
	~SoundOutput() override;

	void queue(const SoundPiece &piece);

	/** Drop every piece that was not heard yet. */
	void flush();

	/** The clock the output reports to; 0 when there is none. */
	SoundClockComponent *soundClock() const { return _clock; }

	uint queuedFrames() const;

	/**
	 * Set the volume, 8.8, and the balance, -128 (left only) to 128 (right
	 * only), that the stream applies.
	 */
	void setVolume(int16 volume, int16 balance);

	int readBuffer(int16 *buffer, const int numSamples) override;
	bool isStereo() const override { return _channels == 2; }
	int getRate() const override { return _rate; }
	bool endOfData() const override { return queuedFrames() == 0; }
	bool endOfStream() const override { return false; }

private:
	SoundClockComponent *_clock;
	uint32 _rate;
	uint16 _channels;
	Common::Array<SoundPiece> _pieces;
	int16 _volume;
	int16 _balance;
	uint64 _framesOut;
};

/**
 * The stream that a movie gives its host: the mix of the streams of its
 * enabled sound tracks at one rate, as the Sound Manager mixed the channels of
 * a movie. A movie with one sound track passes its stream through; a track
 * that is switched on or off enters or leaves the mix and the host does not
 * ask for the stream again. Owned by the movie.
 */
class MovieAudio : public Audio::AudioStream {
public:
	MovieAudio();
	~MovieAudio() override;

	/** Add the stream of a track; it stays owned by the handler. */
	void addSource(SoundOutput *source);

	void removeSource(SoundOutput *source);

	uint sourceCount() const { return _sources.size(); }

	int readBuffer(int16 *buffer, const int numSamples) override;
	bool isStereo() const override { return true; }
	int getRate() const override;
	bool endOfData() const override { return false; }
	bool endOfStream() const override { return false; }

private:
	Common::Array<SoundOutput *> _sources;
};

/**
 * The sound media handler, {'mhlr', 'soun', 'appl'}: prepares the sound of a
 * track ahead of the time of the movie.
 *
 * At every task it reads the time base (not the time of the task from 4.1.2
 * on), and when the media time is closer than the look-ahead window to
 * the end of what it queued, it prepares the next pieces: the samples of the
 * window, walking the edits (an edit of another rate changes the pitch, an
 * empty edit is silence, a reversed rate reverses the samples), decoded to PCM
 * by the codec of the format (ScummVM's audio decoders behind the converter of
 * the track, with IMA4 and the rest that the sound converter of the original
 * knew), and queues them in the SoundOutput with the time of the sound clock
 * at which the first frame is due. A rate of 0, an inactive movie or a volume
 * of 0 prepare nothing and queue nothing new.
 *
 * It offers the sound clock to the movie (GetClock) so that the time base
 * follows the sound: the movie takes the clock of the first track whose handler
 * offers one (the time of a movie with sound is the sound clock's).
 */
class SoundMediaHandler : public GenericMediaHandler {
public:
	/**
	 * @param soundClock  The sound clock of the runtime; the handler gives it to
	 *                    its output. 0 for a handler that is tested alone.
	 */
	explicit SoundMediaHandler(SoundClockComponent *soundClock);
	~SoundMediaHandler() override;

	QuickTime::OSType mediaType() const override { return kSoundMediaType; }
	QuickTime::ComponentResult initialize(MediaHost &host, const MediaInit &init) override;
	QuickTime::ComponentResult setActive(bool active) override;
	QuickTime::ComponentResult setRate(QuickTime::Fixed rate) override;
	QuickTime::ComponentResult preroll(QuickTime::TimeValue movieTime, QuickTime::Fixed rate) override;
	void timeJumped() override;
	void setVolume(int16 volume) override;
	void setBalance(int16 balance) override;
	void trackEdited() override;
	bool hasCharacteristic(QuickTime::OSType characteristic) const override { return characteristic == kAudioCharacteristic; }
	QuickTime::ComponentID offeredClock() const override;

	/** The stream of this track, owned by the handler. */
	SoundOutput &output() { return *_output; }

	SoundClockComponent *soundClock() const { return _clock; }

protected:
	QuickTime::ComponentResult idle(QuickTime::TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) override;

private:
	SoundClockComponent *_clock;
	Common::ScopedPtr<SoundOutput> _output;
	QuickTime::TimeValue _queuedUntil;
	int16 _volume;
	int16 _balance;
};

/**
 * The component of the sound handler for the release. The handlers it makes
 * give their output the sound clock of the services.
 */
MediaHandlerComponent *createSoundHandlerComponent(const MediaServices &services);

} // End of namespace QuickTimeModern

#endif
