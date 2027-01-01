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
#include "common/mutex.h"
#include "common/ptr.h"

#include "video/quicktime/modern/clock.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/sound_convert.h"
#include "video/quicktime/modern/sound_rate.h"
#include "video/quicktime/modern/sound_spectrum.h"
#include "video/quicktime/modern/sound_tone.h"

namespace QuickTimeModern {

static const QuickTime::OSType kSoundMediaType = MKTAG('s', 'o', 'u', 'n');

/**
 * A stretch of sound that a sound handler prepared and that is to be heard at
 * a time of the stream of its output, as a scheduled sound command of the
 * original was.
 */
struct SoundPiece {
	int64 startMicros;           // When its first frame is to be heard, counted from the first piece queued after a flush or the last rate change.
	uint32 rate;                 // The frame rate of the samples, Hz, after the rate of the edit and of the movie.
	uint16 channels;             // 1 or 2.
	Common::Array<int16> pcm;    // Interleaved 16 bit samples in native endianness.

	uint32 rate16;               // The same rate, 16.16: the exact number that `rate` is made from.
	QuickTime::Fixed rateMultiplier; // A factor of the rate that the converter applies, 16.16.
	uint8 sampleBits;            // 16, or 8 for a sound whose samples are the unsigned bytes in the elements of `pcm`.
	bool contiguous;             // The piece goes on where the one before it ended: no gap, and it starts at once.
	bool afterLoop;              // The piece is the next turn of a loop, queued before the end of the one that plays.
	QuickTime::Fixed editRate;   // The rate of the edit that the piece comes from, 16.16.
	uint32 sourceRate16;         // The frame rate of the description, 16.16; 0 for a piece whose rates are not worked out again.

	SoundPiece() : startMicros(0), rate(0), channels(0), rate16(0), rateMultiplier(0x10000), sampleBits(16), contiguous(false), afterLoop(false),
			editRate(0x10000), sourceRate16(0) {}

	uint frames() const { return channels ? pcm.size() / channels : 0; }
};

/**
 * The sound of one track as a stream that the mixer pulls: a queue of pieces
 * that the sound handler fills on the thread of the host and that the audio
 * thread drains.
 *
 * It counts the frames that it has handed out, so that it knows the time of the
 * next frame on its own timeline, and plays a piece when the timeline reaches
 * its start: a gap is silence, a piece that is late loses its first frames. The
 * stream has the format of the sound hardware of the release (stereo, 16 bit,
 * at a rate that does not depend on the movie): the samples of a piece are
 * brought to it by the rate conversion of the release, and the volume and the
 * balance of the track are applied here, as the mixer of the Sound Manager did.
 * Every pull reports the frames it took to the sound clock with
 * recordOutputProgress, which is how the time of a movie with sound follows the
 * sound card. The queue is guarded by a lock; nothing else of the handler is
 * touched from the audio thread. flush() drops what was not heard yet (a stop,
 * a seek, a turn of the direction) and starts the timeline again.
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

	/** Drop every piece that was not heard yet and start the timeline again. */
	void flush();

	/**
	 * The rate of play changed without a change of direction while the sound plays: the sound that
	 * is being converted changes its pitch and the pieces that wait are worked out again for the
	 * new rate, nothing is dropped. The timeline starts again from the frame that the output is at.
	 *
	 * @param previousRate  The rate of play that the pieces were prepared for, 16.16, without sign.
	 * @param rate          The new one.
	 * @return the microseconds that the output went on since its timeline started, up to the frame
	 *             that it starts again from
	 */
	int64 retune(QuickTime::Fixed previousRate, QuickTime::Fixed rate);

	/** The clock the output reports to; 0 when there is none. */
	SoundClockComponent *soundClock() const { return _clock; }

	uint queuedFrames() const;

	/**
	 * Set the volume, 8.8, and the balance, -128 (left only) to 128 (right
	 * only), that the stream applies.
	 */
	void setVolume(int16 volume, int16 balance);

	/**
	 * Set the rate of the stream, Hz: the one of the sound hardware of the
	 * release.
	 */
	void setOutputRate(uint32 rate);

	/**
	 * Use the rate conversion of QuickTime 4 (a polyphase filter) instead of the
	 * linear one of QuickTime 3.0.
	 */
	void setFilteredConversion(bool filtered);

