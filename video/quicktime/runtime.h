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

#ifndef VIDEO_QUICKTIME_RUNTIME_H
#define VIDEO_QUICKTIME_RUNTIME_H

#include "common/array.h"
#include "common/events.h"
#include "common/path.h"
#include "common/rational.h"
#include "common/rect.h"
#include "common/stream.h"
#include "common/str.h"
#include "graphics/surface.h"

#include "video/quicktime/common/user_data.h"
#include "video/quicktime/component.h"
#include "video/quicktime/display.h"
#include "video/quicktime/types.h"

class MidiDriver_BASE;

namespace Audio {
class AudioStream;
class Mixer;
}

namespace QuickTimeVr {
class Player;
}

namespace QuickTime {

class Api;
class Runtime;
class Movie;
class Region;
class ResourcePack;
struct SampleDescription;

/**
 * The slider of the volume that pops up while the speaker of the controller is held down. The
 * original shows it in a window of its own beside the movie; a host that has room for it draws this
 * image itself, over its framebuffer.
 */
struct PopupImage {
	/**
	 * Where the original puts the window, in the coordinates of the picture that render() makes. It
	 * lies at the left of the speaker with the thumb under the pointer, so it may reach beyond the
	 * picture on every side.
	 */
	Common::Rect rect;

	/**
	 * The pixels of the window, row by row: rect.width() by rect.height() words of
	 * Graphics::PixelFormat::createFormatRGBA32(), all of them opaque.
	 */
	Common::Array<uint32> pixels;
};

/**
 * Source of time. The default is the system clock; a test injects a manual one
 * and the movie task becomes deterministic.
 */
class Clock {
public:
	virtual ~Clock() {}
	virtual uint32 millis() = 0;
};

/**
 * A data reference of a movie that does not hold its samples (file name, alias,
 * URL).
 */
struct DataRef {
	OSType type;
	Common::String path;
	DataRef() : type(0) {}
};

/**
 * Lets the host map references to its own archives. Without one, only self
 * contained movies open.
 */
class DataRefResolver {
public:
	virtual ~DataRefResolver() {}
	virtual Common::SeekableReadStream *open(const DataRef &ref) = 0; // the caller takes ownership
};

/**
 * The keys that the original configuration file carried, as typed values with
 * the defaults of the original.
 */
struct IniValues {
	bool videoOptimize;
	bool soundForceMono;
	bool soundDisableAutoRateAdjust;
	uint8 soundRateAlgorithm;
	uint8 vrResolution;
	uint32 vrMaxCacheRows;
	bool mpegSearchForHeaders;
	IniValues();
};

/**
 * What a reference movie asks of the machine when it names several places for the same movie
 * (connection speed, language, processor, network). The defaults are those of an ordinary machine
 * of the release.
 */
struct ReferenceSettings {
	uint32 connectionSpeed;      // bytes per second of the connection; 0: the default of the release (2800 in 3.0 and 4.1.2, 5600 in 5.02)
	uint16 preferredLanguage;    // the QuickTime language code that the user chose, 0xFFFF: none
	uint16 systemLanguage;       // the language code of the system, used when no language was chosen
	uint16 cpuRating;            // the rating of the processor (the original's default is 6)
	uint16 cpuRatingFlags;       // the features of the processor that reference movies may exclude
	int16 speedRating;           // the speed of the machine decompressing pictures, 100 to 1000
	bool networkKnown;           // whether networkType is the kind of the network of the machine
	int32 networkType;
	uint32 quickTimeVersion;     // the answer to the movies' question about the version of QuickTime (major version in the first byte); 0: that of the release
	ReferenceSettings() : connectionSpeed(0), preferredLanguage(0xFFFF), systemLanguage(0), cpuRating(6), cpuRatingFlags(0), speedRating(1000),
		networkKnown(false), networkType(0), quickTimeVersion(0) {}
};

struct Options {
	DisplayModel display;
	Clock *timeSource;           // 0: system clock
	DataRefResolver *dataRefs;   // 0: none
	bool dropLateFrames;         // false: ideal CPU, the clock does not move during a task (the default); true: a task reads the live clock
	uint16 taskBudgetMs;         // 0: the release's own value
	ResourcePack *resources;     // graphics of the controller bar; 0: a plain bar
	MidiDriver_BASE *midi;       // General MIDI device for music when no instrument bank is found, 0: none; the host closes it
	Common::String midiName;     // the name of that device, written to the log when the music starts
	Audio::Mixer *mixer;         // where the software synthesizer plays; 0: music goes to midi only
	Common::Path moviePath;      // the movie or its folder: the instrument bank is also looked for there and above it
	IniValues ini;
	ReferenceSettings reference;
	Options() : timeSource(0), dataRefs(0), dropLateFrames(false), taskBudgetMs(0), resources(0), midi(nullptr), mixer(nullptr) {}
};

/**
 * The usage bits of a track (GetTrackUsage): what the track is for. The bit of the enabled flag is
 * not part of the usage.
 */
enum TrackUsageBit {
	kTrackUsageInMovie = 2,
	kTrackUsageInPreview = 4,
	kTrackUsageInPoster = 8
};

/**
 * What GetMediaSample and GetMediaSampleInfo answer for the samples that a media time is in.
 */
struct MediaSample {
	Common::Array<byte> data; // The bytes; only when they were asked for.
	int32 fileOffset;         // Where they are in the file, -1 when the sample has no bytes in it.
	int32 dataSize;
	TimeValue startTime;      // The start of the samples, media time scale.
	TimeValue duration;       // The duration of one sample.
	int32 descriptionIndex;   // Counted from 1.
	int32 sampleCount;
	int16 flags;              // 1: the sample is not a key frame.
	MediaSample() : fileOffset(-1), dataSize(0), startTime(0), duration(0), descriptionIndex(0), sampleCount(0), flags(0) {}
};

/**
 * A track of a movie, as much as a host needs. The calls after the setters are the questions that
 * the original answers about a track and its media; what a release does not offer answers as the
 * default here does.
 */
class Track {
public:
	virtual ~Track() {}
	virtual OSType mediaType() const = 0; // 'vide', 'soun', 'text', 'sprt', 'twen', 'tmcd', ...
	virtual bool enabled() const = 0;
	virtual void setEnabled(bool enabled) = 0;
	virtual int16 layer() const = 0;
	virtual void setLayer(int16 layer) = 0;
	virtual const Matrix &matrix() const = 0;
	virtual void setMatrix(const Matrix &matrix) = 0;
	virtual int16 volume() const = 0;  // 8.8
	virtual void setVolume(int16 volume) = 0;

