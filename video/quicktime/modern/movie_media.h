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

#ifndef VIDEO_QUICKTIME_MODERN_MOVIE_MEDIA_H
#define VIDEO_QUICKTIME_MODERN_MOVIE_MEDIA_H

#include "common/array.h"
#include "common/mutex.h"
#include "common/ptr.h"
#include "common/str.h"

#include "video/quicktime/common/atom_container.h"
#include "video/quicktime/modern/edits.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/sound.h"
#include "video/quicktime/modern/wired.h"

namespace QuickTimeModern {

class ModernRuntime;
class StandardController;

static const QuickTime::OSType kMovieMediaType = MKTAG('m', 'o', 'o', 'v');

/**
 * The sound of the movie that plays in the track, as the stream of the track: it joins the mix of the movie that has
 * the track and hands out what the mix of the movie on show has. The movie that is on show is the source; without one
 * the stream is silent.
 */
class ChildMovieSound : public SoundOutput {
public:
	ChildMovieSound();
	~ChildMovieSound() override;

	/** The stream of the movie on show; 0 for none. The call returns when the mixer is not reading the old one. */
	void setSource(Audio::AudioStream *source);

	void mixInto(int32 *accumulator, uint32 frames) override;

private:
	Common::Mutex *_sourceLock;
	Audio::AudioStream *_source;
	Common::Array<int16> _scratch;
};

/** A movie that is loaded is playable; the movies of the library are read whole when they are opened. */
static const int32 kMovieLoadPlayable = 10000;

/**
 * The time that an element of the list of a movie media is placed at: the start or the end of
 * another element, moved by an offset, or the offset alone.
 */
struct MovieSyncValue {
	int32 element;              // The element that the time is counted from, -1 for none.
	byte kind;                  // 0: from its start, 1: from its end.
	int32 offset;               // In the time scale of the movie.

	MovieSyncValue() : element(-1), kind(0), offset(0) {}
};

/** The size of a sync value in its atom: the element, the kind, a byte that is not used and the offset. */
static const uint kMovieSyncValueSize = 10;

/**
 * One element of the media property atom of a track of movies: the track that it places in the
 * movie, and when that track starts and ends.
 */
struct MovieElement {
	int32 trackId;
	Common::Array<int32> dependents;        // The elements whose times depend on this one.
	Common::Array<MovieSyncValue> starts;   // The start of the track is the latest of these.
	Common::Array<MovieSyncValue> ends;
	bool scaleToFit;                        // The track is scaled to the end time instead of cut.
	bool endIsDuration;                     // The end value is a duration.
	Common::Array<MovieSyncValue> fills;    // The track is stretched until the latest of these.
	QuickTime::TimeValue startTime;                // What was worked out at the last update, -1 for not worked out.
	QuickTime::TimeValue endTime;
	QuickTime::TimeValue trackDuration;
	int32 sourceIn;
	int32 sourceOut;
	int32 repeatCount;

	MovieElement() : trackId(0), scaleToFit(false), endIsDuration(false), startTime(-1), endTime(-1), trackDuration(-1),
		sourceIn(0), sourceOut(0), repeatCount(0) {}
};

/**
 * The list of elements of the media property atom of a track of movies (the 'mmdp' atom with its
 * 'melm' children), and the work that puts the tracks of the movie where it says.
 */
class MovieElementList {
public:
	MovieElementList() : _depth(0) {}

	/**
	 * Read the list from the children of an atom.
	 *
	 * @return kNoErr, or the error of the atom that could not be read; the list is then empty
	 */
	QuickTime::ComponentResult load(const QuickTime::AtomContainer &atoms, QuickTime::AtomContainer::Atom parent);

	bool empty() const { return _elements.empty(); }
	uint count() const { return _elements.size(); }
	const MovieElement &element(uint index) const { return _elements[index]; }

	/** The index of the element of a track, -1 for none. */
	int32 findByTrack(int32 trackId) const;