	/**
	 * Give the stream the tone filter of a release: 4.1.2 and 5.02 have the filter in the sound
	 * chain in front of the rate conversion, the earlier releases ignore the tone controls.
	 */
	void setToneRelease(QuickTime::Version version);

	/**
	 * The tone controls of the track, in steps of 1/32 dB between -256 and 256; both 0 is no
	 * filter. The new gains reach the sound from the next block that the filter takes, at most
	 * 2048 frames from the frames that the rate conversion has been given.
	 */
	void setToneControls(int16 bass, int16 treble);

	/**
	 * The analysis of the spectrum of the sound (4.1.2 and 5.02): switched on with the bands that a new
	 * analysis has, and the bands set to the frequencies that are asked for. Before 4.1.2 there is none.
	 */
	void setSpectrumOn(bool on);
	bool spectrumOn() const;

	/** @return 0, or -50 when the analysis is off or there are more bands than the release takes. */
	int32 setSpectrumBands(int16 count, const uint32 *frequencies);
	int32 spectrumBands(Common::Array<uint32> &frequencies) const;

	/**
	 * The level of each band, from 0 to 255, of the last 512 frames that the chain took, or the levels
	 * of the last analysis until that many came.
	 *
	 * @return 0, or -50 when the analysis is off
	 */
	int32 spectrumLevels(Common::Array<uint8> &levels);

	/** The level of what the mixer takes from the stream (4.1.2 and 5.02). */
	struct LevelMeter {
		int16 channels;     // 1 or 2.
		uint8 left;         // 0 to 255, with the volume of the channel.
		uint8 right;

		LevelMeter() : channels(0), left(0), right(0) {}
	};

	void setLevelMeter(bool on);
	bool levelMeter() const;

	/**
	 * The levels of the frames that the mixer took last.
	 *
	 * @return 0, or -211 when no sound is playing
	 */
	int32 levelMeterInfo(LevelMeter &meter) const;

	/** The frames handed out since the last flush, silence included. */
	uint64 framesOut() const;

	/**
	 * The frames of the sound before the first piece of the next turn of a loop
	 * that are not played yet.
	 */
	uint oldFramesLeft() const;

	/**
	 * The volumes of the two channels of the mixer, 8.8: what the volume and
	 * the balance came to.
	 */
	int16 leftVolume() const { return _leftVolume; }
	int16 rightVolume() const { return _rightVolume; }

	/**
	 * Add the next frames of the stream to a mix, as 32 bit sums of left and
	 * right (the mixer clamps the sum of all its sources once).
	 *
	 * @param accumulator  frames * 2 numbers that the frames are added to.
	 */
	virtual void mixInto(int32 *accumulator, uint32 frames);

	int readBuffer(int16 *buffer, const int numSamples) override;
	bool isStereo() const override { return true; }
	int getRate() const override { return _rate; }
	bool endOfData() const override { return queuedFrames() == 0; }
	bool endOfStream() const override { return false; }

private:
	SoundClockComponent *_clock;
	Common::Mutex *_lock;               // 0 where there is no system: the tests of the pure parts.
	uint32 _rate;
	Common::Array<SoundPiece> _waiting;
	Common::ScopedPtr<RateConverter> _converter;
	bool _filtered;
	uint8 _lastBits;                    // The format of the frames that the converter holds.
	uint16 _lastChannels;
	int16 _volume;
	int16 _balance;
	int16 _leftVolume;
	int16 _rightVolume;
	uint64 _framesOut;
	bool _loopMarked;                   // A piece of the next turn of a loop is queued.
	uint64 _oldFrames;                  // What was queued before it and is not played yet.
	uint64 _origin;                     // The frame of the stream at which the timeline of the pieces starts.
	bool _timelineSet;
	QuickTime::Fixed _currentEditRate;  // What the piece that is being converted was made from.
	uint32 _currentSourceRate16;
	uint32 _currentRate16;
	Common::Array<int16> _scratch;
	Common::Array<int32> _sums;