	/** GetTrackID. */
	virtual uint32 id() const { return 0; }

	/** GetTrackDuration: the movie time that the track covers. */
	virtual TimeValue duration() const { return 0; }

	/** GetTrackOffset: where the track starts in the movie, the length of an empty edit in front. */
	virtual TimeValue offset() const { return 0; }

	/** GetTrackDimensions, 16.16. */
	virtual void dimensions(Fixed &width, Fixed &height) const {
		width = 0;
		height = 0;
	}

	/** SetTrackDimensions, 16.16. */
	virtual void setDimensions(Fixed width, Fixed height) {}

	/** GetTrackUsage and SetTrackUsage: the TrackUsageBit flags. */
	virtual uint32 trackUsage() const { return 0; }
	virtual void setTrackUsage(uint32 usage) {}

	/** GetTrackAlternate: the next track of the alternate group, the track itself when it has no group. */
	virtual Track *alternate() { return this; }

	/** PtInTrack: whether a point of the movie is in the part of the movie that the track shows. */
	virtual bool containsPoint(const Common::Point &where) const { return false; }

	/**
	 * The clip of the track in the coordinates of the track (GetTrackClipRgn, SetTrackClipRgn); a
	 * track with none answers 0, and 0 takes the clip away.
	 */
	virtual const Region *clip() const { return nullptr; }
	virtual void setClip(const Region *clip) {}

	/**
	 * The matte of the track (GetTrackMatte): its area and one byte for each pixel of it, 255 to show
	 * the picture and 0 to hide it.
	 *
	 * @return whether the track has a matte
	 */
	virtual bool getTrackMatte(Common::Rect &bounds, Common::Array<byte> &alpha) const { return false; }

	/** SetTrackMatte: an empty array takes the matte away. */
	virtual void setTrackMatte(const Common::Rect &bounds, const Common::Array<byte> &alpha) {}

	/** The time scale, duration, language and quality of the media (GetMediaTimeScale and the like). */
	virtual TimeScale mediaTimeScale() const { return 0; }
	virtual TimeValue mediaDuration() const { return 0; }
	virtual int16 mediaLanguage() const { return 0; }
	virtual int16 mediaQuality() const { return 0; }

