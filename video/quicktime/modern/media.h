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

#include "video/quicktime/common/atom_container.h"
#include "video/quicktime/common/atoms.h"
#include "video/quicktime/common/region.h"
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
class ModernMovie;
class ModernTrack;
class SoundOutput;
class WiredEventSink;
struct WiredActionList;
struct WiredEvent;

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

enum MediaTaskFlag {
	kTaskForce = 0x0008,        // Draw even if the sample is the one on show, and start the queue again.
	kTaskAtEnd = 0x0010,        // The time is at or after the end of the active segment: look one tick back.
	kTaskReportOnly = 0x0020,   // Draw nothing; say whether a frame is due (kResultDue).
	kTaskVisible = 0x0040,      // The track is not covered by opaque tracks: its pictures matter.
	kTaskSkipActions = 0x0200,  // 4.1.2: the movie has no idle actions to run.
	kTaskScreenLocked = 0x0400, // 4.1.2: nothing may be drawn to the screen.
	kTaskNoDraw = 0x0800        // 4.1.2: bring the samples and their events up to date and draw nothing: the movie asks for the idle actions.
};

enum MediaTaskResult {
	kResultDrew = 0x0001,       // A picture was drawn: the movie tells the host that it changed.
	kResultDue = 0x0004,        // A frame is due but was not drawn: an update is needed.
	kResultAgain = 0x0008,      // The handler changed what it needs while it drew: it is served once more.
	kResultOwnRegion = 0x0010,  // The area drawn is the handler's own, not the region of the track.
	kResultActions = 0x0020,    // There are idle actions to run.
	kResultOutside = 0x0040     // 5.0.2: the track has nothing at the time of the movie, and the queue was started again.
};

/**
 * The characteristics that HasCharacteristic is asked about: a track with
 * pictures and a track with sound.
 */
static const QuickTime::OSType kVisualCharacteristic = MKTAG('e', 'y', 'e', 's');
static const QuickTime::OSType kAudioCharacteristic = MKTAG('e', 'a', 'r', 's');

/**
 * What an input of a track is for: the type that the input map of the media
 * gives each input ('\0\0ty' of the input). The generic handler takes the types
 * that belong to every track, which are these; a handler that has inputs of its
 * own (the sprite track) takes those before.
 */
enum TrackInputType {
	kInputMatrix = 1,          // A matrix that is put on the matrix of the track.
	kInputClip = 2,            // A region that the track is cut to.
	kInputVolume = 3,          // A scale of the volume, 8.8.
	kInputBalance = 4,         // The balance of the track, 8.8.
	kInputGraphicsMode = 5,    // A graphics mode and its colour.
	kInputSoundLocalization = 10, // The settings of the localization of the sound.
	kInput3dMatrix = 8,        // A 4x4 matrix of a 3D track.
	kInputCameraData = 9,
	kInputSpriteMatrix = 6,    // The inputs of the sprites of a sprite track.
	kInputSpriteGraphicsMode = 7,
	kInputSpriteImageIndex = 11,
	kInputSpriteLayer = 12,
	kInputSpriteVisible = 13
};

/**
 * The type of the input of a track whose pictures come from a video track: 'vide'. The value that
 * the video track gives is a header of four 32 bit numbers (the width and the height of the
 * picture, a number that changes whenever the size does and the depth of the pixels that the
 * track decodes to: 8, 16, 24 or 32) and the rows of the picture. A pixel is the four bytes A, R, G
 * and B at 32 bits, the three bytes R, G and B at 24, a big endian word of 5 bits for each
 * colour at 16 and an index at 8, where the colour table of the track (256 entries of the three
 * bytes R, G and B) comes between the header and the rows. The rows are as long as the ones of an
 * image of raw pixels: padded to a multiple of four bytes, but at 24 bits.
 */
static const uint32 kInputImage = MKTAG('v', 'i', 'd', 'e');
static const uint32 kImageHeaderSize = 16;
static const uint32 kImagePaletteSize = 256 * 3;

/** The bytes of a row of a picture that a video track gives to the sprites. */
inline uint32 imageRowBytes(uint32 width, uint32 depth) {
	return depth == 24 ? width * 3 : (width * (depth / 8) + 3) & ~3u;
}

