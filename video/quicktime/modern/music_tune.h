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

#ifndef VIDEO_QUICKTIME_MODERN_MUSIC_TUNE_H
#define VIDEO_QUICKTIME_MODERN_MUSIC_TUNE_H

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/types.h"

namespace QuickTimeModern {

/**
 * What a part of a tune asks of the instrument that plays it: the note request
 * of the header of the tune.
 */
struct TuneNoteRequest {
	int16 polyphony;             // The number of notes at once; a negative number asks for the default.
	uint32 synthesizerType;      // The kind of synthesizer that is wanted, 0 for any.
	uint32 instrumentNumber;     // The instrument of the synthesizer.
	uint32 gmNumber;             // The General MIDI instrument, from 16385 the drum kits.
	bool hasInstrumentName;

	TuneNoteRequest() : polyphony(0), synthesizerType(0), instrumentNumber(0), gmNumber(0), hasInstrumentName(false) {}
};

/**
 * The instrument that a tune plays on: the calls that the tune player makes on
 * the note channels it asks for (the note allocator of QuickTime).
 *
 * A channel is a number that openChannel makes up; 0 is no channel, and every
 * call on it does nothing.
 */
class TuneSink {
public:
	virtual ~TuneSink() {}

	/**
	 * Take a channel for a part.
	 *
	 * @return the channel, 0 when none can be given
	 */
	virtual uint32 openChannel(const TuneNoteRequest &request) = 0;

	virtual void closeChannel(uint32 channel) = 0;

	/**
	 * Play a note.
	 *
	 * @param pitch     The note number, or a number with 8 bits of fraction.
	 * @param velocity  0 stops the note.
	 */
	virtual void playNote(uint32 channel, uint32 pitch, uint32 velocity) = 0;

	/** Set a controller: the number of the controller and its 16 bit value. */
	virtual void setController(uint32 channel, int32 controller, int32 value) = 0;

	virtual void setInstrument(uint32 channel, uint32 instrumentNumber) = 0;

	/** Put the channel in its initial state: no sound, the controllers back. */
	virtual void resetChannel(uint32 channel) = 0;

	/** Set the volume of the channel, 1.0 is 0x10000. */
	virtual void setVolume(uint32 channel, QuickTime::Fixed volume) = 0;

	/** Set the balance of the channel, -128 left to 128 right. */
	virtual void setBalance(uint32 channel, int32 balance) = 0;

	/**
	 * Set a knob of the instrument of the channel: the number of the knob and its value. A device
	 * that has no knobs takes no notice.
	 */
	virtual void setKnob(uint32 channel, int32 knob, int32 value) {}
};

enum TunePlayFlag {
	kTuneStartNow = 1,         // Stop what plays and start the piece at once.
	kTunePlayDifference = 32,  // Look for the difference sequence of the tune before its start.
	kTunePlayConcurrent = 64   // The events of the piece do not wait for the rests that come before them.
};

/**
 * The player of a tune (the tune player of the QuickTime Music Architecture):
 * it plays the events of a tune on the channels of a sink.
 *
 * The player has no clock of its own: the host says how much time has gone by
 * and the player plays what is due, in the order of QuickTime. The events of a tune
 * are a stream of 32 bit words, big endian: notes with a duration, controllers,
 * rests that let the time pass, and a marker that ends the tune. Pieces of tunes are
 * queued, each from a position in the tune to a position, at a rate; they play one
 * after the other.
 *
 * The header of the tune comes first: it makes a part of each instrument that the tune uses and
 * a channel for it.
 */
class TunePlayer {
public:
	/** @param sink  The instrument; it must outlive the player. */
	explicit TunePlayer(TuneSink *sink);
	~TunePlayer();

	/**
	 * Read the header of a tune: the parts and the channels of the sink for them.
	 *
	 * @param data  The events of the header, which ends at its end marker.
	 * @return the number of parts, 0 when the header has none
	 */
	uint32 setHeader(const byte *data, uint32 size);

	/** Give the channels back and forget the parts. */
	void releaseParts();

	uint32 partCount() const { return _parts.size() ? _parts.size() - 1 : 0; }

	/** The channel of the sink that a part plays on, the parts counted from 1; 0 for none. */
	uint32 partChannel(uint32 part) const { return channelOf(part); }

	/**
	 * Queue a piece of a tune. A piece with the start flag stops what plays and
	 * starts at once, the others play when the ones before them are done.
	 *
	 * @param tune           The events, 0 for a piece of silence.
	 * @param rate           How fast the piece plays, 1.0 is 0x10000.
	 * @param startPosition  Where in the tune the piece starts, in its time scale.
	 * @param flags          A TunePlayFlag set.
	 * @return false when eight pieces are queued
	 */
	bool queue(const byte *tune, uint32 size, QuickTime::Fixed rate, uint32 startPosition, uint32 stopPosition, uint32 flags);