	/** TrackTimeToMediaTime: -1 for a time in which the track has no media. */
	virtual TimeValue trackTimeToMediaTime(TimeValue movieTime) const { return -1; }

	/** GetTrackUserData. */
	virtual UserDataView userData() const { return UserDataView(); }

	/**
	 * GetMediaSample and GetMediaSampleInfo for the sample that a media time is in.
	 *
	 * @param withData  Read the bytes into sample.data; without, only where they are.
	 * @return kNoErr or the error of the call
	 */
	virtual ComponentResult mediaSample(TimeValue mediaTime, bool withData, MediaSample &sample) { return kBadComponentSelector; }

	/**
	 * GetMediaSampleDescription: a description of the media, counted from 1.
	 *
	 * @return it, or 0 for an index that there is none of; the track owns it
	 */
	virtual const SampleDescription *sampleDescription(int32 index) const { return nullptr; }

	/** MediaTimeToSampleNum: the number of the sample that a media time is in, counted from 1, and its start and duration. */
	virtual ComponentResult mediaTimeToSample(TimeValue mediaTime, int32 &sample, TimeValue *start, TimeValue *duration) const { return kBadComponentSelector; }

	/** SampleNumToMediaTime. */
	virtual ComponentResult sampleToMediaTime(int32 sample, TimeValue &start, TimeValue &duration) const { return kBadComponentSelector; }

	/** GetMediaSampleCount: the number of samples. */
	virtual int32 sampleCount() const { return 0; }

	/** GetMediaSyncSampleCount: the number of key frames. */
	virtual int32 syncSampleCount() const { return 0; }

	/**
	 * GetTrackReference: the track that a reference of a kind names, the index counted from 1.
	 *
	 * @return the track, 0 for none
	 */
	virtual Track *trackReference(OSType type, int32 index) { return nullptr; }

	/** GetNextTrackReferenceType: the kind of reference after a kind, the first one for a kind of 0; 0 at the end. */
	virtual OSType nextTrackReferenceType(OSType type) const { return 0; }

	/** GetTrackReferenceCount: the number of tracks that the references of a kind name. */
	virtual int32 trackReferenceCount(OSType type) { return 0; }

	/**
	 * GetTrackPict: the picture that the track alone makes at a movie time, in the coordinates of
	 * the movie. The movie is put back as it was.
	 *
	 * @param error  Receives kNoErr or the error
	 * @return the picture, in the display model of the movie, which the caller frees and deletes
	 */
	virtual Graphics::Surface *pictureAt(TimeValue movieTime, int32 &error) {
		error = kBadComponentSelector;
		return nullptr;
	}
};

enum InterestingFlags {
	kNextTimeMediaSample = 1 << 0,
	kNextTimeMediaEdit = 1 << 1,
	kNextTimeTrackEdit = 1 << 2,
	kNextTimeSyncSample = 1 << 3,
	kNextTimeStep = 1 << 4,
	kNextTimeEdgeOK = 1 << 14,
	kNextTimeIgnoreActiveSegment = 1 << 15
};

/**
 * The numbers of the actions that Movie::doAction() takes, the actions of MCDoAction of the original
 * that work without a window. A parameter is said with the action: a value goes as the integer that
 * is cast to a pointer, a flag that an action gets goes to a byte (to a 16 bit number in the releases
 * before 2.12, to a 32 bit one in 2.12, for the legacy releases). The controller answers what the
 * release of the movie answers for the other numbers.
 */
enum MovieAction {
	kMovieActionPlay = 8,               // The rate, 16.16; 0 stops.
	kMovieActionSetVolume = 14,         // The volume, 8.8.
	kMovieActionGetVolume = 15,         // Receives an int16.
	kMovieActionStep = 18,              // The number of steps, signed.
	kMovieActionSetLooping = 21,
	kMovieActionSetLoopIsPalindrome = 23,
	kMovieActionSetKeysEnabled = 32,
	kMovieActionGetKeysEnabled = 33,
	kMovieActionSetPlaySelection = 34,
	kMovieActionGetPlaySelection = 35,
	kMovieActionSetUseBadge = 36,       // A stopped movie with a hidden bar shows the badge, which shows the bar when it is pressed.
	kMovieActionGetUseBadge = 37,
	kMovieActionSetFlags = 38,          // The flags of the controller.
	kMovieActionGetFlags = 39,          // Receives a uint32.
	kMovieActionSetPlayEveryFrame = 40,
	kMovieActionGetPlayEveryFrame = 41,
	kMovieActionGetPlayRate = 42,       // Receives a Fixed.
	kMovieActionLinkToURL = 59,         // A Common::String with the text of a link; the host of the wired actions opens the address (the modern releases).
	kMovieActionSetVolumeStep = 82      // The step of the keys that raise and lower the volume; 5.02 only.
};

/**
 * The playback controls that the original offered, over both macro engines. One Movie per opened
 * movie. Every time is in the time scale of the movie; rates are 16.16.
 */
class Movie {
public:
	virtual ~Movie() {}

