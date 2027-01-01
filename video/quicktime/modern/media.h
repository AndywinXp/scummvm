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

#ifndef VIDEO_QUICKTIME_MODERN_MEDIA_H
#define VIDEO_QUICKTIME_MODERN_MEDIA_H

#include "common/array.h"
#include "common/rect.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/component.h"
#include "video/quicktime/modern/capabilities.h"
#include "video/quicktime/modern/compositor.h"
#include "video/quicktime/modern/edits.h"
#include "video/quicktime/modern/icm.h"
#include "video/quicktime/modern/samples.h"
#include "video/quicktime/modern/timebase.h"
#include "video/quicktime/runtime.h"

namespace QuickTimeModern {

class MediaHandler;

/**
 * The type of the media handler components ('mhlr'); the subtype is the media
 * type.
 */
static const QuickTime::OSType kMediaHandlerComponentType = MKTAG('m', 'h', 'l', 'r');

/**
 * What a media handler says it can do (SetHandlerCapabilities of the SDK).
 * The generic handler decides from them whether a track needs an offscreen
 * layer and a composition.
 */
enum HandlerCapability {
	kHandlerHasSpatial = 1 << 0,            // The track has a picture: bounds, a matrix and a clip.
	kHandlerCanClip = 1 << 1,
	kHandlerCanMatte = 1 << 2,              // It draws through the matte itself.
	kHandlerCanTransferMode = 1 << 3,       // It draws with the graphics mode itself.
	kHandlerNeedsBuffer = 1 << 4,           // It always needs an offscreen picture: the movie composes it.
	kHandlerNoIdle = 1 << 5,
	kHandlerNoScheduler = 1 << 6,           // Its time is not the time of the media: no sample lookup.
	kHandlerWantsTime = 1 << 7,             // It is serviced at every task, whether or not the sample changed.
	kHandlerCGrafPortOnly = 1 << 8,
	kHandlerCanSend = 1 << 9,
	kHandlerCanHandleComplexMatrix = 1 << 10, // It draws through any matrix; otherwise the compositor does.
	kHandlerWantsDestinationPixels = 1 << 11
};

/**
 * The flags a task of a media handler is given, as the movie and the generic
 * handler use the bits (the private selector 2 of the original).
 */
enum MediaTaskFlag {
	kTaskForce = 0x0008,        // Draw even if the sample is the one on show, and start the queue again.
	kTaskAtEnd = 0x0010,        // The time is at or after the end of the active segment: look one tick back.
	kTaskReportOnly = 0x0020,   // Draw nothing; say whether a frame is due (kResultDue).
	kTaskVisible = 0x0040,      // The track is not covered by opaque tracks: its pictures matter.
	kTaskSkipActions = 0x0200,  // 4.1.2: the movie has no idle actions to run.
	kTaskScreenLocked = 0x0400  // 4.1.2: nothing may be drawn to the screen.
};

enum MediaTaskResult {
	kResultDrew = 0x0001,       // A picture was drawn: the movie tells the host that it changed.
	kResultDue = 0x0004,        // A frame is due but was not drawn: an update is needed.
	kResultOwnRegion = 0x0010,  // The area drawn is the handler's own, not the region of the track.
	kResultActions = 0x0020     // There are idle actions to run.
};

/**
 * The characteristics that HasCharacteristic is asked about: a track with
 * pictures and a track with sound.
 */
static const QuickTime::OSType kVisualCharacteristic = MKTAG('e', 'y', 'e', 's');
static const QuickTime::OSType kAudioCharacteristic = MKTAG('e', 'a', 'r', 's');

/**
 * What a media handler is told when it starts (the GetMovieComplete record of
 * the original).
 */
struct MediaInit {
	QuickTime::TimeScale movieTimeScale;
	QuickTime::TimeScale mediaTimeScale;
	QuickTime::TimeValue movieDuration;
	QuickTime::TimeValue trackDuration;
	QuickTime::TimeValue mediaDuration;
	QuickTime::Fixed effectiveRate;
	int16 volume;                    // The volume of the movie times the one of the track, 8.8.
	QuickTime::Fixed width;          // The size of the track, 16.16.
	QuickTime::Fixed height;
	QuickTime::Matrix displayMatrix; // The matrix of the track times the one of the movie.

	MediaInit() : movieTimeScale(0), mediaTimeScale(0), movieDuration(0), trackDuration(0), mediaDuration(0), effectiveRate(0), volume(0), width(0), height(0) {
		memset(&displayMatrix, 0, sizeof(displayMatrix));
	}
};

/**
 * What a media handler sees of its track and its movie: everything it may
 * read or call, and nothing else. The track implements it; the handler does
 * not own it and it outlives the handler.
 */
class MediaHost {
public:
	virtual ~MediaHost() {}

