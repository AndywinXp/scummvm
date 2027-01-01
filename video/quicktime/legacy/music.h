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


#ifndef VIDEO_QUICKTIME_LEGACY_MUSIC_H
#define VIDEO_QUICKTIME_LEGACY_MUSIC_H

#include "common/array.h"
#include "common/list.h"
#include "common/ptr.h"

#include "video/quicktime/common/music_output.h"
#include "video/quicktime/legacy/media.h"

namespace QuickTimeLegacy {

/**
 * The channels of the MIDI device that the music of a movie may use.
 *
 * The extended channels are 1 to 10 (the drums on 10), the base channels 13
 * to 16 (the drums on 16). A General MIDI device has its drums on channel 10
 * only, so the extended channels are the default.
 */
enum MusicChannelGroups {
	kMusicBaseChannels = 1,
	kMusicExtendedChannels = 2,
	kMusicBothChannels = 3
};

/**
 * The music track of a movie of QuickTime 2.01 or 2.12: the notes of its tune
 * go to a MIDI device at the time that the movie reaches them.
 *
 * A sample of the track is a stream of 32 bit events (rests, notes, control
 * changes); the sample description starts with the events that give each part
 * of the tune its instrument. The player reads the events two seconds of
 * movie time ahead of the movie, turns them into MIDI messages with the time
 * they are due, and sends each message when the clock reaches it. A part of
 * the tune plays on a channel of the device that is taken for its instrument
 * and keeps it until the device is reset. The track plays forward only.
 *
 * The device is opened (its volume is set) when the movie starts
 * to play, and released when the movie stops, goes backwards, is made
 * inactive or has its volume set to 0 or less. The messages that are due are
 * sent by update(), which every task of the movie runs, and by pump(), for a
 * host that wants them sent between two tasks. Both must be called by the
 * thread that runs the tasks.
 */
class MusicMedia : public MediaPlayer {
public:
	/**
	 * @param output  Where the messages go; it must outlive the player. With
	 *                none the player runs and sends nothing.
	 */
	MusicMedia(MediaHost &host, const QuickTime::MovieInfo &movie, const QuickTime::TrackInfo &track, QuickTime::MusicOutput *output);
	~MusicMedia() override;

	/**
	 * Whether the track has the atoms and the sample description that it needs
	 * to be played.
	 */
	bool usable() const { return _usable; }

	PlayerKind kind() const override { return kPlayerMusic; }
	OSType mediaType() const override;
	bool enabled() const override { return _trackEnabled; }
	void setEnabled(bool enabled) override;
	void setActive(bool active) override;
	void restart(TimeValue time) override;
	void setRate(Fixed rate) override;
	ComponentResult preroll(TimeValue time, Fixed rate) override;
	void update() override;
	void setActiveSegment(TimeValue start, TimeValue end) override;
	void setVolume(int16 volume) override;
	int32 status() const override;

	/**
	 * Send the messages that are due at the clock reading of the host.
	 *
	 * A host that calls this between two tasks gets the notes at the time
	 * they are due and not at the next task.
	 */
	void pump();

	/**
	 * The clock reading at which the next message may be due, 0 when none is
	 * waiting.
	 */
	uint32 nextWake() const;

	/**
	 * Choose the channels of the device that the music uses; the default is the
	 * extended ones.
	 */
	void setChannelGroups(MusicChannelGroups groups) { _channelGroups = groups; }

	/** The player sends to this output and deletes it with itself. */
	void ownOutput(QuickTime::MusicOutput *output) { _ownedOutput.reset(output); }

	/** The device is open: the movie plays and the track has a volume. */
	bool deviceOpen() const { return _deviceOpen; }

	/** The messages that wait to be sent. */
	uint queuedMessages() const;

private:
	// A sample of the track, with the place of its data. Times are in media time units.
	struct Sample {
		int32 startTime;
		int32 duration;
		int32 fileOffset;
		int32 dataSize;
		int32 preloaded;  // The offset of the data in the preload buffer, -1 when it is read from the file.
	};

	// An edit of the track, with the movie time that it starts at.
	struct Edit {
		int32 start;
		int32 duration;
		int32 mediaTime;
		Fixed mediaRate;
	};

	// A message that waits for its time: the entry sorts by time, equal times keep the order of
	// arrival.
	struct Scheduled {
		uint32 time;
		uint32 message;
	};

	enum {
		kRingSize = 4000,
		kParts = 4096,
		kInstruments = 256,
		kChannels = 16
	};

	MediaHost &_host;
	QuickTime::MusicOutput *_out;
	Common::ScopedPtr<QuickTime::MusicOutput> _ownedOutput;
	bool _usable;