/** What a media handler is told when it starts. */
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

	/**
	 * Say that the handler changes the matrices of other tracks while it plays
	 * (a tween track does): the track is then tasked before the others and its
	 * own area does not count in the box of the movie.
	 */
	virtual void setMatrixDirty(bool dirty) {}

	/**
	 * Say that something that the movie works out from its tracks changed (a
	 * modifier gave the track a matrix or a region, or a mode that makes its
	 * pictures hide something else): the movie looks at its tracks again at the
	 * next task.
	 */
	virtual void invalidateTracks() {}

	/**
	 * The graphics mode that a modifier gives the track in place of its own; 0
	 * takes it back.
	 */
	virtual void setModifierGraphicsMode(const GraphicsMode *mode) {}

	/**
	 * The factor that a modifier puts on the volume of the track, 8.8; 0x100 is
	 * none. The handler is told the volume again.
	 */
	virtual void setVolumeScale(int16 scale) {}

	/**
	 * The handler of another track of the movie, as GetMediaHandler of the track
	 * with an id answers.
	 *
	 * @return the handler, 0 when the movie has no such track or the track has no
	 *         handler
	 */
	virtual MediaHandler *trackHandler(uint32 trackId) { return nullptr; }

	/**
	 * The movie and the track that a handler belongs to, for a handler that works on other tracks of
	 * its movie or on movies of its own (the media of movies in a track); 0 for a host that has none.
	 */
	virtual ModernMovie *ownerMovie() { return nullptr; }
	virtual ModernTrack *ownerTrack() { return nullptr; }

	/**
	 * The size of the track as it is now, 16.16 (GetTrackDimensions): it is the size of the header
	 * until a handler changes it with setTrackSize().
	 */
	virtual QuickTime::Fixed trackWidth() const { return trackInfo().width; }
	virtual QuickTime::Fixed trackHeight() const { return trackInfo().height; }

	/** Change the size of the track (SetTrackDimensions); the movie looks at its tracks again. */
	virtual void setTrackSize(QuickTime::Fixed width, QuickTime::Fixed height) {}

	/** The matrix of the track alone, without the one of the movie (GetTrackMatrix). */
	virtual const QuickTime::Matrix &trackMatrix() const { return displayMatrix(); }

	/** Change the matrix of the track (SetTrackMatrix). */
	virtual void setTrackMatrix(const QuickTime::Matrix &matrix) {}

	/** Change the clip region of the track (SetTrackClipRgn); 0 takes it away. */
	virtual void setTrackClip(const QuickTime::Region *clip) {}

	/**
	 * The next time of the movie at which the track has something interesting (GetTrackNextInterestingTime): what the
	 * edits of the track and its active segment leave, and -1 for none. The end of the track is a time only when the
	 * flags ask for the edits of the track.
	 *
	 * @param flags  InterestingFlags.
	 */
	virtual QuickTime::TimeValue trackNextInterestingTime(uint32 flags, QuickTime::TimeValue from, QuickTime::Fixed rate) const { return -1; }
};

/**
 * The frames of a media as the track of an effect takes them for a source: the
 * compressed samples with their descriptions, found by the time of the movie.
 * A handler that has frames offers it through MediaHandler::frameDataSource().
 */
class FrameDataSource {
public:
	virtual ~FrameDataSource() {}

	/**
	 * The frame that the track shows at a movie time through its edits.
	 *
	 * @return the frame counted from 0, -1 where the track shows none
	 */
	virtual int32 frameAtMovieTime(QuickTime::TimeValue movieTime) const = 0;

	/**
	 * Read a frame.
	 *
	 * @param descriptionId  Receives the description of the frame, counted from 1.
	 */
	virtual QuickTime::ComponentResult readFrame(uint32 frame, Common::Array<byte> &data, uint32 &descriptionId) = 0;

	/** The description of a frame, counted from 1. */
	virtual const QuickTime::SampleDescription *frameDescription(uint32 descriptionId) const = 0;

	/** The key frame at or before a frame; false when there is none. */
	virtual bool keyFrameAtOrBefore(uint32 frame, uint32 &key) const = 0;

	/**
	 * How long a frame lasts.
	 *
	 * @param duration  Receives the length, in the time scale of the media.
	 * @param scale     Receives that time scale.
	 * @return false when the source does not know
	 */
	virtual bool frameDuration(uint32 frame, QuickTime::TimeValue &duration, QuickTime::TimeScale &scale) const { return false; }
};