	virtual QuickTime::Version version() const = 0;
	virtual const ModernCapabilities &capabilities() const = 0;
	virtual const QuickTime::Options &options() const = 0;
	virtual QuickTime::ComponentManager &components() = 0;
	virtual ImageCodecManager &icm() = 0;
	virtual Compositor &compositor() = 0;

	/** The time base of the movie: the clock of everything that plays. */
	virtual TimeBase &timeBase() = 0;

	virtual QuickTime::TimeScale movieTimeScale() const = 0;
	virtual QuickTime::TimeValue movieDuration() const = 0;

	/**
	 * The active segment of the movie; a start below 0 means the whole movie.
	 */
	virtual void activeSegment(QuickTime::TimeValue &start, QuickTime::TimeValue &end) const = 0;

	virtual const QuickTime::MovieInfo &movieInfo() const = 0;
	virtual const QuickTime::TrackInfo &trackInfo() const = 0;
	virtual SampleSource &samples() = 0;
	virtual const EditMap &edits() const = 0;

	/**
	 * Map a movie time to a media time through the edits and the active
	 * segment; -1 for a time outside the track or the segment and for an
	 * empty edit.
	 */
	virtual QuickTime::TimeValue movieToMediaTime(QuickTime::TimeValue movieTime) const = 0;

	/**
	 * The matrix of the track times the one of the movie, for the picture of
	 * the track.
	 */
	virtual const QuickTime::Matrix &displayMatrix() const = 0;

	/** The part of the movie that the track may change; 0 for no limit. */
	virtual const QuickTime::Region *displayClip() const = 0;

	virtual const GraphicsMode &graphicsMode() const = 0;
	virtual const Matte *matte() const = 0;

	/** The volume of the track times the one of the movie, 8.8. */
	virtual int16 effectiveVolume() const = 0;

	/** The balance of the track: -1.0 left to 1.0 right, 8.8. */
	virtual int16 balance() const = 0;

	/** Record an error as SetMoviesError did. */
	virtual void setError(int32 error) = 0;
};

/**
 * The protocol of a media handler: what the movie calls on the handler of
 * every track, in the typed form of the selectors of the original
 * (MediaHandlers.h and the private selectors of the toolbox).
 *
 * Every call comes from the thread of the host. The defaults answer what a
 * handler that has nothing to do would answer. A handler never calls the
 * movie but through its MediaHost.
 *
 * The calls, in the order of a movie's life:
 *  - initialize(): once, with the movie and the track in place;
 *  - setActive(), setRate(), preroll() and timeJumped(): when the movie
 *    starts, stops, changes rate or is set to another time;
 *  - displayStateChanged(), setPlayHints(), setActiveSegment(), setVolume(),
 *    trackEdited(): when the thing they name changes;
 *  - task(): at every task of the movie, with the movie time; the handler
 *    draws or produces what the time asks for.
 */
class MediaHandler {
public:
	virtual ~MediaHandler() {}

	/** The media type that the handler plays ('vide', 'soun', ...). */
	virtual QuickTime::OSType mediaType() const = 0;

	/**
	 * Start the handler (MediaInitialize).
	 *
	 * @return kNoErr, or an error that disables the track
	 */
	virtual QuickTime::ComponentResult initialize(MediaHost &host, const MediaInit &init) = 0;

	/**
	 * The movie became active or inactive (SetActive): prime or drop what is
	 * prepared.
	 */
	virtual QuickTime::ComponentResult setActive(bool active) { return QuickTime::kNoErr; }

	/**
	 * The effective rate of the movie changed (SetRate), called from its rate
	 * callback.
	 */
	virtual QuickTime::ComponentResult setRate(QuickTime::Fixed rate) { return QuickTime::kNoErr; }

	/** Prepare to play from a movie time at a rate (Preroll). */
	virtual QuickTime::ComponentResult preroll(QuickTime::TimeValue movieTime, QuickTime::Fixed rate) { return QuickTime::kNoErr; }

	/**
	 * The time of the movie was set: what was prepared for the old time is
	 * stale.
	 */
	virtual void timeJumped() {}

	/**
	 * The active segment changed (SetActiveSegment); a start below 0 is the
	 * whole movie.
	 */
	virtual void setActiveSegment(QuickTime::TimeValue start, QuickTime::TimeValue end) {}

	/**
	 * The play hints of the movie changed (SetHints): the hints and the mask
	 * that was given.
	 */
	virtual void setPlayHints(uint32 hints, uint32 mask) {}

	/**
	 * The volume of the track times the one of the movie changed, 8.8
	 * (SetVolume).
	 */
	virtual void setVolume(int16 volume) {}

	/** The balance of the track changed, 8.8 (SetSoundBalance). */
	virtual void setBalance(int16 balance) {}

