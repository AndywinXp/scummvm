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

#ifndef VIDEO_QUICKTIME_MODERN_MUSIC_H
#define VIDEO_QUICKTIME_MODERN_MUSIC_H

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/music_gm.h"
#include "video/quicktime/modern/music_output.h"
#include "video/quicktime/modern/music_synth.h"
#include "video/quicktime/modern/music_tune.h"

namespace QuickTimeModern {

static const QuickTime::OSType kMusicMediaType = MKTAG('m', 'u', 's', 'i');

/**
 * The music media handler, {'mhlr', 'musi', 'appl'}: plays the notes of a music
 * track on a music device: the software synthesizer or a General MIDI device.
 *
 * The samples of a music track are tunes, streams of events of the QuickTime
 * Music Architecture; the sample description holds the header of the tune, which
 * says which instruments it uses. The handler cuts the track at its edits and
 * at the starts of its samples into segments, and queues the segments that come
 * next to a tune player for each sample description: the one of the sample's
 * description plays the tune from the position that the movie time maps to, the
 * others play silence. A tune player is given the time that goes by in the movie
 * and sends what is due to the device.
 *
 * Without a device the track is silent and costs nothing. A host that has a MIDI
 * driver registers a MusicHandlerComponent with an output as the default
 * component of the media type.
 *
 * The track plays forward only: a movie that runs backward is silent.
 */
class MusicMediaHandler : public GenericMediaHandler {
public:
	/** One piece of the track: what plays in a stretch of the movie. */
	struct Segment {
		QuickTime::TimeValue movieStart;       // Movie time scale.
		QuickTime::TimeValue movieDuration;
		QuickTime::TimeValue mediaStart;       // Media time scale: where the piece starts and ends.
		QuickTime::TimeValue mediaEnd;
		QuickTime::TimeValue mediaEditEnd;     // Where the edit that the piece belongs to ends.
		QuickTime::TimeValue mediaEditStart;
		QuickTime::TimeValue tuneTime;         // The media time of the sample that holds the tune, -1 for silence.
		QuickTime::TimeValue tuneDuration;     // The duration of that sample.
		uint32 sampleDescription;              // Counted from 1.
		QuickTime::Fixed rate;
		uint32 queueFlags;
		bool queued;
	};

	/** @param device  The device; 0 for none. */
	explicit MusicMediaHandler(const Common::SharedPtr<MusicDevice> &device);
	~MusicMediaHandler() override;

	QuickTime::OSType mediaType() const override { return kMusicMediaType; }
	QuickTime::ComponentResult initialize(MediaHost &host, const MediaInit &init) override;
	QuickTime::ComponentResult setActive(bool active) override;
	QuickTime::ComponentResult setRate(QuickTime::Fixed rate) override;
	QuickTime::ComponentResult preroll(QuickTime::TimeValue movieTime, QuickTime::Fixed rate) override;
	void timeJumped() override;
	void setActiveSegment(QuickTime::TimeValue start, QuickTime::TimeValue end) override;
	void setVolume(int16 volume) override;
	void setBalance(int16 balance) override;
	void trackEdited() override;

	/**
	 * The media has the sound characteristic ('ears'); the others as the
	 * generic handler.
	 */
	bool hasCharacteristic(QuickTime::OSType characteristic) const override;

	/**
	 * The segments that the track is cut into (they are made when they are
	 * first needed).
	 */
	const Common::Array<Segment> &segments();

	/**
	 * The tune player of a sample description, which plays the notes of the track for it. The track
	 * is prepared first, as a preroll at the time 0 and the rate 1.0 does, so that the players are
	 * made.
	 *
	 * @param sampleDescription  The description, counted from 1.
	 * @param player             Receives the player, which the handler owns; 0 for a handler that has no device.
	 * @return kNoErr, or kParamErr for a description that the track does not have
	 */
	QuickTime::ComponentResult tunePlayerFor(int32 sampleDescription, TunePlayer *&player);

protected:
	QuickTime::ComponentResult idle(QuickTime::TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) override;

private:
	struct Description {
		Common::SharedPtr<TunePlayer> player;
	};

	struct CachedTune {
		QuickTime::TimeValue time;
		Common::SharedPtr<Common::Array<byte> > data;
	};

	Common::SharedPtr<MusicDevice> _synth;
	QuickTime::TimeScale _movieScale;
	QuickTime::TimeScale _mediaScale;
	QuickTime::Fixed _rate;
	QuickTime::TimeValue _prerollWindow;
	QuickTime::Fixed _volume;
	int32 _balance;
	bool _active;
	bool _queued;
	bool _segmentsDirty;
	bool _descriptionsDirty;
	QuickTime::TimeValue _playTime;
	Common::Array<Segment> _segments;
	Common::Array<Description> _descriptions;
	Common::Array<CachedTune> _tunes;

	void buildSegments();
	int findSegmentAtTime(QuickTime::TimeValue movieTime) const;
	void invalidateSegments();
	bool refreshPlayers();
	void applyVolumeAndBalance();
	void updatePrerollWindow(QuickTime::Fixed rate);
	void stopPlayers();
	void queueFromMovieTime(QuickTime::TimeValue movieTime);
	void queueSegments(QuickTime::TimeValue movieTime);
	const Common::Array<byte> *loadTune(QuickTime::TimeValue time);
	void advancePlayers(QuickTime::TimeValue movieTime);
	QuickTime::TimeValue movieNow() const;
};

/**
 * The component of the music handler. It plays on a device: a General MIDI
 * device that sends to an output, or the one that the host chose.
 */
class MusicHandlerComponent : public MediaHandlerComponent {
public:
	/**
	 * @param output   Where the music goes, 0 for none; it must outlive the
	 *                 component and the movies that play on it.
	 * @param dispose  YES: the component deletes the output after its device.
	 */
	explicit MusicHandlerComponent(MusicOutput *output, DisposeAfterUse::Flag dispose = DisposeAfterUse::NO);

	/**
	 * @param device  Where the music goes, 0 for none; the component owns it.
	 */
	explicit MusicHandlerComponent(MusicDevice *device);

	MediaHandler *createHandler() override;

	/** The device of the component, 0 when it has none. */
	MusicDevice *device() const { return _synth.get(); }

private:
	Common::SharedPtr<MusicDevice> _synth;
};

/**
 * The component of the built-in music handler: its device is the one that
 * createMusicDevice chooses, and a track plays silently when there is none.
 *
 * @return the component; the caller registers it
 */
MediaHandlerComponent *createMusicHandlerComponent(const MediaServices &services);

} // End of namespace QuickTimeModern

#endif