/**
 * The protocol of a media handler: what the movie calls on the handler of
 * every track, as typed calls where QuickTime has component selectors.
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
	 * The frames that an effect can take as a source from this track; 0 for a
	 * handler that has none.
	 */
	virtual FrameDataSource *frameDataSource() { return nullptr; }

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
	 * The preroll went through every handler of the movie, and this is the second
	 * pass over them: queue what the time that was prepared needs.
	 */
	virtual void prerollDone() {}

	/**
	 * The time of the movie was set: what was prepared for the old time is
	 * stale.
	 */
	virtual void timeJumped() {}

	/**
	 * The active segment of the track changed (SetActiveSegment): the part of
	 * the segment of the movie that the track shows media in, or -1 and -1 when it
	 * shows none. The movie tells it when the segment of the movie is set, the
	 * generic handler when it refreshes the segment of an active track.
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
	 * stale. A track that is switched on or off is not an edit of any track.
	 */
	virtual void trackEdited() {}

	/**
	 * A track of the movie was switched on or off (MediaTrackReferencesChanged): a
	 * handler that follows other tracks through the references between them looks
	 * at them again. The movie tells every handler at its next task.
	 */
	virtual void trackReferencesChanged() {}

	/**
	 * The task of the handler: make the media show what the movie time asks
	 * for.
	 *
	 * @param flags      MediaTaskFlag bits.
	 * @param result     Receives MediaTaskResult bits.
	 */
	virtual QuickTime::ComponentResult task(uint32 flags, QuickTime::TimeValue movieTime, uint32 &result) = 0;

	/**
	 * The time of the track is past its media. The generic handler calls it once
	 * when a task finds no media at its time, and again only after a task found
	 * media.
	 */
	virtual void endOfMedia() {}

	/**
	 * Draw the media again at a time whatever was cached, as UpdateMovie and a new
	 * destination ask.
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
	 * Whether the track draws only the shapes that it shows: the movie erases what it
	 * covers before it draws again, and it hides the tracks below it all the same.
	 */
	virtual bool drawsOver() const { return false; }

	/**
	 * Whether the track has nothing to draw. Its size is part of the box of the movie, but it
	 * takes no part in what is shown: it hides no track and it is not drawn.
	 */
	virtual bool drawsNothing() const { return false; }

	/**
	 * The movie time of the next change the handler wants a task for, -1 when
	 * it wants none besides the edit boundaries.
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
	 * Find the next interesting time of the media for a search through the edits of
	 * a track.
	 *
	 * It is nextInterestingTime() without the checks of the range of the media, and
	 * with the media time that a search for a change of the sample description
	 * compares the descriptions with.
	 *
	 * @param flags           The nextTime... flags of the call.
	 * @param mediaTime       Where to start, in the media time scale.
	 * @param rate            The direction of the search.
	 * @param comparisonTime  The media time whose description is the one to leave.
	 * @param known           Receives false when the flags name a search that the
	 *                        media does not know.
	 * @return the media time, or -1 for none
	 */
	virtual QuickTime::TimeValue nextInterestingTimeFrom(uint32 flags, QuickTime::TimeValue mediaTime, QuickTime::Fixed rate,
		QuickTime::TimeValue comparisonTime, bool &known) const {
		known = true;
		return nextInterestingTime(flags, mediaTime, rate, nullptr);
	}

	/**
	 * The sample that a media time is in (MediaTimeToSampleNum).
	 *
	 * Two times that are in the same sample show the same picture.
	 *
	 * @param sample     Receives the number of the sample, counted from 0.
	 * @param start      Receives the media time at which the sample starts, when
	 *                   not 0.
	 * @param duration   Receives how long the sample lasts, when not 0.
	 * @return false when no sample is at the time
	 */
	virtual bool sampleAtMediaTime(QuickTime::TimeValue mediaTime, uint32 &sample, QuickTime::TimeValue *start, QuickTime::TimeValue *duration) const {
		return false;
	}

	/**
	 * Whether the media has a characteristic such as kVisualCharacteristic
	 * (HasCharacteristic).
	 */
	virtual bool hasCharacteristic(QuickTime::OSType characteristic) const { return false; }

	/**
	 * Where the handler sends the events of its objects that can have wired actions
	 * (MediaSetActionsCallback). The sink is not owned and stays until it is replaced
	 * by another or by 0, which takes it away.
	 */
	virtual void setWiredSink(WiredEventSink *sink) {}

	/**
	 * The actions that an event has for an object of the track
	 * (MediaGetActionsForQTEvent).
	 *
	 * @param event       The event.
	 * @param objectId    The object the event is for: the sprite of a sprite track.
	 * @param list        Receives the list of actions: the container and the atom whose
	 *                    children are the actions of the event.
	 * @param notHandled  Receives whether the track does not take the event at all, which is
	 *                    different from taking it and having no actions.
	 * @return 0 or an error
	 */
	virtual QuickTime::ComponentResult actionsForEvent(const WiredEvent &event, int32 objectId, WiredActionList &list, bool &notHandled) { return QuickTime::kNoErr; }

	/**
	 * Which object of the track is under a point (the hit test of wired actions).
	 *
	 * @param where     The point in the coordinates of the movie.
	 * @param flags     The flags of the event.
	 * @param objectId  Receives the object, the sprite of a sprite track.
	 * @return whether an object is there
	 */
	virtual bool hitTestTarget(const Common::Point &where, uint32 flags, int32 &objectId) { return false; }

	/**
	 * Offer an event of the host to the handler before the controller of the movie has it
	 * (MediaMCIsPlayerEvent): a handler that plays movies in its track hands it to the controller
	 * of the movie that is on show.
	 *
	 * @param event  The event; its position is in the coordinates of the picture of the movie.
	 * @param where  The same position in the coordinates of the movie.
	 * @return whether the handler took the event
	 */
	virtual bool handleHostEvent(const Common::Event &event, const Common::Point &where) { return false; }

	/** Whether a point is on a given object of the track. */
	virtual bool hitTestObject(int32 objectId, const Common::Point &where, uint32 flags) { return false; }

	/**
	 * Whether an object of the track can have the focus of the keyboard (5.02,
	 * MediaRefConGetProperty with the property 1). A handler that has no such call
	 * answers kBadComponentSelector.
	 */
	virtual QuickTime::ComponentResult keyFocusAccepted(int32 objectId, byte &accepted) { return QuickTime::kBadComponentSelector; }

	/**
	 * Give an object of the track the focus of the keyboard, or take it away
	 * (MediaRefConSetProperty with the property 2).
	 */
	virtual QuickTime::ComponentResult setKeyFocus(int32 objectId, bool focused) { return QuickTime::kBadComponentSelector; }

	/**
	 * Step the focus of the keyboard to the next object of the track, or to the
	 * previous one when backwards (MediaNavigateTargetRefCon).
	 *
	 * @param objectId  The object that has the focus, 0 when none has; receives the object that
	 *                  comes next, 0 when the track has no more.
	 */
	virtual QuickTime::ComponentResult navigateKeyFocus(bool backwards, int32 &objectId) { return QuickTime::kBadComponentSelector; }

	/**
	 * Run the actions that the handler queued while it worked (MediaDoIdleActions): the movie
	 * calls it for the tracks that said at their task that they have some.
	 */
	virtual QuickTime::ComponentResult doIdleActions() { return QuickTime::kNoErr; }

	/** A status for GetMovieStatus: 0 when all is well. */
	virtual int32 status() const { return QuickTime::kNoErr; }

	/**
	 * Take the value that another track makes for an input of this track
	 * (MediaSetNonPrimarySourceData): the track that modifies this one, a tween
	 * track, hands it the value of a property for the time. The meaning of the
	 * value is the type of the input in the input map of the media.
	 *
	 * @param inputIndex  The input, the one that the reference to the modifier
	 *                    track has in the input map of the media.
	 * @param data        The value, in the byte order of the host; 0 when the
	 *                    modifier has no value any more and the property goes back
	 *                    to its own.
	 * @param size        The number of bytes of the value.
	 */
	virtual QuickTime::ComponentResult setInputData(int32 inputIndex, const byte *data, uint32 size) { return QuickTime::kNoErr; }

	/**
	 * Whether the handler takes the pictures of a video track as an input (the images of
	 * the sprites). A video track that such an input names is a source of pictures: the
	 * movie does not show it by itself.
	 */
	virtual bool takesImageInput() const { return false; }

	/**
	 * The matrix that a modifier gave the track (the matrix of the media): the movie puts
	 * it before the matrix of the track when it works out where the track is shown.
	 *
	 * @param generation  Receives a number that changes whenever the answer does.
	 * @param matrix      Receives the matrix when there is one.
	 * @return whether a modifier gives a matrix
	 */
	virtual bool modifierMatrix(uint32 &generation, QuickTime::Matrix &matrix) const {
		generation = 0;
		return false;
	}

	/**
	 * The region that a modifier cuts the track to, in the coordinates of the track;
	 * the part of the track that the media shows is cut with it.
	 *
	 * @return whether a modifier gives a region
	 */
	virtual bool modifierClip(QuickTime::Region &region) const { return false; }

	/**
	 * The clock component that the handler offers to drive the movie
	 * (MediaGetClock): the sound clock for a track with sound to play. The
	 * movie takes the offer of the first track that makes one and binds its
	 * time base to an instance of that clock.
	 *
	 * @return the id of the clock component, 0 for none
	 */
	virtual QuickTime::ComponentID offeredClock() const { return 0; }

	/**
	 * The stream of sound that the handler makes, which joins the mix of the
	 * sound of the movie.
	 *
	 * @return the stream, 0 for a handler that makes none
	 */
	virtual SoundOutput *soundOutput() { return nullptr; }
};