	/**
	 * The times that the elements work out to for a movie: the start of an element is the latest of
	 * its start values, its end the latest of its end values (or its duration added to its start, or
	 * the end of its track), and the fill time the latest of the fill values.
	 */
	QuickTime::TimeValue startTime(ModernMovie &movie, int32 index);
	QuickTime::TimeValue endTime(ModernMovie &movie, int32 index);
	QuickTime::TimeValue fillEndTime(ModernMovie &movie, int32 index);

	/**
	 * Move the tracks of the movie to the times of the elements that changed since the last update:
	 * a track that was moved or cut makes every element that depends on it work out again.
	 *
	 * @param changed  Receives whether a track was set to other times.
	 */
	QuickTime::ComponentResult update(ModernMovie &movie, bool &changed);

	/** Forget the list. */
	void clear() { _elements.clear(); }

private:
	Common::Array<MovieElement> _elements;
	uint _depth;                            // How deep the times of the elements lean on each other now.

	QuickTime::TimeValue maxTime(ModernMovie &movie, const Common::Array<MovieSyncValue> &values);
	QuickTime::TimeValue syncTime(ModernMovie &movie, const MovieSyncValue &value);
	void collect(Common::Array<int32> &collected, const Common::Array<int32> &dependents) const;
	static bool contains(const Common::Array<int32> &list, int32 index);
	static QuickTime::ComponentResult readValues(const QuickTime::AtomContainer &atoms, QuickTime::AtomContainer::Atom parent, QuickTime::OSType type,
		Common::Array<MovieSyncValue> &values);
	void registerDependents(int32 index, const Common::Array<MovieSyncValue> &values);
};

/** A data reference of the sample of a child movie: the atom of the sample names it with a number. */
struct MovieDataReference {
	int32 id;
	QuickTime::OSType type;
	Common::Array<byte> data;

	MovieDataReference() : id(0), type(0) {}
};

class MovieMediaHandler;

/**
 * A movie that plays in the track: what the sample that names it says about how, and the movie
 * itself. The handler keeps the movie that is on show and the one that is loaded to replace it.
 */
struct MovieChild {
	MovieMediaHandler *owner;
	ModernMovie *movie;
	QuickTime::DataRefEntry reference;          // Where the movie came from.
	QuickTime::AtomContainer sample;            // The sample of the media that the movie came from.
	bool playWhenReady;                         // 'play': start playing when the movie can.
	bool soundEnabled;                          // 'slau': the sound of the movie is played.
	bool followsParentTime;                     // 'slti': the movie is slaved to the time base of the movie that has the track.
	bool inheritsGraphicsMode;                  // 'slgr': the graphics mode of the track is put on the tracks of the movie.
	bool resizeMediaToDuration;                 // 'sltr': the track takes the duration of the movie.
	bool enableFullScreen;                      // 'enfs'.
	bool segmentChanged;                        // The edits of the track changed: the sample is looked at again.
	bool clipApplied;                           // 'clpb' and 'clpd' were applied to the movie.
	bool mediaResized;                          // The track was given the duration of the movie.
	bool showStatusMessage;                     // The movie cannot be shown yet.
	bool hasPosition;                           // 'top ' and 'left' were there.
	bool hasSize;                               // 'ht  ' and 'wd  ' were there.
	int32 layoutTop;
	int32 layoutLeft;
	int32 layoutWidth;
	int32 layoutHeight;
	QuickTime::OSType fit;                      // 'fill', 'hidd', 'meet', 'scro' or 'slic'.
	Common::Rect naturalBounds;
	int32 loadState;
	QuickTime::TimeValue trackStart;                   // Where the sample starts and ends in the track.
	QuickTime::TimeValue trackEnd;
	QuickTime::TimeValue mediaStart;                   // The same in the media.
	QuickTime::TimeValue mediaEnd;
	int64 segmentStart;                         // Where the sample starts in the movie that has the track, in its time scale.
	QuickTime::Fixed editRate;                  // The rate of the edit that the sample is in.
	QuickTime::Fixed rate;                      // The rate at which the movie follows the time base of the track.
	QuickTime::TimeValue durationLimit;
	uint16 backColor[3];
	int32 prerollSeconds;                       // 'prer' (5.02): the movie is kept while the time is this close to it.
	Common::Array<EditMap> savedTrackEdits;     // The edits of the tracks of the movie before 'clpb' and 'clpd' cut them.
	bool hasSavedEdits;