	// With the tone filter a piece reaches the rate conversion in blocks, as the filter of the
	// chain takes the sound: what has not been given yet waits here
	SoundToneFilter _tone;
	bool _toneAvailable;
	SoundSpectrum _spectrum;
	Common::Array<int16> _toneBlock;    // The 16 bit frames of a block that the tone filter made, for the analysis.
	bool _meterOn;
	int32 _peakLeft;                    // The largest sample of the last mixing, counted on the samples that the mixer takes.
	int32 _peakRight;
	Common::Array<int16> _held;         // The frames of the piece in progress, interleaved.
	uint32 _heldFirst;                  // The first frame of `_held` that was not given to the conversion.
	RateParameters _heldParameters;
	uint32 _heldRate16;
	uint8 _heldBits;
	uint16 _heldChannels;
	Common::Array<int16> _block;

	void makeConverter();
	void appendToConverter(const SoundPiece &piece);
	bool feedHeld();
	uint32 heldFrames() const;
	uint32 pendingTotal() const;
	bool appendNextContiguous();
	uint32 convert(int32 *accumulator, uint32 frames);
	void mixLocked(int32 *accumulator, uint32 frames);
	uint64 queuedFramesLocked() const;
	void playedFrames(uint32 frames);
	void addFrames(int32 *accumulator, const int16 *samples, uint32 frames);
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
	Common::Mutex *_lock;               // 0 where there is no system: the tests of the pure parts.
	Common::Array<SoundOutput *> _sources;
	Common::Array<int32> _sums;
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
 * by the converter of the format (IMA4, the laws, the integer and float
 * formats), and queues them in the SoundOutput with the time of its timeline at
 * which the first frame is due. A rate of 0, an inactive movie or a volume
 * of 0 prepare nothing and queue nothing new.
 *
 * Whatever changes what was prepared (a stop, a turn of
 * the direction, a seek, an edit) drops it, and the sound starts again at the
 * time of the movie; another rate in the same direction only changes the pitch
 * of what plays and what waits.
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
	void setActiveSegment(QuickTime::TimeValue start, QuickTime::TimeValue end) override;
	void setPlayHints(uint32 hints, uint32 mask) override;
	void setVolume(int16 volume) override;
	void setBalance(int16 balance) override;
	void trackEdited() override;
	void trackReferencesChanged() override;

	/**
	 * The inputs of a sound track: a scale of the volume, a balance that counts instead of the
	 * one of the track, and the localization of the sound (which is not made).
	 */
	QuickTime::ComponentResult setInputData(int32 inputIndex, const byte *data, uint32 size) override;
	QuickTime::ComponentResult task(uint32 flags, QuickTime::TimeValue movieTime, uint32 &result) override;
	bool hasCharacteristic(QuickTime::OSType characteristic) const override { return characteristic == kAudioCharacteristic; }
	QuickTime::ComponentID offeredClock() const override;

	/**
	 * The tone controls of the track (the public information of the handler of QuickTime 5: bass and
	 * treble, in steps of 1/32 dB between -256 and 256). They go to the tone filter of the output,
	 * which 4.1.2 and 5.02 have in their sound chain.
	 */
	void bassAndTreble(int16 &bass, int16 &treble) const {
		bass = _bass;
		treble = _treble;
	}

	QuickTime::ComponentResult setBassAndTreble(int16 bass, int16 treble) {
		_bass = bass;
		_treble = treble;
		_output->setToneControls(bass, treble);
		return QuickTime::kNoErr;
	}

	/**
	 * The bands of frequency of the spectrum that the track reports (4.1.2 and 5.02; the release before
	 * answers with a bad selector). The bands are the 16.16 frequencies in Hz, at most 8 for 4.1.2 and 64
	 * for 5.02; no bands switches the analysis off.
	 */
	QuickTime::ComponentResult setSoundEqualizerBands(const uint32 *frequencies, int16 count);

	/**
	 * @param count        The room that the caller has; receives the number of bands.
	 * @param frequencies  Receives the frequencies when there is room for them (-50 otherwise).
	 */
	QuickTime::ComponentResult getSoundEqualizerBands(int16 &count, uint32 *frequencies);

	/** The level of each band, 0 to 255; nothing while the analysis is off. */
	QuickTime::ComponentResult getSoundEqualizerBandLevels(Common::Array<uint8> &levels);

	QuickTime::ComponentResult setSoundLevelMeteringEnabled(bool enabled);
	QuickTime::ComponentResult getSoundLevelMeteringEnabled(bool &enabled) const;

	/** The levels of the sound that plays: two channels of 0 to 255, or 0 channels while nothing plays. */
	QuickTime::ComponentResult getSoundLevelMeterInfo(SoundOutput::LevelMeter &info);