/**
 * The facts that decide whether a track is drawn through a layer of its own.
 */
struct CompositionFacts {
	uint32 capabilities;    // The HandlerCapability bits of the handler.
	bool matrixIsGeneral;   // The matrix of the track flips an axis, rotates, skews or has a perspective part.
	bool hasMatte;          // The track is seen through a matte.
	uint16 graphicsMode;    // The graphics mode of the track, possibly with kModeDitherCopy added.

	CompositionFacts() : capabilities(0), matrixIsGeneral(false), hasMatte(false), graphicsMode(kModeSrcCopy) {}
};

/**
 * Whether a matrix is more than a scale and a move: it flips an axis, rotates,
 * skews or has a perspective part, so that only a handler that draws through
 * any matrix can draw it directly.
 */
bool matrixNeedsGeneralTransform(const QuickTime::Matrix &matrix);

/**
 * Whether the pictures of a track hide what is below them: there is no matte and
 * the mode is srcCopy or notSrcCopy, with or without the dither flag.
 */
bool isTrackOpaque(const GraphicsMode &mode, bool hasMatte);

/**
 * The decision of the generic handler about composition: whether the pictures of
 * the track are made in a layer of the handler and put into the movie by the
 * compositor, or drawn straight into the movie.
 *
 * A track with no picture has no layer. A handler that always needs a buffer, or
 * that cannot draw the matrix of the track, has one. Otherwise an opaque track is
 * drawn directly, and so is a track whose mode the handler can draw (or that is a
 * plain copy) and whose matte it can honour.
 */