	MovieChild();
};

/**
 * The media handler of tracks that play other movies, {'mhlr', 'moov', 'appl'} (4.1.2 and 5.02): a
 * sample of the media is an atom container that names a movie by a data reference, and says how
 * it is put in the track (its place, its size and how it fits), how it is timed (slaved to the
 * movie or playing alone), whether its sound plays and what part of it is shown.
 *
 * The handler opens the movie that the sample at the time names and the one that the next sample
 * names, so that the movie is there when its time comes; the one that is on show is tasked at every
 * task of the track and drawn into its place. The size of the track is the size that the layout of
 * the sample gives, so that the track covers what the movie shows. The events of the host, the
 * sound, the volume, the balance and the tone are handed to the movie that is on show.
 *
 * The movies are read whole when they are opened, so every movie is playable at once and the
 * messages that the original shows while a movie loads are shown only for a movie that cannot be
 * opened.
 */
class MovieMediaHandler : public GenericMediaHandler {
public:
	/**
	 * @param version  The release; 5.02 keeps a movie for the time that its sample asks, has a
	 *                 graphics mode of its own and a load of a movie with a query.
	 */
	explicit MovieMediaHandler(QuickTime::Version version);
	~MovieMediaHandler() override;

	QuickTime::OSType mediaType() const override { return kMovieMediaType; }
	QuickTime::ComponentResult initialize(MediaHost &host, const MediaInit &init) override;
	QuickTime::ComponentResult setActive(bool active) override;
	QuickTime::ComponentResult setRate(QuickTime::Fixed rate) override;
	QuickTime::ComponentResult preroll(QuickTime::TimeValue movieTime, QuickTime::Fixed rate) override;
	void setActiveSegment(QuickTime::TimeValue start, QuickTime::TimeValue end) override;
	void setPlayHints(uint32 hints, uint32 mask) override;
	void setVolume(int16 volume) override;
	void setBalance(int16 balance) override;
	void displayStateChanged(bool matrix, bool clip) override;
	void graphicsModeChanged() override;
	void trackEdited() override;
	void getTrackOpaque(bool &opaque, bool &usesComposite) const override;
	bool hasCharacteristic(QuickTime::OSType characteristic) const override;
	QuickTime::TimeValue nextInterestingTime(uint32 flags, QuickTime::TimeValue mediaTime, QuickTime::Fixed rate, QuickTime::TimeValue *duration) const override;
	bool handleHostEvent(const Common::Event &event, const Common::Point &where) override;
	void setWiredSink(WiredEventSink *sink) override { _sink = sink; }
	QuickTime::ComponentResult actionsForEvent(const WiredEvent &event, int32 objectId, WiredActionList &list, bool &notHandled) override;
	QuickTime::ComponentResult doIdleActions() override;
	SoundOutput *soundOutput() override;

	// What the media handler answers to the calls of the movies and the programs that use the track

	/** The movie on show, 0 when there is none (MovieMediaGetChildMovie). */
	ModernMovie *childMovie() const { return _child ? _child->movie : nullptr; }

	/** The time scale, the duration, the time, the matrix and the natural bounds of the movie on show (GetCurrentMovieProperties). */
	QuickTime::ComponentResult childTimeScale(QuickTime::TimeScale &scale);
	QuickTime::ComponentResult childDuration(QuickTime::TimeValue &duration);
	QuickTime::ComponentResult childTime(QuickTime::TimeValue &time);
	QuickTime::ComponentResult childMatrix(QuickTime::Matrix &matrix);
	QuickTime::ComponentResult childNaturalBounds(Common::Rect &bounds);

	/** The IDs of the tracks of the movie on show. */
	QuickTime::ComponentResult childTrackIds(Common::Array<int32> &ids);

	/** The media type of a track of the movie on show (GetCurrentTrackProperties). */
	QuickTime::ComponentResult childTrackMediaType(int32 trackId, QuickTime::OSType &type);

