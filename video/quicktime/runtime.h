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

class Runtime;
class Movie;
class ResourcePack;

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

/** A track of a movie, as much as a host needs. */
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
	virtual ~Runtime() {}

	Version version() const { return _version; }
	const Options &options() const { return _options; }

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
	Runtime(Version version, const Options &options) : _version(version), _options(options) {}

	Version _version;
	Options _options;
};

} // End of namespace QuickTime

#endif