	// geometry and composition
	virtual Common::Rect box() const = 0;
	virtual void setBox(const Common::Rect &box) = 0;
	virtual void setMatrix(const Matrix &matrix) = 0;

	// time
	virtual TimeScale timeScale() const = 0;
	virtual TimeValue duration() const = 0;
	virtual TimeValue getCurrentTime() const = 0;

	/**
	 * The time of the picture that render() gives: the movie time that the last task drew it for. A
	 * host that shows the pictures takes the frame that this time is in, not the one that the time
	 * of the clock is in by the time that the host asks. A movie that does not draw at its tasks
	 * answers getCurrentTime().
	 */
	virtual TimeValue pictureTime() const { return getCurrentTime(); }
	virtual void setCurrentTime(TimeValue time) = 0;
	virtual Fixed rate() const = 0;
	virtual void setRate(Fixed rate) = 0; // negative rates play backwards
	virtual void start() = 0;             // rate = preferred rate
	virtual void stop() = 0;
	virtual bool isDone() const = 0;
	virtual void setLoop(LoopMode mode) = 0;
	virtual void setActiveSegment(TimeValue start, TimeValue duration) = 0;
	virtual void preroll(TimeValue time, Fixed rate) = 0;
	virtual void step(int32 frames) = 0;
	virtual TimeValue nextInterestingTime(uint32 flags, TimeValue from, Fixed rate, TimeValue *duration) const = 0;
	virtual void setPlayHints(uint32 flags, uint32 mask) = 0;

	// activity (SetMovieActive: only an active movie is updated by task()), selection (2.x only:
	// kBadComponentSelector elsewhere) and status
	virtual void setActive(bool active) {}
	virtual bool isActive() const { return false; }
	virtual int32 getSelection(TimeValue &start, TimeValue &duration) const { return kBadComponentSelector; }
	virtual int32 setSelection(TimeValue start, TimeValue duration) { return kBadComponentSelector; }
	virtual int32 status() const { return kNoErr; } // GetMovieStatus: the first error of the tracks, 0 when all is well

	// sound
	virtual int16 volume() const = 0; // 8.8
	virtual void setVolume(int16 volume) = 0;
	virtual Audio::AudioStream *audioStream() = 0; // PCM at the rate of the source, pulled by the mixer; the movie owns it

	// tracks
	virtual uint trackCount() const = 0;
	virtual Track *track(uint index) = 0;

	/** GetMovieTrack: the track with an id; 0 when there is none. */
	virtual Track *trackWithId(uint32 id) { return nullptr; }

	/**
	 * GetMovieIndTrackType: the track of a media type that comes at an index (from 1), or the
	 * one that has a characteristic.
	 *
	 * @param flags  1: by media type, 2: by characteristic, 4: only the tracks that are enabled
	 */
	virtual Track *trackOfType(int32 index, OSType type, uint32 flags) { return nullptr; }

	/** PtInMovie: whether a point, in the coordinates of the movie, is in the movie. */
	virtual bool containsPoint(const Common::Point &where) const { return false; }

	// the header of the movie
	virtual uint32 getCreationTime() const { return 0; }
	virtual uint32 getModificationTime() const { return 0; }
	virtual Fixed getPreferredRate() const { return 0; }
	virtual void setPreferredRate(Fixed rate) {}
	virtual int16 getPreferredVolume() const { return 0; } // 8.8
	virtual void setPreferredVolume(int16 volume) {}
	virtual TimeValue getPosterTime() const { return 0; }
	virtual void setPosterTime(TimeValue time) {}
	virtual void getPreviewTime(TimeValue &start, TimeValue &duration) const {
		start = 0;
		duration = 0;
	}
	virtual void setPreviewTime(TimeValue start, TimeValue duration) {}