	/** The matrix or the clip of the track changed (SetMatrix, SetClip). */
	virtual void displayStateChanged(bool matrix, bool clip) {}

	/** The graphics mode of the track changed (SetGraphicsMode). */
	virtual void graphicsModeChanged() {}

	/**
	 * The edit list of the track changed (TrackEdited): the caches of times are
	 * stale.
	 */
	virtual void trackEdited() {}

	/**
	 * The task of the handler (the private selector 2 of the toolbox): make
	 * the media show what the movie time asks for.
	 *
	 * @param flags      MediaTaskFlag bits.
	 * @param result     Receives MediaTaskResult bits.
	 */
	virtual QuickTime::ComponentResult task(uint32 flags, QuickTime::TimeValue movieTime, uint32 &result) = 0;

	/**
	 * Draw the media again at a time whatever was cached (the private selector
	 * 3, ForceUpdate), as UpdateMovie and a new destination ask.
	 */
	virtual QuickTime::ComponentResult forceUpdate(QuickTime::TimeValue mediaTime, QuickTime::TimeValue movieTime) { return QuickTime::kNoErr; }

	/**
	 * Whether the pictures of the track hide what is below them (GetTrackOpaque).
	 *
	 * @param usesComposite   Receives whether the handler composes by itself.
	 */
	virtual void getTrackOpaque(bool &opaque, bool &usesComposite) const {
		opaque = true;
		usesComposite = false;
	}

	/**
	 * The movie time of the next change the handler wants a task for, -1 when
	 * it wants none besides the edit boundaries (GetNextTaskTime, selector 66).
	 */
	virtual QuickTime::TimeValue nextTaskTime() const { return -1; }

	/**
	 * Find the next interesting time of the media (GetNextInterestingTime).
	 *
	 * @param flags     The nextTime... flags of the call.
	 * @param mediaTime Where to start, in the media time scale.
	 * @param rate      The direction of the search.
	 * @param duration  Receives the duration of the interesting time when not 0.
	 * @return the media time, or -1 for none
	 */
	virtual QuickTime::TimeValue nextInterestingTime(uint32 flags, QuickTime::TimeValue mediaTime, QuickTime::Fixed rate,
		QuickTime::TimeValue *duration) const {
		return -1;
	}

	/**
	 * Whether the media has a characteristic such as kVisualCharacteristic
	 * (HasCharacteristic).
	 */
	virtual bool hasCharacteristic(QuickTime::OSType characteristic) const { return false; }

	/** A status for GetMovieStatus: 0 when all is well. */
	virtual int32 status() const { return QuickTime::kNoErr; }

	/**
	 * The clock component that the handler offers to drive the movie
	 * (MediaGetClock): the sound clock for a track with sound to play. The
	 * movie takes the offer of the first track that makes one and binds its
	 * time base to an instance of that clock.
	 *
	 * @return the id of the clock component, 0 for none
	 */
	virtual QuickTime::ComponentID offeredClock() const { return 0; }
};

/**
 * The generic behaviour of the media handlers: what the generic handler
 * ('mhlr'/'gnrc') does for the specialised ones, which derive from it and
 * implement idle().
 *
 * task() maps the movie time to the media time through the edits and the
 * active segment. A track outside its edits answers the end of media once and
 * does nothing more; otherwise the media time is mapped to a sample and the
 * handler is serviced when that sample is not the one on show, when the task is
 * forced, when its first task after a seek, or when it wants every task
 * (kHandlerWantsTime). After a service it works out the next interesting time
 * so that the tasks until then are skipped. The generic handler also decides
 * where idle() draws: a handler that is opaque and draws with the mode itself
 * draws straight into the movie, any other draws into a layer of the compositor
 * and the generic handler puts the layer into the movie with the matrix, the
 * clip, the matte and the graphics mode of the track.
 */
class GenericMediaHandler : public MediaHandler {
public:
	GenericMediaHandler();

	QuickTime::ComponentResult initialize(MediaHost &host, const MediaInit &init) override;
	QuickTime::ComponentResult setActive(bool active) override;
	QuickTime::ComponentResult setRate(QuickTime::Fixed rate) override;
	void timeJumped() override;
	void setActiveSegment(QuickTime::TimeValue start, QuickTime::TimeValue end) override;
	void setPlayHints(uint32 hints, uint32 mask) override;
	void displayStateChanged(bool matrix, bool clip) override;
	void graphicsModeChanged() override;
	void trackEdited() override;
	QuickTime::ComponentResult task(uint32 flags, QuickTime::TimeValue movieTime, uint32 &result) override;
	QuickTime::ComponentResult forceUpdate(QuickTime::TimeValue mediaTime, QuickTime::TimeValue movieTime) override;
	QuickTime::TimeValue nextInterestingTime(uint32 flags, QuickTime::TimeValue mediaTime, QuickTime::Fixed rate,
		QuickTime::TimeValue *duration) const override;

protected:
	/**
	 * Serve a media time: the MediaIdle of the specialised handler.
	 *
	 * @param flags      The flags of the task.
	 * @param target     The layer to draw into, or 0 when the handler has no picture.
	 * @param result     Receives MediaTaskResult bits.
	 */
	virtual QuickTime::ComponentResult idle(QuickTime::TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) = 0;

