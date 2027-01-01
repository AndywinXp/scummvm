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

#ifndef VIDEO_QUICKTIME_LEGACY_SOUND_H
#define VIDEO_QUICKTIME_LEGACY_SOUND_H

#include "audio/audiostream.h"
#include "common/array.h"
#include "common/list.h"
#include "common/mutex.h"
#include "common/ptr.h"
#include "common/stream.h"

#include "video/quicktime/common/timemap.h"
#include "video/quicktime/legacy/media.h"
#include "video/quicktime/legacy/sound_convert.h"
#include "video/quicktime/legacy/sound_device.h"
#include "video/quicktime/legacy/sound_ima4.h"

namespace QuickTimeLegacy {

class SoundMedia;

/**
 * The format of the output of a sound track, as the output device of the
 * original would have been opened.
 */
struct SoundOutputFormat {
	uint32 rate;     // frames a second after the rounding of the device
	uint8 channels;  // 1 or 2
	uint8 bits;      // 8 (unsigned) or 16 (signed, little endian)

	SoundOutputFormat() : rate(0), channels(0), bits(0) {}
};

/**
 * What the mixer pulls: the output of one sound track as 16 bit signed
 * samples.
 *
 * A movie shows the stream of its first enabled sound track, so enabling
 * another track changes the stream (hosts ask Movie::audioStream() again).
 * Owned by its SoundMedia; readBuffer() runs on the audio thread.
 *
 * endOfData() is an underrun: nothing can be read now (the movie is stopped,
 * the sound ran dry or reached an end), the mixer keeps the stream and asks
 * again. The device of the original stays open for as long as its movie does
 * and plays again whenever the rate changes, so endOfStream() ends the
 * stream only when the movie is closed: a host that gave the stream to the
 * mixer once keeps the sound after the movie reached its end or its start.
 */
class SoundStream : public Audio::AudioStream {
public:
	explicit SoundStream(SoundMedia &media);

	int readBuffer(int16 *buffer, const int numSamples) override;
	bool isStereo() const override;
	int getRate() const override;
	bool endOfData() const override;
	bool endOfStream() const override;

private:
	SoundMedia &_media;
};

/**
 * A sound track of a legacy movie, with the sound model of the original.
 *
 * The output is built the way the wave output of the release was fed, so
 * that the PCM equals what the original handed to its device. update()
 * prepares pieces ahead (a piece is the data of one edit segment inside one
 * chunk): each is decoded, converted, reversed if the track plays backwards
 * and resampled from the sample rate to the device rate, then appended to
 * the output queue. restart(), setRate() and a change of the active
 * segment discard what was queued and start again at the movie time.
 *
 * The audio thread drains the queue (readOutput()). The movie clock stays
 * the clock of the host. The automatic rate adjustment of 2.12 moves the
 * device rate estimate, and with it the ratio of the pieces prepared
 * afterwards, only from the positions that a consumer reports with
 * noteConsumed(). Owned by its LegacyTrack; of several sound tracks the
 * enabled one owns the output.
 */
class SoundMedia : public MediaPlayer {
public:
	SoundMedia(MediaHost &host, const QuickTime::MovieInfo &movie, const QuickTime::TrackInfo &track);
	~SoundMedia() override;

	PlayerKind kind() const override { return kPlayerSound; }
	OSType mediaType() const override;
	bool enabled() const override { return _enabled; }
	void setEnabled(bool enabled) override;
	void setActive(bool active) override;
	void restart(TimeValue time) override;
	void setRate(Fixed rate) override;
	ComponentResult preroll(TimeValue time, Fixed rate) override;
	void update() override;
	void flush() override;
	void setActiveSegment(TimeValue start, TimeValue end) override;
	void setPlayHints(uint32 flags, uint32 mask) override;
	void setVolume(int16 volume) override;
	int32 status() const override;
	int32 dataSize(TimeValue start, TimeValue end) const override;

	/**
	 * Whether the release can play the track: its sample format is one it
	 * plays, with 1 or 2 channels of 8 or 16 bits, and a rate. A track that
	 * cannot be played makes no player.
	 */
	bool usable() const { return _usable; }

	/**
	 * The next sound track of the movie; the movie links them in track order.
	 */
	SoundMedia *next() const { return _next; }
	void setNext(SoundMedia *next);

	/**
	 * The format of the output of the track: the device format of the sample
	 * description, known before the output is opened.
	 */
	const SoundOutputFormat &outputFormat() const { return _format; }