	/** GetMovieActiveSegment: a start of -1 is the whole movie. */
	virtual void getActiveSegment(TimeValue &start, TimeValue &duration) const {
		start = -1;
		duration = 0;
	}

	/** GetMoviePreviewMode, SetMoviePreviewMode: whether the tracks for the preview play in place of those for the movie. */
	virtual bool getPreviewMode() const { return false; }
	virtual void setPreviewMode(bool preview) {}

	/**
	 * PlayMoviePreview: play the preview segment from its start to its end, calling a procedure
	 * between the tasks, and put the movie back as it was.
	 *
	 * @param callOut  It answers true to stop; 0 for none
	 */
	virtual void playPreview(bool (*callOut)(void *refCon), void *refCon) {}

	/** The clip of the movie (GetMovieClipRgn, SetMovieClipRgn) and the one of its display (SetMovieDisplayClipRgn). */
	virtual const Region *clip() const { return nullptr; }
	virtual void setClip(const Region *clip) {}
	virtual const Region *displayClip() const { return nullptr; }
	virtual void setDisplayClip(const Region *clip) {}

	/** SetAutoTrackAlternatesEnabled: whether the movie chooses its alternate tracks by itself. */
	virtual void setAutoAlternates(bool enable) {}

	/** SetMovieLanguage: chooses the alternate tracks of the language. */
	virtual void setLanguage(int32 language) {}

	/** GetMovieUserData. */
	virtual UserDataView userData() const { return UserDataView(); }

	/**
	 * GetMoviePict: the picture of the movie at a time, in the display model of the movie.
	 *
	 * @param error  Receives kNoErr or the error
	 * @return the picture, which the caller frees and deletes
	 */
	virtual Graphics::Surface *pictureAt(TimeValue time, int32 &error) {
		error = kBadComponentSelector;
		return nullptr;
	}

	/** GetMoviePosterPict: the picture of the tracks that are in the poster at the poster time. */
	virtual Graphics::Surface *posterImage(int32 &error) {
		error = kBadComponentSelector;
		return nullptr;
	}

	/** ShowMoviePoster: the picture that render() gives is the poster until the movie draws again. */
	virtual void showPoster() {}

	// output
	virtual bool needsRender() const = 0;
	virtual const Graphics::Surface *render() = 0;   // composed frame at the current time, in the display model
	virtual bool paletteChanged() const = 0;
	virtual const byte *palette() const = 0;         // 8-bit models

	// movie controller: the logic and the look of the original (the graphics come from the resource
	// pack)
	virtual void setControllerVisible(bool visible) = 0;
	virtual bool controllerVisible() const = 0;
	virtual Common::Rect controllerRect() const = 0;
	virtual bool handleEvent(const Common::Event &event) = 0; // mouse and keys for the controller; true if it used the event

	/**
	 * MCDoAction: an action for the standard controller of the movie, whether or not its bar is
	 * shown. A movie whose bar was never shown gets a hidden controller, which takes the keys and the
	 * presses of handleEvent() once the host enables the keys (kMovieActionSetKeysEnabled).
	 *
	 * @return what the controller answers: true when it took the action or answered a question
	 */
	virtual ComponentResult doAction(int16 action, void *parameter) { return 0; }

	/**
	 * The slider of the volume while the speaker of the controller is held down: where the original
	 * has its window and the pixels in it. A host that draws it itself calls this after every
	 * render() and gets the same slider that render() would draw, at the place of the original.
	 *
	 * @return whether the slider is up
	 */
	virtual bool popupImage(PopupImage &image) { return false; }

	/**
	 * Whether render() draws the slider of the volume into its picture, as it does by default. The
	 * slider then lies wholly inside the picture, as the original pins its window inside the
	 * screen, and the pointer works on the window where it is drawn. Without it the picture has no
	 * slider and popupImage() is the only way to see it; the window is then the one of the original
	 * wherever it reaches.
	 */
	virtual void setPopupInSurface(bool inSurface) {}

	/**
	 * Whether the movie sets the cursor of the system itself, which is the default. A movie of
	 * QuickTime VR then puts its cursors on the cursor manager while the pointer is over its view
	 * and takes them off when the pointer leaves, the button is released, or the movie goes. A
	 * host that sets cursors itself switches this off and asks the player for cursor() and
	 * cursorImage().
	 */
	virtual void setManageCursor(bool manage) {}