bool needsOffscreenLayer(const CompositionFacts &facts);

/**
 * Find the next time of the movie at which a track has something interesting.
 *
 * The search looks through the edits of the track, in the direction of the rate,
 * for the start of a sample, of a key frame or of an edit, as the flags ask. The
 * handler says where the next sample of the media starts, in media time, and the
 * answer is the first time of the movie at which the track shows that sample.
 * That is not always the time that the media time converts to: the conversion
 * rounds in one direction only, so that time can still show the sample before or
 * already the one after. Each edit is searched in turn, so a media that an edit
 * plays again, or in another order, is found in each of its playings. Unless the
 * flags allow the edge, a time that starts the sample that the search started in
 * is not an answer.
 *
 * @param flags           The nextTime... flags: samples, edits, key frames, steps
 *                        and the edge.
 * @param startTime       Where to start, in the time of the movie.
 * @param rate            The direction of the search.
 * @param comparisonTime  The time of the movie whose sample description a search
 *                        for a change of the description leaves.
 * @return the time; the duration of the track when nothing is left going forward;
 *         -1 for none
 */
QuickTime::TimeValue findNextInterestingMovieTime(const EditMap &edits, const MediaHandler &media, uint32 flags,
	QuickTime::TimeValue startTime, QuickTime::Fixed rate, QuickTime::TimeValue comparisonTime);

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
 *
 * What the calls of the movie do to the cache of the handler: a seek
 * (timeJumped()) makes the next task look at the sample again without
 * forgetting what is on show, so a seek inside the sample on show draws nothing;
 * a change of matrix, clip, graphics mode or edits, and the activation, make the
 * next task serve its sample again.
 */
class GenericMediaHandler : public MediaHandler {
public:
	GenericMediaHandler();
	~GenericMediaHandler() override;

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