	/**
	 * Takes bytes of the queued output in the device format; safe against
	 * update() on the other thread.
	 *
	 * @param size    Bytes wanted.
	 * @return        Bytes delivered.
	 */
	uint32 readOutput(byte *buffer, uint32 size);

	/** Bytes the mixer can take now. */
	uint32 queuedBytes() const;

	/**
	 * The gain that the output device gives to what it plays, from 0 to 65535
	 * (the original sets the volume of its wave device from the volume of the
	 * movie): the stream applies it to what it hands to the mixer.
	 */
	uint32 outputGain() const;

	/**
	 * True when the track was closed with its movie.
	 */
	bool finished() const;

	/** The mixer's view of the track, owned by the track. */
	Audio::AudioStream *stream() { return _stream.get(); }

	/**
	 * A tap for tests and the comparison with the original: every byte
	 * appended to the queue is also written to `capture`, even if it is
	 * discarded later. The tap is flushed whenever the queue is reset.
	 */
	void setCapture(Common::WriteStream *capture);

	/**
	 * Records what the device played at a given time, for the automatic rate
	 * adjustment of 2.12. The adjustment compares the bytes that the device has
	 * played with the clock, as the original does with the position of its wave
	 * device; what a mixer pulls through readOutput() is not that position (it
	 * comes in blocks, ahead of the sound that is heard), so the pulls are not
	 * counted and the rate stays where the device was opened unless a consumer
	 * that knows the position of its device reports it here. It touches nothing
	 * but the counters of the output.
	 *
	 * @param frames   Frames played since the last call.
	 * @param clockMs  The clock of the host when they were played.
	 */
	void noteConsumed(uint32 frames, uint32 clockMs);

	uint pieceCount() const { return _pieces.size(); }

	/**
	 * GetMediaSample and GetMediaSampleInfo: the frames of the piece of the track that a time is in,
	 * from that time to the end of the piece.
	 *
	 * @param time      In frames of the sound, the time scale of the media
	 * @param withData  Read the bytes too; a piece of silence is filled with the silence of its format
	 * @return kNoErr, or the error that the call records
	 */
	ComponentResult mediaSample(int32 time, bool withData, QuickTime::MediaSample &out);

	/**
	 * Whether the track is playing: it is active, the volume of the movie is above 0 and the
	 * output is open. 1.1 does not let its data handler read ahead while the sound plays.
	 */
	bool isPlaying() const { return _active && _volume > 0 && _outputOpen; }

	/** The output is open: the track holds the device. */
	bool outputOpen() const { return _outputOpen; }

	/** The output is held back until its first pieces are written (2.12). */
	bool outputPaused() const { return _paused; }

	/** How many times the output was released after being held back (2.12). */
	uint32 outputReleases() const { return _releases; }

	/**
	 * The device rate the next pieces are resampled to, 16.16 (2.12); 0 for the
	 * other releases.
	 */
	Fixed deviceRate16() const { return _device16; }

	/** The loop play hint was set (2.12). */
	bool wantsLoop() const { return _wantsLoop; }

	/**
	 * How far ahead of the movie time the track prepares its pieces, in the time
	 * scale of the movie.
	 */
	TimeValue preloadTime() const { return _preload; }

	/**
	 * Pieces written to the output that the mixer has not finished, -1 after a
	 * reset.
	 */
	int chunksOutstanding() const;

	/**
	 * The ratio of output frames to frames of the data for the next piece,
	 * 8.24.
	 */
	int32 convertedRate() const { return _convertedRate; }

private:
	enum DataKind {
		kDataRaw,    // PCM as it is, 8 bit unsigned or 16 bit
		kDataLittle, // PCM that is little endian already, as the sound of an AVI file is
		kDataTwos,   // signed PCM, big endian for 16 bit
		kDataIma4    // 'ima4' packets
	};

	/** A piece that is decoded and waits for the output. */
	struct Prepared {
		Common::Array<byte> data;  // in the output format
		uint32 skip;               // bytes at the start that have already played
		TimeValue start;           // movie time the piece starts at
		int32 frames;              // frames of the piece after the converters
		bool emptied;              // dropping left no frame: the original drops again when it writes the piece
		bool convertFrame;         // the conversion that the piece gets when it is written after all
		ConvertFlags convert;

		Prepared() : skip(0), start(0), frames(0), emptied(false), convertFrame(false) {}
	};