	/**
	 * Whether the wired actions of the movie run: the actions that the sprites, the tracks and the
	 * scripts of a QuickTime VR node carry and that the controller and the events of the host start.
	 * They are off when the movie is opened; a host that wants them on switches them on before it
	 * renders or hands events over. The clicks, the pointer and the keys that the host gives to
	 * handleEvent() reach them first.
	 */
	virtual void enableWiredActions(bool enable) {}

	/**
	 * The player of a QuickTime VR movie: its nodes, its view and its hot spots.
	 * A movie that holds no QuickTime VR answers 0. The player belongs to the
	 * movie and goes with it.
	 *
	 * The movie shows the view that the player has. The player acts while the
	 * runtime does its task() (a drag goes on, the pointer is over a hot spot)
	 * for a movie that is active, so a host that lets the user turn the view
	 * calls setActive(true), passes the mouse and the keys to handleEvent(),
	 * calls task() at every pass of its loop and takes the picture with render().
	 * The keys work once the controller has been shown.
	 *
	 * An object movie shows the tracks as the file gives them until the host asks
	 * for the player, sends it an event or shows the controller: from then on its
	 * view moves the movie to the frame of the view.
	 */
	virtual QuickTimeVr::Player *vr() { return nullptr; }
};

/**
 * The single object a host creates. The version decides which macro engine runs (QuickTimeLegacy
 * for 1.1 to 2.12, QuickTimeModern for 3.0 and later) and how the releases differ.
 */
class Runtime {
public:
	/**
	 * Make the runtime of a release.
	 *
	 * @return the runtime, or 0 when the release is not known or does not work at the depth of
	 *         options.display (see supportsDepth())
	 */
	static Runtime *create(Version version, const Options &options);

	/**
	 * Whether a release works at a display depth: the movies of the original open and draw at
	 * 1, 2, 4, 8, 15, 16, 24 and 32 bits in every release, and at no other depth.
	 */
	static bool supportsDepth(Version version, uint depth);
	virtual ~Runtime();

	Version version() const { return _version; }
	const Options &options() const { return _options; }

	/**
	 * The calls of the QuickTime SDK under their names (video/quicktime/api.h). The runtime makes it
	 * when it is first asked for and keeps it until it is destroyed.
	 */
	Api &api();

	/**
	 * Registration of components that a game reimplemented (a codec, a data
	 * handler, a controller...).
	 */
	virtual ComponentManager &components() = 0;

	/**
	 * The stream stays owned by the caller unless the flag says otherwise.
	 *
	 * A reference movie or a shortcut movie opens the movie that it names, through the data
	 * reference resolver of the options (releases from 3.0).
	 */
	virtual Movie *openMovie(Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose) = 0;

	/**
	 * Open a movie that a Macintosh made in two parts: the header is the 'moov' resource of the
	 * resource fork and the samples are in the data fork. A resource fork without a 'moov'
	 * resource is not looked at further and the data fork opens as openMovie() does. A release
	 * that has no such movies opens the data fork only.
	 *
	 * Both streams stay owned by the caller unless the flag says otherwise; the resource fork is
	 * not read after this call returns.
	 */
	virtual Movie *openMovieFromForks(Common::SeekableReadStream *dataFork, Common::SeekableReadStream *resourceFork, DisposeAfterUse::Flag dispose) {
		if (resourceFork && dispose == DisposeAfterUse::YES)
			delete resourceFork;

		return openMovie(dataFork, dispose);
	}
	virtual void closeMovie(Movie *movie) = 0;

	/**
	 * MoviesTask: advances every playing movie to the clock's time, within the
	 * task budget.
	 */
	virtual void task() = 0;

	/**
	 * MoviesTask of one movie: a host that plays a single movie names it at every
	 * step, so that the order in which task() visits the movies does not matter to
	 * it. A runtime that has no such call updates what task() updates.
	 */
	virtual void taskMovie(Movie *) { task(); }

	/**
	 * The sticky error mechanism callers poll: the last error (cleared by
	 * reading) and the first since the last clear.
	 */
	virtual int32 getMoviesError() { return kNoErr; }
	virtual int32 getMoviesStickyError() { return kNoErr; }
	virtual void clearMoviesStickyError() {}

protected:
	Runtime(Version version, const Options &options) : _version(version), _options(options), _api(nullptr) {}

	Version _version;
	Options _options;

private:
	Api *_api;
};

} // End of namespace QuickTime

#endif