	/**
	 * Take what a modifier of the track makes. The input map of the media says what the input
	 * is for: a matrix, a region, a scale of the volume, a balance, a graphics mode or the
	 * settings of the localization of the sound. A handler that knows other kinds of input
	 * answers them and gives the rest to this one.
	 */
	QuickTime::ComponentResult setInputData(int32 inputIndex, const byte *data, uint32 size) override;
	bool modifierMatrix(uint32 &generation, QuickTime::Matrix &matrix) const override;
	bool modifierClip(QuickTime::Region &region) const override;

	/**
	 * Find the tracks that this one is a modifier of: those that refer to it by a 'ssrc'
	 * reference with an input in their input map. A track that is a modifier hands its
	 * samples to them in place of showing them; a video track that gives the images of a
	 * sprite track hands over its pictures. The inputs of this track that modifiers made
	 * are taken back.
	 */
	void trackReferencesChanged() override;

	/**
	 * The pictures of the track hide what is below them when isTrackOpaque() says
	 * so; the handler never composes by itself.
	 */
	void getTrackOpaque(bool &opaque, bool &usesComposite) const override;

	/**
	 * The media has pictures (kVisualCharacteristic) when the handler declared
	 * kHandlerHasSpatial.
	 */
	bool hasCharacteristic(QuickTime::OSType characteristic) const override;

	/**
	 * The next interesting time of the media as the media storage finds it:
	 * the sample starts (kNextTimeMediaSample, and kNextTimeStep which
	 * the generic handler cannot tell from it), the key frames (kNextTimeSyncSample)
	 * and the changes of the sample description (kNextTimeMediaEdit). A search
	 * that finds nothing, a time outside the media and flags that the media does
	 * not know answer -1.
	 */
	QuickTime::TimeValue nextInterestingTime(uint32 flags, QuickTime::TimeValue mediaTime, QuickTime::Fixed rate,
		QuickTime::TimeValue *duration) const override;

	/**
	 * Find the next interesting time in the tables of the media for a search
	 * through the edits.
	 *
	 * The step search is the one of nextInterestingTime(), which a handler that has
	 * steps of its own overrides; the other searches are looked up in the tables.
	 */
	QuickTime::TimeValue nextInterestingTimeFrom(uint32 flags, QuickTime::TimeValue mediaTime, QuickTime::Fixed rate,
		QuickTime::TimeValue comparisonTime, bool &known) const override;

	/** The sample of the tables that a media time is in. */
	bool sampleAtMediaTime(QuickTime::TimeValue mediaTime, uint32 &sample, QuickTime::TimeValue *start, QuickTime::TimeValue *duration) const override;

protected:
	/**
	 * The key frames around a sample (GetSyncSampleRange), the samples counted
	 * from 1 and 0 standing for none.
	 *
	 * @param sampleNumber  The sample, counted from 1.
	 * @param next          Whether the range is the one that ends at the key frame
	 *                      at or after the sample (going forward) or the one that
	 *                      starts at the key frame at or before it.
	 * @param rangeStart    Receives the first key frame of the range.
	 * @param rangeEnd      Receives the last.
	 * @param exact         Receives whether the sample is a key frame.
	 * @return false for a sample that the media does not have
	 */
	bool syncRange(uint32 sampleNumber, bool next, int32 &rangeStart, int32 &rangeEnd, bool &exact) const;

	/**
	 * Serve a media time: the MediaIdle of the specialised handler.
	 *
	 * @param flags      The flags of the task.
	 * @param target     Where to draw: the layer of the track when it needs one
	 *                   (its own coordinates, see drawMatrix()), otherwise the
	 *                   layer that the tracks of the movie share (the composite of
	 *                   the compositor), or 0 for the surface of the movie itself.
	 *                   A handler without kHandlerHasSpatial is given 0 and has no
	 *                   picture. Without a layer the clip of the track is the
	 *                   handler's to honour (displayClip of the host).
	 * @param result     Receives MediaTaskResult bits.
	 */
	virtual QuickTime::ComponentResult idle(QuickTime::TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) = 0;

	/**
	 * The sample that a media time is in: the unit of the comparison with what
	 * is on show. The default asks the SampleSource.
	 *
	 * @return the sample counted from 0, or -1 for a media with none
	 */
	virtual int32 sampleAt(QuickTime::TimeValue mediaTime) const;

	/**
	 * Put the layer of the track into the movie, which follows the idle of a
	 * handler that draws into a layer. The default asks the compositor to draw it
	 * through the matrix, the clip, the matte and the graphics mode of the track;
	 * a test overrides it to see the call.
	 *
	 * @param matrix       From the coordinates of the layer to those of the movie.
	 * @param destination  The layer to draw into, 0 for the surface of the movie.
	 */
	virtual void composeLayer(const Layer &layer, const QuickTime::Matrix &matrix, const GraphicsMode &mode, Layer *destination);