	/**
	 * The sample that a media time is in (MediaTimeToSampleNum): the unit of
	 * the comparison with what is on show. The default asks the SampleSource.
	 *
	 * @return the sample counted from 0, or -1 for a media with none
	 */
	virtual int32 sampleAt(QuickTime::TimeValue mediaTime) const;

	/** The capabilities that the handler declared (SetHandlerCapabilities). */
	uint32 capabilities() const { return _capabilities; }

	/** Say what the handler can do; the mask names the bits that are given. */
	void setCapabilities(uint32 flags, uint32 mask);

	/**
	 * The host of the handler; only valid once initialize() has been called.
	 */
	MediaHost &host() const { return *_host; }

	/** Whether initialize() has been called. */
	bool isInitialized() const { return _host != nullptr; }

	bool isActive() const { return _active; }
	QuickTime::Fixed rate() const { return _rate; }
	uint32 playHints() const { return _hints; }
	QuickTime::TimeValue activeStart() const { return _activeStart; }
	QuickTime::TimeValue activeEnd() const { return _activeEnd; }

	/** Forget what is on show: the next task serves its sample again. */
	void invalidate();

private:
	MediaHost *_host;
	bool _active;
	QuickTime::Fixed _rate;
	uint32 _hints;
	uint32 _capabilities;
	QuickTime::TimeValue _activeStart;
	QuickTime::TimeValue _activeEnd;
	int32 _shownSample;
	QuickTime::TimeValue _lastTaskTime;
	QuickTime::TimeValue _nextInterestingTime;
	bool _needsUpdate;
	bool _endOfMediaNotified;
};

/**
 * The component of a media handler, {'mhlr', media type, 'appl'}: what the
 * component manager finds when a track asks for the handler of its media.
 *
 * Opening an instance makes the handler (createHandler) and keeps it in the
 * storage of the instance; the movie calls the handler directly with the
 * typed protocol above, not through selectors. The component exists so that a
 * game can register a handler for a media type of its own, or replace a
 * built-in one by registering a better match, and so that CanDo and the
 * registry answer for the handlers as they do for every other component.
 * The raw selector protocol (the 0x05xx selectors of MediaHandlers.h) reaches
 * the handler through dispatch().
 */
class MediaHandlerComponent : public QuickTime::Component {
public:
	/** The handler of a new instance; the instance owns it. */
	virtual MediaHandler *createHandler() = 0;

	QuickTime::ComponentResult open(QuickTime::ComponentInstance *instance) override;
	void close(QuickTime::ComponentInstance *instance) override;
	bool canDo(int16 selector) const override;
	QuickTime::ComponentResult dispatch(QuickTime::ComponentInstance *instance, int16 selector, void *params) override;

	/** The handler of an open instance, 0 for an instance that is not one. */
	static MediaHandler *handlerOf(QuickTime::ComponentInstance *instance);
};

QuickTime::ComponentDescription describeMediaHandler(QuickTime::OSType mediaType);

/**
 * What the factories of the built-in handlers are given when the runtime
 * registers them.
 */
struct MediaServices {
	QuickTime::Version version;
	const ModernCapabilities *capabilities;
	SoundClockComponent *soundClock;   // The clock that the sound handler offers to its movie.

	MediaServices() : version(QuickTime::kVersion1_1), capabilities(nullptr), soundClock(nullptr) {}
};

/**
 * A built-in media handler: the row of the table that registerMediaHandlers
 * walks. A row whose factory is 0 is a slot for a handler that a later phase
 * writes (text, sprite, tween, timecode, music in M2, MPEG in M3): the row
 * stays, the registration skips it.
 */
struct MediaHandlerRegistration {
	QuickTime::OSType mediaType;
	const char *name;
	MediaHandlerComponent *(*create)(const MediaServices &services);
	uint32 capability;   // The Capability that the release must have, 0 for all releases.
};

const MediaHandlerRegistration *builtinMediaHandlers(uint &count);

/**
 * Register the built-in media handlers of the release in a manager.
 *
 * @return how many were registered
 */
uint registerMediaHandlers(QuickTime::ComponentManager &manager, const MediaServices &services);

} // End of namespace QuickTimeModern

#endif