	// the track
	bool _usable;
	QuickTime::AudioFormat _audio;
	Common::Array<QuickTime::AudioPiece> _pieces;
	uint16 _bits;
	uint32 _sampleRate16;
	DataKind _dataKind;
	const QuickTime::TrackInfo &_trackInfo;
	TimeValue _trackDuration;
	SoundOutputFormat _format;
	TimeValue _preload;

	// the movie
	MediaHost &_host;
	QuickTime::Version _version;
	SoundMedia *_next;
	SoundMedia *_previous;

	// control
	bool _enabled;
	bool _active;
	bool _forward;
	bool _closed;
	bool _wantsLoop;
	bool _paused;
	uint32 _releases;
	int16 _volume;
	Fixed _rate;
	TimeValue _activeStart;
	TimeValue _activeEnd;
	bool _prerollDone;
	TimeValue _prerolledTime;
	TimeValue _prerollMovieTime;
	Fixed _prerollRate;

	// position in the pieces
	int32 _currentPiece;
	TimeValue _currentPieceTime;
	int32 _elapsedFrames;

	// rates
	bool _outputOpen;
	int32 _ratio;
	int32 _absRatio;
	Fixed _device16;
	Fixed _pieceRate;
	int32 _convertedRate;
	ResampleState _resample;
	Ima4Decoder _ima4;
	RateAdjuster _adjuster;

	// the output: prepared pieces wait in _prepared, written ones in _queue
	Common::List<Prepared> _prepared;
	mutable Common::Mutex _lock;
	Common::Array<byte> _queue;
	uint32 _queueStart;
	Common::List<uint64> _pieceEnds;
	uint64 _queuedTotal;
	uint64 _takenTotal;
	int _chunks;
	int _lostHeaders; // pieces whose data could not be read: their header never comes back to the pool
	int64 _lowestRead; // first byte of the lowest block of the file that the pieces have read into the read cache
	uint32 _playedBytes;
	uint32 _noteClock;
	bool _noted;
	Common::WriteStream *_capture;
	Common::ScopedPtr<SoundStream> _stream;

	bool validate(const QuickTime::MovieInfo &movie, const QuickTime::TrackInfo &track);

	// What 1.1 tells the data handler about the reads it will make (the other releases tell it
	// nothing)
	void primeCache();
	void cacheHint();
	void cacheControl(int32 remaining);
	TimeValue computePreload() const;

	/**
	 * A movie with a picture and sound of 5 seconds or more reads its sound ahead
	 * by an amount that comes from the layout of the data in the file (see
	 * QuickTime::audioPreloadAmount()); it replaces the amount of the track.
	 */
	void adoptMoviePreload(const QuickTime::MovieInfo &movie, const QuickTime::TrackInfo &track);

	bool openOutput();
	bool deviceBusy() const;
	void closeOutput();
	void flushDevice();
	void dropPrepared();
	void pause();
	void keepVolume(int16 volume);
	void unpause();
	void notePlayed(uint32 bytes, uint32 clockMs);
	bool playable() const;
	void startOutput();
	void openAndStart();

	void setActive2(bool active);
	void setActive1(bool active);
	void restart2(TimeValue time);
	void restart1(TimeValue time);
	void setRate2(Fixed rate);
	void setRate1(Fixed rate);
	ComponentResult preroll2(TimeValue time, Fixed rate);
	ComponentResult preroll1(TimeValue time, Fixed rate);
	void setVolume2(int16 volume);
	void setVolume1(int16 volume);

	TimeValue soundTime() const;
	int32 framesInto(TimeValue elapsed) const;
	void reposition(TimeValue time);
	void setupForPlayback();
	void fetch();
	void fetchPieces();
	bool headerFree() const;
	void movePiece();
	bool makePiece(const QuickTime::AudioPiece &piece, Prepared &out);
	void updatePieceRate();
	void updateAbsoluteRate();
	uint32 alignedSkip(uint32 skip, uint32 size, uint32 sizeBefore) const;
	void send();
	void writeToOutput();
	bool dropAgain(Prepared &piece);
	void adjustRate();
	void append(const byte *data, uint32 size);
};

/**
 * The player of a sound track, or 0 when the track cannot be built (a format
 * the release does not play, an inconsistent atom).
 */
MediaPlayer *createSoundMedia(MediaHost &host, const QuickTime::MovieInfo &movie, const QuickTime::TrackInfo &track);

} // End of namespace QuickTimeLegacy

#endif
