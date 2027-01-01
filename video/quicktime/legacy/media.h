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

#ifndef VIDEO_QUICKTIME_LEGACY_MEDIA_H
#define VIDEO_QUICKTIME_LEGACY_MEDIA_H

#include "common/rect.h"
#include "common/stream.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/legacy/fixmath.h"
#include "video/quicktime/legacy/output.h"
#include "video/quicktime/legacy/timebase.h"
#include "video/quicktime/runtime.h"

namespace QuickTimeLegacy {

class DataReader;

using QuickTime::Clock;
using QuickTime::ComponentResult;
using QuickTime::Fixed;
using QuickTime::Options;
using QuickTime::OSType;
using QuickTime::Version;
using QuickTime::TimeScale;
using QuickTime::TimeValue;

/**
 * The kinds of player that a legacy movie holds.
 *
 * A movie has one track of each kind (the loader keeps the best one), except
 * for sound, which has a list in 2.x and one track in 1.1. The values follow
 * the track list of the toolbox: video, MPEG, music, text, sound, sprite.
 * Text, sprite, music and MPEG plug in through createMediaPlayer() without
 * any change to the movie.
 */
enum PlayerKind {
	kPlayerVideo,
	kPlayerMpeg,
	kPlayerMusic,
	kPlayerText,
	kPlayerSound,
	kPlayerSprite,
	kPlayerKindCount
};

/**
 * The movie operations in which several players take part.
 *
 * Each has its own order of players, copied from the original: see
 * playerSteps().
 */
enum MovieOperation {
	kOpTask,          // MoviesTask: the last kinds draw over the first.
	kOpSetActive,     // SetMovieActive.
	kOpRestart,       // The clock restarts: the sound sees the new base, not yet the correction.
	kOpPreroll,       // PrerollMovie: stops at the first error.
	kOpVolume,        // SetMovieVolume.
	kOpActiveSegment, // SetMovieActiveSegment.
	kOpPlayHints,     // SetMoviePlayHints.
	kOpStatus,        // GetMovieStatus: the first answer that is not zero wins.
	kOpDataSize,      // GetMovieDataSize: the answers add up.
	kOpInvalidate,    // UpdateMovie.
	kOpCount
};

struct PlayerStep {
	PlayerKind kind;
	bool firstEnabledOnly; // For sound: only the first enabled track takes part, otherwise all of them.
};

/**
 * The hints of SetMoviePlayHints that the movie itself looks at.
 *
 * The scrub bit depends on the release: 2 in 1.1 and 2.01, 1 from 2.12 on.
 */
enum PlayHint {
	kPlayHintLoop = 2 // 2.12: the movie loops, so that a rate change needs no preroll.
};

/**
 * Return the players of an operation in the order of the original.
 *
 * A release only removes the kinds that it does not have.
 *
 * @param count      Receives the number of steps.
 */
const PlayerStep *playerSteps(MovieOperation operation, uint &count);

/**
 * The state of the movie as a player sees it in one call.
 *
 * Times are in movie time units, the clock is in milliseconds. Inside a task
 * the clock reading is the one of the task() call, the same for every player;
 * outside a task it is the live reading.
 */
struct PlayState {
	uint32 now;          // The clock reading.
	TimeValue movieTime; // The movie time at now, clipped to the active segment.
	Fixed rate;          // 0 when stopped, negative backwards.
	TimeScale timeScale;
	TimeValue duration;
	TimeValue activeStart;
	TimeValue activeEnd;
	uint32 playHints;
	bool active;         // SetMovieActive: an inactive movie is not updated.

	PlayState() : now(0), movieTime(0), rate(0), timeScale(0), duration(0), activeStart(0), activeEnd(0), playHints(0), active(false) {}
};

/**
 * What a player can ask of its movie.
 *
 * The movie implements it; a test implements it to run a player alone.
 * Nothing here is owned by the caller.
 */
class MediaHost {
public:
	virtual ~MediaHost() {}

	/** The release that the movie plays as. */
	virtual QuickTime::Version version() const = 0;
	virtual const Options &options() const = 0;
	virtual const FixMath &math() const = 0;

	/**
	 * The component manager of the release: the video player finds its
	 * decompressor through it.
	 */
	virtual QuickTime::ComponentManager &components() = 0;

	/**
	 * The movie data, one stream shared by all tracks: seek before every read.
	 * Only the thread that calls task() uses it.
	 */
	virtual Common::SeekableReadStream *dataStream() = 0;

	/**
	 * The reader of the data handler through which a track reads the data of its media: the
	 * reader of the movie, or the one of the file that the data reference of the track points
	 * to. A host that has no data handler answers 0 and the player reads dataStream().
	 */
	virtual DataReader *dataReader(const QuickTime::TrackInfo &track) { return nullptr; }