	/**
	 * A data reference of the handler, by its ID or, when the ID is 0, by its place in the list
	 * (GetChildMovieDataReference).
	 */
	QuickTime::ComponentResult dataReference(int32 id, int16 index, MovieDataReference &reference, int16 &foundIndex);

	/** Give the handler a data reference under an ID, which a sample can name (SetChildMovieDataReference). */
	QuickTime::ComponentResult setDataReference(int32 id, QuickTime::OSType type, const Common::Array<byte> &data);

	/** Load the movie that a data reference of the handler names and show it at the time of the movie (MovieMediaLoadChildMovieFromDataReference). */
	QuickTime::ComponentResult loadFromDataReference(int32 id);

	/**
	 * The same for a reference to an address, with a query added to the address: "?qtlist=" and the
	 * query with its special characters encoded (5.02).
	 */
	QuickTime::ComponentResult loadFromDataReferenceWithQuery(int32 id, const Common::String &query);

	/**
	 * Work the times of the elements out again and put the tracks of the movie there (selector 0x109): the
	 * handlers of the other tracks of movies of the movie are asked when this one has no list.
	 */
	QuickTime::ComponentResult refreshTiming();

	/** The set of bands of frequency of the tone and level analysis, the levels and the tone, for the tracks of the movie on show. */
	QuickTime::ComponentResult setBassAndTreble(int16 bass, int16 treble);
	QuickTime::ComponentResult getBassAndTreble(int16 &bass, int16 &treble) const;
	QuickTime::ComponentResult setLevelMetering(bool enabled);
	QuickTime::ComponentResult getLevelMetering(bool &enabled) const;
	QuickTime::ComponentResult levelMeterInfo(SoundOutput::LevelMeter &info);
	QuickTime::ComponentResult setEqualizerBands(const Common::Array<uint32> &frequencies);
	QuickTime::ComponentResult equalizerBands(Common::Array<uint32> &frequencies) const;
	QuickTime::ComponentResult equalizerBandLevels(Common::Array<uint8> &levels);

protected:
	QuickTime::ComponentResult idle(QuickTime::TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) override;

private:
	QuickTime::Version _version;
	Common::ScopedPtr<MovieChild> _child;        // The movie on show.
	Common::ScopedPtr<MovieChild> _nextChild;    // The movie that is loaded to replace it.
	Common::Array<MovieDataReference> _references;
	MovieElementList _elements;
	bool _elementsLoaded;
	bool _hasElements;                           // The property atom has a list or says that the movie notifies.
	bool _instantiated;                          // 'inst'.
	Common::ScopedPtr<ChildMovieSound> _sound;
	WiredEventSink *_sink;
	QuickTime::AtomContainer _loadActions;       // What actionsForEvent() hands out.
	ModernRuntime *_runtime;
	Common::String _statusText;                  // The alternate text of a sample that names no movie that can be opened.
	int32 _statusSampleNumber;                   // The sample it came from, counted from 1.

	// What the track was told, which the movie on show is given
	QuickTime::Fixed _rate;
	uint32 _hints;
	int16 _volume;
	int16 _balance;
	int16 _bass;
	int16 _treble;
	bool _meteringEnabled;
	Common::Array<uint32> _bands;
	QuickTime::TimeValue _activeSegmentStart;    // -1 for the whole track.
	QuickTime::TimeValue _activeSegmentDuration;
	bool _childPlaysItself;                      // The controller of the movie reported a rate or a restart; cleared when the rate matches.
	bool _childActivated;                        // A movie was made the one on show since the start of the task.
	bool _internalEdit;                          // The handler is editing tracks of its movie, which is no edit that the track hears of.
	uint _inSelect;                              // Nested prerolls that look for the next movie.
	bool _hasGraphicsMode;                       // 5.02: a graphics mode was set on the track.
	Layer *_image;                               // The picture of the movie before it is drawn into the movie that has the track.
	Common::Rect _box;                           // The rectangle of the track in the coordinates of the movie.
	bool _nextPrerollRead;                       // 5.02: the 'prer' of the next movie was read.
	int32 _nextPrerollSeconds;