	/**
	 * The kind of an input of the track (a TrackInputType, or a type of its own that a handler
	 * knows), from the input map of its media; 0 for an input that the map does not have.
	 */
	uint32 inputKindOf(int32 input);

	/**
	 * Whether the samples of the track are values that it gives to the inputs of other tracks.
	 */
	virtual bool givesSamples() const { return true; }

	/**
	 * Whether the pictures of the track go to the sprites that take them as their images.
	 */
	bool feedsImages() const { return _feedsImages; }

	/**
	 * Whether the values that the track gives are its samples as the file holds them, big endian
	 * and not turned into numbers (a video track gives them as they are).
	 */
	virtual bool givesRawSamples() const { return false; }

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

	/**
	 * The movie time of the task that the handler is serving, as the movie gave it
	 * to task(); -1 before the first task. A handler that finds the sample of its
	 * own for the end of the segment (the sprite handler) looks one tick back from it.
	 */
	QuickTime::TimeValue taskTime() const { return _taskTime; }

	/** The start of the active segment of the track, -1 for none. */
	QuickTime::TimeValue activeStart() const { return _activeStart; }

	/** The end of the active segment of the track, -1 for none. */
	QuickTime::TimeValue activeEnd() const { return _activeEnd; }

	/**
	 * The matrix that idle() draws the track through: the matrix of the track
	 * when it draws into the movie, the one that takes the track into its layer
	 * otherwise (the identity when the layer has the size of the track).
	 */
	const QuickTime::Matrix &drawMatrix() const { return _drawMatrix; }

	/**
	 * Called when the track has taken the pictures back from the sprites that it gave them to: what
	 * the handler knows of the picture that it drew is gone with them.
	 */
	virtual void imagesTakenBack() {}

	/**
	 * Whether the time of the clock is outside the track while the media time that the movie gave
	 * is not: a track that gives pictures to sprites takes them back then.
	 */
	virtual bool clockOutsideTrack() { return false; }

	/**
	 * The columns and rows past the picture that the layer of a track that gives
	 * its pictures to sprites holds.
	 */
	void feedExtension(uint16 &columns, uint16 &rows) const {
		columns = _feedsImages ? _feedExtraColumns : 0;
		rows = _feedsImages ? _feedExtraRows : 0;
	}

	/**
	 * The surface that a target of idle() stands for: the one of the layer, or the
	 * surface of the movie for 0.
	 */
	Graphics::ManagedSurface &surfaceOf(Layer *target) const;

	/**
	 * The area of the movie that a target of idle() covers: the bounds of the
	 * layer, or the box of the movie for 0.
	 */
	Common::Rect boundsOf(const Layer *target) const;

	/** Forget what is on show: the next task serves its sample again. */
	void invalidate();

	/**
	 * Serve a media time: make the layer of the track when the handler needs one,
	 * call idle() with the layer or the surface that the tracks share, and put the
	 * layer into the movie after a picture was drawn. task() does it for the
	 * sample that differs from the one on show; a handler that has tasks of its
	 * own does it for every task.
	 *
	 * @param mediaTime  The media time, given to idle().
	 * @param flags      The flags of the task, given to idle().
	 * @param sample     The sample or the number that names this service: the layer
	 *                   is not drawn again for a number that it shows already.
	 * @param result     Receives the MediaTaskResult bits that idle() answered.
	 */
	QuickTime::ComponentResult serviceMedia(QuickTime::TimeValue mediaTime, uint32 flags, int32 sample, uint32 &result);

	/**
	 * Where the handler draws now: the layer of the track when it has one, the
	 * layer that the tracks share otherwise, 0 for a handler with no picture.
	 */
	Layer *drawTarget();