	Common::Array<Sample> _samples;
	Common::Array<byte> _preload;
	Common::Array<Edit> _edits;
	Common::Array<uint32> _sampleData;  // The events of the sample that is read, as host numbers.
	int _currentSample;                 // The index of the sample in _sampleData, -1 for none.
	int _eventPos;                      // The event that is read in _sampleData, -1 before the first read.

	int16 _trackVolume;
	uint32 _deviceVolume;
	Fixed _trackRate;
	bool _trackEnabled;
	bool _trackActive;
	bool _deviceOpen;
	uint32 _mediaTimeScale;
	uint32 _movieTimeScale;
	int32 _startOfActiveSegment;
	int32 _endOfActiveSegment;
	uint32 _trackDuration;      // Movie time units.
	int32 _totalMediaDuration;
	Fixed _mediaToMovieScale;   // Media time units to movie time units, 16.16.
	int32 _currentEditStart;
	int32 _editDuration;
	int32 _editMediaTime;
	Fixed _editMediaRate;       // The reciprocal of the rate of the edit when it is not 1.
	uint32 _noteLimit;          // The clock reading at which the edit that is read ends.
	int32 _currentMediaTime;
	uint32 _soundSchedulingTime;
	uint32 _currentEditAbsoluteTime;
	uint32 _lookAhead;          // How far ahead of the movie time events are read: twice the movie time scale.
	MusicChannelGroups _channelGroups;
	uint16 _language;
	byte _instrumentMap[kParts];                // Part to instrument: 0 to 127 melodic, 128 and above drum kits.
	byte _extendedChannelMap[kInstruments];     // Instrument to channel, 0xFF for none.
	byte _baseChannelMap[kInstruments];
	byte _channelInstrument[kChannels];         // The instrument that each channel plays, 0xFF when it is free.
	uint32 _channelNoteOffTime[kChannels];      // The clock reading at which the last note of a channel ends.

	Common::List<Scheduled> _schedule;
	uint32 _ring[kRingSize];                    // Messages that are ready to be sent, and the time markers between them.
	uint _ringRead;
	uint _ringWrite;
	bool _alarmSet;                             // The next delivery is waiting for a clock reading.
	bool _alarmArmed;
	uint32 _alarmTime;

	bool load(const QuickTime::MovieInfo &movie, const QuickTime::TrackInfo &track);
	void loadEdits(const QuickTime::TrackInfo &track);
	bool loadSamples(const QuickTime::TrackInfo &track);
	void loadInstruments(const QuickTime::SampleDescription &description);
	void preloadSamples(const QuickTime::TrackInfo &track);
	bool readSampleData(const Sample &sample, byte *bytes);

	uint32 now() const;
	bool playing() const;
	bool openDevice();
	void closeDevice();
	void resetDevice();
	void setMasterVolume(uint32 stereo);
	void setDeviceVolume(int16 volume);
	void send(uint32 message);
	void resetChannels();
	void dropQueuedMessages();
	void clearSchedule();

	void updateCurrentEdit(uint32 clock);
	bool loadSample(int index);
	bool advanceToNextSample();
	bool seekToTime(int32 movieTime);
	void queueMessage(uint32 time, uint32 message);
	void moveToRing(uint32 schedulingTime);
	int findFreeChannel(int first, int last, uint32 time) const;
	int allocateExtendedChannel(uint32 time, uint8 instrument);
	int allocateBaseChannel(uint32 time, uint8 instrument);
	void playNote(uint32 time, uint32 endTime, int part, int note, int velocity);
	void sendControlChange(uint32 time, int part, int controller, int high, int low);
	void sendPitchBend(uint32 time, int part, int high, int low);
	uint32 scaledEventDuration(int32 delta) const;
	void processNoteEvent(uint32 first, uint32 second, uint32 time);
	void processCompressedNoteEvent(uint32 word, uint32 time);
	uint32 processRestEvent(uint32 word, uint32 time);
	void processImmediateControlEvent(uint32 word, uint32 time);
	void processControlChangeEvent(uint32 first, uint32 second, uint32 time);
	void processEventsUntilTime(int32 movieRelativeTime);
	void updateScheduler();
	void sendMessages(uint32 clock);
	void armAlarm(uint32 clock);
	void cancelAlarm();
};

/**
 * Build the player of a music track.
 *
 * @param output  Where the messages go, 0 for none.
 * @return the player, or 0 when the track lacks the atoms that it needs
 */
MediaPlayer *createMusicMedia(MediaHost &host, const QuickTime::MovieInfo &movie, const QuickTime::TrackInfo &track, QuickTime::MusicOutput *output);

} // End of namespace QuickTimeLegacy

#endif