	// movie_media.cpp
	void dropImage();
	void drawChild(Layer *target, uint32 &result);
	QuickTime::Matrix placeMatrix(Layer *target);
	void taskChild(MovieChild &child, uint32 flags, uint32 &result);
	bool hasMediaType(ModernMovie &movie, QuickTime::OSType type) const;
	void setSoundSource();
	void dropChild(Common::ScopedPtr<MovieChild> &slot);
	bool currentlyOpaque() const;

	// movie_media_child.cpp
	void loadChildAtMediaTime(QuickTime::TimeValue mediaTime, QuickTime::TimeValue movieTime, bool loadNext, const QuickTime::DataRefEntry *reference);
	void activateChild(MovieChild &child);
	void selectChildAtMovieTime(QuickTime::TimeValue movieTime);
	void selectChildAtMediaTime(QuickTime::TimeValue mediaTime, QuickTime::TimeValue movieTime, bool loadNext);
	void disposeChildIfFarFromTime(Common::ScopedPtr<MovieChild> &slot, QuickTime::TimeValue movieTime);
	bool isChildSegmentChanged(const MovieChild &child) const;
	void readLayoutAtoms(MovieChild &child, const QuickTime::AtomContainer &sample) const;
	void setDataReferencesFromSample(const QuickTime::AtomContainer &sample);
	QuickTime::ComponentResult readSampleAtMediaTime(QuickTime::TimeValue mediaTime, MovieChild &child, QuickTime::AtomContainer &sample);
	void applyClipRange(MovieChild &child, const QuickTime::AtomContainer &sample);
	void resizeMediaToChildDuration(MovieChild &child);
	void saveEditState(MovieChild &child);
	void restoreEditState(MovieChild &child);
	bool sameReference(const MovieChild &first, const MovieChild &second) const;
	void setupChildControls(MovieChild &child);
	void updateLoadingState(MovieChild &child, QuickTime::TimeValue movieTime);
	void readPrerollSeconds(MovieChild &child);
	void setChildDisplayClip(MovieChild &child);

	// movie_media_layout.cpp
	void updateChildBox(MovieChild &child);
	void applySpatialAdjustment(MovieChild &child, bool hasMovie);
	Common::Rect trackRectangle() const;

	// movie_media_time.cpp
	QuickTime::TimeValue parentToChildTime(const MovieChild &child, QuickTime::TimeValue parentTime) const;
	QuickTime::TimeValue childToParentTime(const MovieChild &child, QuickTime::TimeValue childTime) const;
	void computeChildRate(MovieChild &child) const;
	void setupChildTimeBase(MovieChild &child);
	void applyActiveSegment(MovieChild &child);
	void setPlaySelection(MovieChild &child, QuickTime::TimeValue start, QuickTime::TimeValue duration);
	QuickTime::TimeValue maxLoadedTime(const MovieChild &child) const;
	QuickTime::TimeValue parentMovieTime() const;

	// movie_media_elements.cpp
	QuickTime::ComponentResult loadMediaProperties();
	void loadInstantiatedFlag();
	QuickTime::ComponentResult refreshTimingAndElements(bool notifyMedia);

	// movie_media_actions.cpp
	void sendMovieChanged();
	void sendStatusString(const Common::String &text, uint32 flags);
	void sendRestartAtTime(QuickTime::TimeValue time, QuickTime::Fixed rate);
	void sendSetRate(QuickTime::Fixed rate);
	void sendGoToUrl(const Common::String &url);
	void runActionList(const QuickTime::AtomContainer &container);
	static bool childControllerFilter(StandardController &controller, int16 &action, void *parameter, void *refCon);
	bool childAction(MovieChild &child, int16 &action, void *parameter);

	// movie_media_status.cpp
	void drawStatusMessage(Layer *target, const Common::String &text, const uint16 *backColor, int16 frame);
};

/** The factory for the table of the built-in handlers. */
MediaHandlerComponent *createMovieHandlerComponent(const MediaServices &services);

} // End of namespace QuickTimeModern

#endif