	/**
	 * The next movie time at which the track shows another sample, in the
	 * direction of the rate, through the edits of the track.
	 *
	 * @param startTime  The movie time to start from.
	 * @param rate       The direction: negative looks back.
	 * @param duration   Receives how long the sample before that time lasts when the
	 *                   rate is negative; 0 otherwise.
	 * @return the movie time, or -1 when the track does not change again
	 */
	QuickTime::TimeValue nextSampleChange(QuickTime::TimeValue startTime, QuickTime::Fixed rate, QuickTime::TimeValue *duration) const;

private:
	MediaHost *_host;
	MediaInit _init;
	bool _active;
	QuickTime::Fixed _rate;
	uint32 _hints;
	uint32 _capabilities;
	QuickTime::TimeValue _activeStart;
	QuickTime::TimeValue _activeEnd;
	QuickTime::TimeValue _taskTime;
	int32 _shownSample;
	QuickTime::TimeValue _lastTaskTime;
	QuickTime::TimeValue _nextInterestingTime;
	bool _needsUpdate;
	bool _endOfMediaNotified;
	Layer *_layer;                   // The layer of the track, 0 when it is drawn straight into the movie.
	Common::Rect _layerArea;         // The area of the movie that the layer is drawn onto.
	int32 _layerSample;              // The sample that the layer shows, -1 for none.
	bool _layerIdentity;             // The layer has the size of the track and is put into the movie through the whole matrix.
	QuickTime::Matrix _drawMatrix;
	QuickTime::Matrix _composeMatrix;

	// What the modifiers of the track give it
	struct InputKind {
		int32 input;
		uint32 type;
	};

	// The tracks that this one gives values to
	struct Consumer {
		uint32 trackId;
		int32 input;
		uint32 type;
	};

	Common::Array<Consumer> _consumers;
	bool _feedsImages;                  // One of them takes the pictures of the track as its images.
	uint16 _feedExtraColumns;           // The columns and rows past the picture that the sprites take with it.
	uint16 _feedExtraRows;
	int32 _consumerSample;              // The sample that the consumers were last given, 0 for none.
	bool _consumersKnown;               // The tracks that this one gives values to were looked for.
	Common::Array<byte> _consumerBytes;
	uint32 _imageSeed;
	int32 _imageWidth;
	int32 _imageHeight;
	bool _hasModifierGraphics;

	QuickTime::AtomContainer _inputMap;
	bool _inputMapLoaded;
	Common::Array<InputKind> _inputKinds;     // The kind of each input that was used, from the input map.
	QuickTime::Matrix _modifierMatrix;
	bool _hasModifierMatrix;
	uint32 _modifierGeneration;
	QuickTime::Region _modifierClip;
	bool _hasModifierClip;
	bool _hasModifierBalance;
	int16 _modifierBalance;

	void setModifierMatrixInput(const byte *data);
	void setModifierClipInput(const byte *data, uint32 size);
	void setModifierBalanceInput(const byte *data);
	void setModifierGraphicsModeInput(const byte *data);
	void findConsumers();
	bool serveConsumers(QuickTime::TimeValue mediaTime);
	void feedImage(int32 sample, bool redrawn);
	void clearImage();
	static uint32 swapModifierSample(uint32 type, Common::Array<byte> &bytes);

	void calculateNextInterestingTime(QuickTime::TimeValue trackTime);
	void refreshActiveSegment();
	void updateLayer();
	void dropLayer();
	void prefillLayer(Layer *destination);
	QuickTime::TimeValue storageNextTime(uint32 flags, QuickTime::TimeValue startTime, QuickTime::Fixed rate, QuickTime::TimeValue endTime, bool &known) const;
	QuickTime::TimeValue nextInEdits(QuickTime::TimeValue startTime, QuickTime::Fixed rate, QuickTime::TimeValue comparisonTime) const;
	int32 descriptionBoundary(uint32 sample, uint32 descriptionId, bool forward) const;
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
 * The raw selector calls of the component interface are not decoded:
 * dispatch() answers that the selector is bad.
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
	const ModernCapabilities *capabilities;
	SoundClockComponent *soundClock;   // The clock that the sound handler offers to its movie.
	QuickTime::Version version;        // The release, for a handler whose work differs between them.
	MidiDriver_BASE *midi;             // The host's MIDI device for the music handler, 0 for none.
	Common::String midiName;           // The name of that device, for the log.
	Audio::Mixer *mixer;               // Where the software synthesizer of the music plays, 0 for none.
	Common::Path moviePath;            // The movie or its folder, where the instrument bank is looked for.
	const QuickTime::ResourcePack *resources;   // The tables of the software synthesizer, 0 for none.

	MediaServices() : capabilities(nullptr), soundClock(nullptr), version(QuickTime::kVersion3_0), midi(nullptr), mixer(nullptr), resources(nullptr) {}
};

/**
 * A built-in media handler: the row of the table that registerMediaHandlers
 * walks. A row whose factory is 0 is skipped by the registration.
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