	/** The picture of the movie box. */
	virtual MovieOutput &output() = 0;

	/**
	 * The live clock, injected or the system one.
	 *
	 * playState().now is the reading of the current task and does not advance
	 * during it.
	 */
	virtual Clock &timeSource() = 0;
	virtual PlayState playState() const = 0;
	virtual const MovieTimeBase &timeBase() const = 0;

	/**
	 * SetMovieError of the original: the movie records the error, and the
	 * runtime its sticky copy.
	 */
	virtual void setError(int32 error) = 0;

	/**
	 * Gives the sound a turn: the picture asks for it after each sample it
	 * decodes on the way to the wanted one. 1.1 gives none.
	 */
	virtual void updateSound() {}
};

/**
 * The player of one track: what to do at each point of its life.
 *
 * The calls come from LegacyMovie and LegacyScheduler on the thread of the
 * host, in the order of playerSteps(). A player reads the movie only through
 * its MediaHost. It is owned by the LegacyTrack that holds it.
 */
class MediaPlayer {
public:
	virtual ~MediaPlayer() {}

	virtual PlayerKind kind() const = 0;

	/**
	 * The media type of the track: 'vide', 'soun', 'text', 'sprt', 'musi' or
	 * 'MPEG'.
	 */
	virtual OSType mediaType() const = 0;

	/**
	 * The enabled flag of the track (SetTrackEnabled).
	 *
	 * For sound it decides which track owns the output.
	 */
	virtual bool enabled() const { return true; }
	virtual void setEnabled(bool enabled) {}

	virtual void setActive(bool active) = 0;

	/**
	 * The movie clock restarts at @p time: SetMovieTime, a rate change or a
	 * change of the active segment. The host state already holds the new base.
	 */
	virtual void restart(TimeValue time) = 0;

	/**
	 * SetMovieRate, called before the movie stores the new rate: playState()
	 * still holds the old one. The order of the calls is that of
	 * LegacyScheduler::setRate().
	 */
	virtual void setRate(Fixed rate) = 0;

	/**
	 * PrerollMovie: prepare to play from @p time at @p rate.
	 *
	 * @return kNoErr when the track is prepared.
	 */
	virtual ComponentResult preroll(TimeValue time, Fixed rate) = 0;

	/**
	 * MoviesTask: the part of this kind.
	 *
	 * It gives the same result for the same state and clock reading. An error
	 * goes to host.setError(); the movie goes on.
	 */
	virtual void update() = 0;

	/**
	 * Drop what was prepared ahead (queued sound, a decoded frame that is not
	 * shown yet) because the movie closes or the track is disabled.
	 */
	virtual void flush() {}

	virtual void setActiveSegment(TimeValue start, TimeValue end) {}
	virtual void setPlayHints(uint32 flags, uint32 mask) {}

	/** The volume is 8.8 and the movie clamps it to [-256, 256]. */
	virtual void setVolume(int16 volume) {}

	/**
	 * UpdateMovie: draw again at the next update even if the sample did not
	 * change.
	 */
	virtual void invalidate() {}

	/**
	 * The movie time was read and found at or before the start of the active
	 * segment (GetMovieTime of the original does this for every caller).
	 *
	 * A video track forgets the key frame whose rendering failed, so that it
	 * is tried again.
	 */
	virtual void movieTimeAtStart() {}

	virtual int32 status() const { return QuickTime::kNoErr; }

	/** GetMovieDataSize: the bytes of the media in the range [start, end]. */
	virtual int32 dataSize(TimeValue start, TimeValue end) const { return 0; }

	/**
	 * The movie time of the next sample boundary in the playing direction, for
	 * the alarm of the movie.
	 *
	 * @return false when there is none (only video has one).
	 */
	virtual bool nextBoundary(TimeValue &time, bool forward) const { return false; }

	/**
	 * Visual kinds: the box of the track in movie coordinates.
	 *
	 * SetMovieBox moves every visual track in proportion to its place.
	 */
	virtual bool isVisual() const { return false; }
	virtual Common::Rect box() const { return Common::Rect(); }
	virtual void setBox(const Common::Rect &box) {}
};

/**
 * Return the player kind of a media kind of the atoms.
 *
 * @return kPlayerKindCount for a kind that this release does not have: the
 *         track is ignored.
 */
PlayerKind playerKindOf(QuickTime::MediaKind kind, Version version);

/**
 * Build the player of a track.
 *
 * The host, @p movie and @p track outlive the player.
 *
 * @return 0 for a kind that has no player or that the release does not have.
 */
MediaPlayer *createMediaPlayer(PlayerKind kind, MediaHost &host, const QuickTime::MovieInfo &movie, const QuickTime::TrackInfo &track);

} // End of namespace QuickTimeLegacy

#endif