	/** Stop and forget the pieces. */
	void stop(bool resetChannels);

	/**
	 * Let time go by.
	 *
	 * @param ticks  The time that has passed in the time scale of the tunes, as it
	 *               would at the rate 1.0, in 1/65536 of a tick; the piece that
	 *               plays turns it into its own at its rate.
	 */
	void advance(int64 ticks);

	/**
	 * The time of the player: where in the tune clock the next event is due.
	 */
	QuickTime::TimeValue currentTime() const { return _currentTime; }

	uint32 queueCount() const { return _queue.size(); }

	/** The number of pieces that can still be queued. */
	uint32 queueSpots() const { return kQueueDepth - _queue.size(); }

	/** The time that the pieces have left to play, as the queue adds up. */
	QuickTime::TimeValue queueTime() const;

	/** Set the volume of all the parts, 1.0 is 0x10000. */
	void setVolume(QuickTime::Fixed volume);
	QuickTime::Fixed volume() const { return _volume; }

	/** Set the balance of the channels, -128 to 128. */
	void setBalance(int32 balance);

private:
	enum {
		kQueueDepth = 8,
		kPartNumbers = 4096,
		kSharedChannels = 17
	};

	struct Part {
		uint16 number;
		uint32 channel;           // The channel of the part, 0 when it shares one.
		uint8 sharedChannel;      // The shared channel that the part plays on, 0 for none.
		uint32 instrument;
		uint16 transpose;         // Added to the pitch of every note, 8 bits of fraction.
		QuickTime::Fixed volume;
		int32 balance;
		uint32 mixFlags;

		Part() : number(0), channel(0), sharedChannel(0), instrument(0), transpose(0), volume(0x10000), balance(0), mixFlags(0) {}
	};

	struct Piece {
		Common::SharedPtr<Common::Array<byte> > tune;
		uint32 start;
		uint32 stop;
		QuickTime::Fixed rate;
		uint32 flags;
		QuickTime::TimeValue duration;
	};

	// What the event queue holds; the key is the time and the entries of one time are in the order
	// that they were queued
	enum QueuedKind {
		kQueuedKnob = 4,
		kQueuedNoteOff = 5,
		kQueuedContinue = 6,
		kQueuedPartChange = 8,
		kQueuedStartPiece = 9,
		kQueuedEndPiece = 10
	};

	struct QueuedEvent {
		QuickTime::TimeValue key;
		uint8 kind;
		int32 subject;
		int32 value;
		int32 second;     // The value of a knob, of which value is the number.
	};

	struct Loop {
		const byte *resume;
		int32 remaining;
	};

	TuneSink *_sink;
	Common::Array<Part> _parts;           // Part 0 is not one.
	Common::Array<uint16> _partIndexByNumber;
	uint32 _sharedChannel[kSharedChannels];
	int16 _sharedOwner[kSharedChannels];
	Common::Array<Piece> _queue;
	Common::Array<QueuedEvent> _events;
	const byte *_position;
	const byte *_positionEnd;
	Loop _loops[kQueueDepth];
	int32 _loopDepth;
	QuickTime::TimeValue _currentTime;
	int64 _clock;                         // 1/65536 of a tick.
	bool _armed;
	QuickTime::Fixed _rate;                // The rate that the clock runs at, 1.0 is 0x10000.
	QuickTime::Fixed _volume;
	int32 _balance;

	void insertEvent(QuickTime::TimeValue key, uint8 kind, int32 subject, int32 value, int32 second = 0);
	uint32 channelOf(uint32 partIndex) const;
	void selectInstrument(uint32 partIndex, uint32 channel);
	void applyPartVolume(uint32 partIndex);
	void resetAllChannels();
	void pump();
	void advanceStep(int64 ticks);
	void callback();
	int32 dispatchQueued();
	int32 startPiece();
	int32 prescan(const byte *&position, const byte *end, QuickTime::TimeValue startPosition, QuickTime::TimeValue stopPosition, bool difference);
	int32 scheduleEvents(QuickTime::TimeValue time, const byte *&position, const byte *end, QuickTime::TimeValue windowStart, QuickTime::TimeValue windowEnd);
};

/**
 * The size in bytes of a tune whose length is not given: its events up to and with the end marker.
 * A tune that has no end marker within the limit ends at its last whole event.
 *
 * @param limit  The most bytes that are looked at.
 */
uint32 tuneSize(const byte *tune, uint32 limit);

} // End of namespace QuickTimeModern

#endif