	/** The stream of this track, owned by the handler. */
	SoundOutput &output() { return *_output; }
	SoundOutput *soundOutput() override { return _output.get(); }

	SoundClockComponent *soundClock() const { return _clock; }

	/**
	 * The time up to which sound is queued, in the time of the movie (0 when
	 * nothing is).
	 */
	QuickTime::TimeValue queuedUntil() const { return _nextBufferEnd; }

	/**
	 * The span of time that the handler keeps queued ahead of the movie, movie
	 * time scale.
	 */
	QuickTime::TimeValue lookahead() const { return _lookahead; }

	/**
	 * Whether the sound is playing or waiting to start: a rate that is not 0
	 * and a volume above 0.
	 */
	bool isScheduling() const { return _rateAbs != 0 && _volume > 0; }

protected:
	QuickTime::ComponentResult idle(QuickTime::TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) override;

private:
	void updateVolume();
	/**
	 * A stretch of a chunk that the walk of the edits made and that is not in
	 * the output yet.
	 */
	struct Entry {
		/**
		 * When it starts, in the time that the sound plays in: the movie time
		 * going forward, counted back from the end of the track going backward.
		 */
		QuickTime::TimeValue start;
		QuickTime::TimeValue end;
		uint32 chunk;                      // The chunk that holds the samples, counted from 0.
		uint32 offset;                     // The first frame to play, counted in the order of play.
		uint32 count;
		QuickTime::Fixed editRate;         // The rate of the edit the samples come from, 16.16.
		bool deferred;                     // The sound of the next turn of a loop: it waits for the movie to start over.
	};

	/** Where the walk of the edits is. */
	struct Cursor {
		int editIndex;                     // The edit in progress, counted from 1; 0 for none.
		int previousEditIndex;
		QuickTime::TimeValue editMovieStart;
		QuickTime::TimeValue editMovieEnd;
		QuickTime::TimeValue editMediaStart;
		QuickTime::Fixed editRate;
		int32 samplesRemaining;            // The frames of the edit that are not made into entries yet.
		int32 chunk;                       // The chunk that the last entry came from, counted from 0; -1 for none.
		QuickTime::TimeValue lastSampleEnd;// The time at which the walk stopped inside the edit, -1 for none.
		QuickTime::TimeValue resumeSample; // The media time to go on from there.
	};

	/** The decoder of the samples of one sample description. */
	struct DecoderSlot {
		uint32 id;
		SoundDecoder decoder;

		DecoderSlot(uint32 descriptionId, const SoundLayout &layout, uint32 callFrames) : id(descriptionId), decoder(layout, callFrames) {}
	};

	SoundClockComponent *_clock;
	Common::ScopedPtr<SoundOutput> _output;
	QuickTime::TimeScale _movieScale;
	QuickTime::TimeScale _mediaScale;
	int16 _volume;
	int16 _balance;
	int16 _bass;                           // The tone controls that an action set, 0 for none.
	int16 _treble;
	Common::Array<uint32> _bandFrequencies;   // The bands that the handler was given.
	bool _levelMeter;
	int16 _propertyVolume;                 // The scale that a modifier puts on the volume, 8.8.
	bool _hasLocalizationBalance;          // A modifier gives the balance, which counts in place of the one of the track.
	int16 _localizationBalance;
	QuickTime::Fixed _rateAbs;             // The rate of play, without its sign.
	QuickTime::Fixed _lastRate;            // The last rate that was set, where a rate that is set again is ignored.
	bool _forward;
	QuickTime::TimeValue _segmentStart;    // The start of the part of the track that plays, -1 for none.
	QuickTime::TimeValue _segmentEnd;
	QuickTime::TimeValue _boundsStart;     // The movie times between which the sound is prepared: the segment and the look-ahead before or after it.
	QuickTime::TimeValue _boundsEnd;
	QuickTime::TimeValue _preferredQueue;  // The look-ahead at the rate 1.0, movie time scale.
	QuickTime::TimeValue _lookahead;
	QuickTime::TimeValue _nextBufferStart;
	QuickTime::TimeValue _nextBufferEnd;
	QuickTime::TimeValue _taskTime;        // The movie time of the task that is running.
	QuickTime::TimeValue _requested;       // The time that the last start was asked for, -1 for none.
	bool _schedulingReady;                 // A start prepared the sound and no task has run since.
	bool _clockTaken;                      // A sound has been prepared since the handler started.
	Cursor _cursor;
	Common::Array<Entry> _plan;            // Entries that the output was not given yet.
	bool _started;                         // The output was given its first piece since the last flush.
	QuickTime::TimeValue _anchor;          // The time of the sound that the timeline of the output starts at.
	QuickTime::TimeValue _lastEnd;         // The end of the last entry that was given to the output.
	bool _haveLast;
	bool _allowLoop;                       // The movie loops without turning around: the sound is prepared across the end.
	QuickTime::TimeValue _callbackState;   // Where the sound prepared across the end stops, 0 for none.
	QuickTime::TimeValue _deferredStart;   // The part of the next turn that is queued: from here to _deferredEnd, 0 and 0 for none.
	QuickTime::TimeValue _deferredEnd;
	QuickTime::TimeValue _loopShift;       // The time that the turns of the loop that went by add to the times of the output.
	Common::Array<DecoderSlot> _decoders;

	QuickTime::TimeValue pinnedTime() const;
	QuickTime::TimeValue unpinnedTime() const;
	QuickTime::TimeValue playTime(QuickTime::TimeValue movieTime) const;
	QuickTime::TimeValue sampleDeltaToMovie(QuickTime::TimeValue delta) const;
	QuickTime::TimeValue movieDeltaToMedia(QuickTime::TimeValue delta) const;
	int64 microsOf(QuickTime::TimeValue delta) const;
	QuickTime::TimeValue ticksOf(int64 micros) const;

	void trackSegment(QuickTime::TimeValue &start, QuickTime::TimeValue &end) const;
	bool hasPlayableEdit(QuickTime::TimeValue time, QuickTime::TimeValue duration) const;
	void refreshSegment();
	void recomputeBounds();
	void flushAll();

	QuickTime::ComponentResult startAtMediaTime(QuickTime::TimeValue mediaTime, QuickTime::Fixed rate);
	void scheduleSamples(QuickTime::TimeValue mediaStart, QuickTime::TimeValue duration);
	void scheduleForward(QuickTime::TimeValue mediaStart, QuickTime::TimeValue duration);
	void scheduleBackward(QuickTime::TimeValue mediaStart, QuickTime::TimeValue duration);
	bool findEdit(QuickTime::TimeValue movieTime, int &index, QuickTime::TimeValue &editStart, QuickTime::TimeValue &editDuration,
		QuickTime::TimeValue &mediaTime, QuickTime::TimeValue &mediaSpan, QuickTime::Fixed &rate) const;
	bool locateSample(QuickTime::TimeValue mediaTime, uint32 &sample, QuickTime::ChunkInfo &chunk) const;
	bool chunkLayout(uint32 index, QuickTime::ChunkInfo &chunk, SoundLayout &layout) const;
	bool framesOfGroups(QuickTime::ChunkInfo &chunk) const;

	/**
	 * The packets of a chunk with packets of any size that a stretch of its
	 * frames covers, whole.
	 */
	struct PacketRange {
		uint32 byteOffset; // From the start of the chunk.
		uint32 byteCount;
		uint32 frames;     // The frames of those packets.
	};

	bool packetRange(const QuickTime::ChunkInfo &chunk, uint32 offset, uint32 count, PacketRange &range) const;
	QuickTime::TimeValue runEndTime(const QuickTime::ChunkInfo &chunk, uint32 offset, uint32 count) const;
	void appendEntry(const QuickTime::ChunkInfo &chunk, uint32 offset, uint32 count, QuickTime::TimeValue start, QuickTime::TimeValue end, bool deferred);

	void feedOutput(QuickTime::TimeValue now);
	void giveToOutput(const Entry &entry, uint32 offset, uint32 count, QuickTime::TimeValue start, bool contiguous);
	bool buildPiece(const Entry &entry, uint32 offset, uint32 count, SoundPiece &piece);
	SoundDecoder *decoderFor(uint32 descriptionId, const SoundLayout &layout);
	void restartDecoders();
};

/**
 * The component of the sound handler for the release. The handlers it makes
 * give their output the sound clock of the services.
 */
MediaHandlerComponent *createSoundHandlerComponent(const MediaServices &services);

} // End of namespace QuickTimeModern

#endif
