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

#ifndef VIDEO_QUICKTIME_LEGACY_MOVIE_H
#define VIDEO_QUICKTIME_LEGACY_MOVIE_H

#include "common/array.h"
#include "common/ptr.h"
#include "common/stream.h"

#include "video/quicktime/legacy/controller.h"
#include "video/quicktime/legacy/geometry.h"
#include "video/quicktime/legacy/media.h"
#include "video/quicktime/legacy/output.h"
#include "video/quicktime/legacy/timebase.h"
#include "video/quicktime/runtime.h"

namespace QuickTime {
class FrameSchedule;
}

namespace QuickTimeLegacy {

class DataReader;
class LegacyMovie;
class LegacyRuntime;
class Picture;
class SoundMedia;
class VideoMedia;

/**
 * A track of a legacy movie as the host sees it: the flags and matrix of its
 * header, and the player that plays it.
 *
 * The legacy toolbox had no calls to change the layer, the matrix or the
 * volume of a track: those setters record kFeatureUnsupported and change
 * nothing. The movie owns the track; the track owns its player.
 */
class LegacyTrack : public QuickTime::Track {
public:
	LegacyTrack(LegacyMovie &movie, MediaPlayer *player, uint32 trackId, bool enabled, int16 layer, const QuickTime::Matrix &matrix);
	~LegacyTrack() override;

	OSType mediaType() const override;
	bool enabled() const override { return _enabled; }

	/**
	 * SetTrackEnabled. The movie hears of it: the visual kinds change the
	 * mask of the tracks that are drawn and a sound track hands the output
	 * to the next one.
	 */
	void setEnabled(bool enabled) override;
	int16 layer() const override { return _layer; }
	void setLayer(int16 layer) override;
	const QuickTime::Matrix &matrix() const override { return _matrix; }
	void setMatrix(const QuickTime::Matrix &matrix) override;

	/** The movie volume for the kinds that play sound, 0 for the others. */
	int16 volume() const override;
	void setVolume(int16 volume) override;

	MediaPlayer *player() const { return _player.get(); }
	PlayerKind kind() const { return _player->kind(); }
	uint32 id() const override { return _trackId; }

	/**
	 * The track of the parsed movie that this one plays: what the questions about the media (its time
	 * scale, its language, its descriptions) are answered from. Set by the runtime.
	 */
	void setInfo(const QuickTime::TrackInfo *info) { _info = info; }
	const QuickTime::TrackInfo *info() const { return _info; }

	// The questions of the toolbox of 2.01 and 2.12 about a track and its media. 1.1 has none of them.

	/** GetTrackDimensions: 2.01 and 2.12 answer 0 and 0 for every track. */
	void dimensions(Fixed &width, Fixed &height) const override;

	/** PtInTrack: the releases that have it never find the point in the track. */
	bool containsPoint(const Common::Point &where) const override { return false; }

	TimeScale mediaTimeScale() const override;
	int16 mediaLanguage() const override;

	/** TrackTimeToMediaTime: the movie time scaled to the time scale of the media. */
	TimeValue trackTimeToMediaTime(TimeValue movieTime) const override;

	/** GetMediaSample and GetMediaSampleInfo for the video and the sound tracks. */
	ComponentResult mediaSample(TimeValue mediaTime, bool withData, QuickTime::MediaSample &sample) override;
	const QuickTime::SampleDescription *sampleDescription(int32 index) const override;

	/** GetTrackPict: the video track makes the picture of the movie; another kind of track has none. */
	Graphics::Surface *pictureAt(TimeValue movieTime, int32 &error) override;

	/**
	 * The size of the track header, 16.16. With the matrix of the track and
	 * the one of the movie it gives the box of a visual track.
	 */
	void setSize(Fixed width, Fixed height) {
		_width = width;
		_height = height;
	}
	Fixed width() const { return _width; }
	Fixed height() const { return _height; }

	/**
	 * Return where the track sits in the movie box, as fractions of it.
	 *
	 * SetMovieBox moves the track by them.
	 */
	RectFractions &fractions() { return _fractions; }

	/**
	 * The concrete players of the kinds that the movie has to ask for more
	 * than the player interface offers. Set by the runtime for the players
	 * it builds with the factories; 0 for any other player.
	 */
	void setVideo(VideoMedia *video) { _video = video; }
	void setSound(SoundMedia *sound) { _sound = sound; }
	VideoMedia *video() const { return _video; }
	SoundMedia *sound() const { return _sound; }

private:
	LegacyMovie &_movie;
	Common::ScopedPtr<MediaPlayer> _player;
	uint32 _trackId;
	const QuickTime::TrackInfo *_info;
	bool _enabled;
	int16 _layer;
	QuickTime::Matrix _matrix;
	Fixed _width;
	Fixed _height;
	RectFractions _fractions;
	VideoMedia *_video;
	SoundMedia *_sound;
};

/**
 * A movie of the legacy engine: the state of the movie record of the
 * original, the time model, the toolbox calls and the list of tracks.
 *
 * It is the MediaHost of its players. The runtime owns it (closeMovie deletes
 * it); it owns its tracks, the parsed atoms, the data stream and the output
 * surface. It is not re-entrant: the host calls it from one thread (the
 * audio thread only drains the sound queue).
 */
class LegacyMovie : public QuickTime::Movie, public MediaHost {
public:
	/**
	 * @param info  The parsed atoms; the players borrow the tracks it holds,
	 *              so it must not change while the movie exists. May be null
	 *              for a movie that is built by hand (the tests).
	 */
	LegacyMovie(LegacyRuntime &runtime, Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose, const Common::SharedPtr<QuickTime::MovieInfo> &info);
	~LegacyMovie() override;

	/**
	 * Takes a track. Tracks are kept in the order of the track list of the
	 * toolbox: video, MPEG, music, text, every sound track, sprite. Called by
	 * LegacyRuntime::openMovie, once for each track.
	 */
	void addTrack(LegacyTrack *track);

	/**
	 * The end of the loader of the original, called once after the last
	 * track: the boxes of the visual tracks and the movie box, the enabled
	 * mask, the active segment, the first restart at @p startTime and the
	 * initial volume.
	 */
	void finishAssembly(TimeValue startTime);

	/**
	 * Hand the movie a file that the data references of its tracks point to. The movie reads it
	 * through a reader of its own and deletes the stream when it goes.
	 *
	 * @param name    The name of the file, as dataRefPath() gives it.
	 * @param stream  The file.
	 */
	void addExternalFile(const Common::String &name, Common::SeekableReadStream *stream);

	/** The reader of the movie's own file, 0 when it has none. */
	DataReader *reader() const { return _reader; }

	// Geometry and composition

	Common::Rect box() const override { return _output.box(); }

	/**
	 * SetMovieBox: every visual track keeps its place in proportion to the
	 * box. Needs a visual track (kNoVideoTrackInMovie); a box that is turned
	 * inside out is kInvalidRect.
	 */
	void setBox(const Common::Rect &box) override;

	/** The legacy toolbox has no such call: records kFeatureUnsupported. */
	void setMatrix(const QuickTime::Matrix &matrix) override;

	// Time

	TimeScale timeScale() const override { return _time.timeScale(); }
	TimeValue duration() const override { return _time.duration(); }
	TimeValue getCurrentTime() const override;

	/**
	 * SetMovieTime: restartSystem(time). The 2.x releases also forget that the
	 * movie was prerolled.
	 */
	void setCurrentTime(TimeValue time) override;
	Fixed rate() const override { return _time.rate(); }

	/** SetMovieRate: LegacyScheduler::setRate(). */
	void setRate(Fixed rate) override;

	/** The host entry of the original: the preferred rate, then active. */
	void start() override;

	/** Inactive, then rate 0. */
	void stop() override;

	/** IsMovieDone: outside the active segment in the playing direction. */
	bool isDone() const override;

	/**
	 * What the standard controller does when the movie ran out of its active
	 * segment: loop or turn around, depending on the mode. The 2.12 controller
	 * also gives the movie the loop play hint.
	 */
	void setLoop(QuickTime::LoopMode mode) override;

	/** SetMovieActiveSegment: a start of -1 makes the whole movie active. */
	void setActiveSegment(TimeValue start, TimeValue duration) override;
	void preroll(TimeValue time, Fixed rate) override;

	/**
	 * Move by @p frames frames of the video track: the time of that frame,
	 * then restartSystem().
	 */
	void step(int32 frames) override;
	TimeValue nextInterestingTime(uint32 flags, TimeValue from, Fixed rate, TimeValue *duration) const override;
	void setPlayHints(uint32 flags, uint32 mask) override;

	// Sound

	int16 volume() const override { return _volume; }

	/**
	 * SetMovieVolume: the volume is clamped to [-256, 256] and handed to the
	 * sound tracks, the music and the MPEG track.
	 */
	void setVolume(int16 volume) override;

	/** The stream of the first enabled sound track, 0 when there is none. */
	Audio::AudioStream *audioStream() override;

	// What the toolbox answers about the movie

	/** PtInMovie: the box of the movie holds the point. */
	bool containsPoint(const Common::Point &where) const override;

	/** The times of the header; the releases add the hour that the loader takes away and the years that it moves the epoch by. */
	uint32 getCreationTime() const override;
	uint32 getModificationTime() const override;
	Fixed getPreferredRate() const override { return _info ? _info->preferredRate : 0; }
	int16 getPreferredVolume() const override { return _info ? _info->preferredVolume : 0; }
	TimeValue getPosterTime() const override { return _info ? _info->posterTime : 0; }

	/** GetMovieActiveSegment: a movie that is active as a whole answers a start of -1. */
	void getActiveSegment(TimeValue &start, TimeValue &duration) const override;
	QuickTime::UserDataView userData() const override;
	QuickTime::Track *trackOfType(int32 index, OSType type, uint32 flags) override;

	/** GetMoviePict and GetMoviePosterPict as pictures of the display of the movie. */
	Graphics::Surface *pictureAt(TimeValue time, int32 &error) override;
	Graphics::Surface *posterImage(int32 &error) override;

	// Tracks

	uint trackCount() const override { return _tracks.size(); }
	QuickTime::Track *track(uint index) override;

	// Output

	bool needsRender() const override { return _output.needsRender() || _stale || (_controller && _controller->needsDraw()); }

	/**
	 * Hands the surface out and clears the damage. A movie that is not
	 * active is not driven by task(): when its state changed since the last
	 * update (setCurrentTime, preroll, invalidate, setBox...) one forced task
	 * runs first at the clock reading of the call, so that setCurrentTime()
	 * followed by render() shows the frame of that time.
	 */
	const Graphics::Surface *render() override;

	/**
	 * Tell whether the palette changed in the picture that the last render()
	 * handed out, against the picture before it.
	 *
	 * The host reads this and palette() after render(), and each change is
	 * reported once.
	 */
	bool paletteChanged() const override { return _paletteReported; }
	const byte *palette() const override { return _output.palette(); }

	// The standard controller

	/**
	 * Show or hide the standard controller. A visible controller adds its bar
	 * under the picture that render() hands out. The controller is made when it
	 * is shown or hidden for the first time, and takes the keyboard and has no
	 * grow box; a movie that shows it becomes active, as it is for a player.
	 */
	void setControllerVisible(bool visible) override;
	bool controllerVisible() const override;

	/**
	 * The rectangle of the bar in the picture that render() hands out; empty
	 * while the controller is hidden.
	 */
	Common::Rect controllerRect() const override;
	bool popupImage(QuickTime::PopupImage &image) override;
	void setPopupInSurface(bool inSurface) override;

	/**
	 * Mouse and key events for the controller; positions are in the coordinates
	 * of the picture.
	 */
	bool handleEvent(const Common::Event &event) override;

	/**
	 * The standard controller of the movie, 0 until it was shown or hidden for
	 * the first time, or until an action was given to the movie.
	 */
	StandardController *controller() { return _controller.get(); }

	/** MCDoAction on the standard controller of the movie; a movie without one gets a hidden one. */
	QuickTime::ComponentResult doAction(int16 action, void *parameter) override;

	// Additions of the legacy toolbox to the public Movie

	/** SetMovieActive: only a scheduled movie is updated by task(). */
	void setActive(bool active) override;
	bool isActive() const override { return _active; }

	/**
	 * The selection of the movie header. Every release can read it;
	 * it can be set in 2.01 and 2.12 only.
	 */
	int32 getSelection(TimeValue &start, TimeValue &duration) const override;
	int32 setSelection(TimeValue start, TimeValue duration) override;

	/**
	 * GetMovieStatus: the first answer that is not zero, in kOpStatus order.
	 */
	int32 status() const override;

	/**
	 * GetMoviePict: the picture of the video track at a movie time, in the box of the movie.
	 *
	 * @param error  Receives 0, or the error; no picture and no error for a time without a sample
	 * @return the picture, which the caller owns, or 0
	 */
	Picture *moviePicture(TimeValue time, int32 &error);

	/** GetMoviePosterPict: the picture at the poster time of the movie. */
	Picture *posterPicture(int32 &error);

	/**
	 * UpdateMovie: every visual track draws again at the next update, even
	 * where its sample did not change.
	 */
	void invalidate();

	/**
	 * GetMovieDataSize: the bytes of the media in [start, start + duration).
	 * Records kInvalidTime or kInvalidDuration and answers 0 for a range
	 * that is not inside the movie.
	 */
	int32 dataSize(TimeValue start, TimeValue duration);

	// What the scheduler and the players need of the movie

	LegacyRuntime &runtime() { return _runtime; }
	MovieTimeBase &timeBase() { return _time; }

	/**
	 * Restarts the movie clock at @p start: the base pair, the players in
	 * kOpRestart order, the correction of the original, the preroll of 2.x and
	 * the alarm.
	 */
	void restartSystem(TimeValue start);

	/**
	 * Asks for the next update: the alarm is the earlier of @p wantedClock
	 * (capped to 500 ms ahead) and the next sample boundary of the video
	 * track.
	 */
	void scheduleUpdate(uint32 wantedClock);

	/**
	 * Return the players of the movie in the order of one operation; only the
	 * kinds that exist.
	 */
	Common::Array<MediaPlayer *> players(MovieOperation operation) const;

	/** Return every player of a kind, in track order. */
	Common::Array<MediaPlayer *> playersOfKind(PlayerKind kind) const;

	/**
	 * Fixes the clock reading that every player of a task sees. With
	 * Options::dropLateFrames the readings stay live.
	 */
	void beginTask(uint32 now);
	void endTask();

	/**
	 * Tell whether a task runs on the movie: it does on an active movie, or on
	 * one that render() forces to run once.
	 */
	bool taskRuns() const { return _active || _forcedTask; }
	void setForcedTask(bool forced) { _forcedTask = forced; }

	/**
	 * Return the visual tracks that are enabled, as a mask: video 1, text 2,
	 * MPEG 4, sprite 8.
	 */
	uint32 enabledMask() const { return _enabledMask; }

	/**
	 * The enabled flag of a track changed: the mask of the visual tracks that
	 * are drawn follows it, and the players that care are told.
	 */
	void trackEnabledChanged(LegacyTrack *track, bool enabled);

	bool prerollDone() const { return _prerollDone; }
	void setPrerollDone(bool done) { _prerollDone = done; }
	uint32 playHints() const { return _hints; }
	bool updatePending() const { return _updateFlag; }
	void markStale() { _stale = true; }
	void clearStale() { _stale = false; }
	void clearUpdatePending() { _updateFlag = false; }

	/**
	 * The part of UpdateMovie that the task of the movie performs: what the
	 * movie box shows outside the boxes of the visual tracks is filled with
	 * the background.
	 */
	void fillExposed();

	/**
	 * What the controller of the release does after a task when the movie ran
	 * past the active segment: loop, or turn around (setLoop). A movie that has a
	 * standard controller lets the controller idle too: it brings the bar up to
	 * date and stops a movie that played to its end.
	 */
	void handleEndOfSegment();

	/**
	 * Return the frame schedule of the video track, 0 when the movie has none.
	 */
	const QuickTime::FrameSchedule *videoSchedule() const;

	// MediaHost

	QuickTime::Version version() const override;
	const QuickTime::Options &options() const override;
	const FixMath &math() const override;
	QuickTime::ComponentManager &components() override;
	Common::SeekableReadStream *dataStream() override { return _stream.get(); }
	DataReader *dataReader(const QuickTime::TrackInfo &track) override;
	MovieOutput &output() override { return _output; }
	QuickTime::Clock &timeSource() override;
	PlayState playState() const override;
	const MovieTimeBase &timeBase() const override { return _time; }
	void setError(int32 error) override;
	void updateSound() override;

private:
	enum {
		kVisualVideo = 1,
		kVisualText = 2,
		kVisualMpeg = 4,
		kVisualSprite = 8
	};

	uint32 clockNow() const;
	void layoutTracks();
	void setMovieBox(const Common::Rect &box);
	void placeTracks(const Common::Rect &box);
	void applyActiveSegment();
	void goToTime(TimeValue time);
	void wrapAtEnd();
	void linkSoundTracks();
	bool hasVisualTrack() const;
	LegacyTrack *visualTrack(uint32 bit) const;
	LegacyTrack *firstEnabledSoundTrack() const;
	static uint32 visualBitOf(PlayerKind kind);

	struct ExternalFile {
		Common::String name;
		DataReader *reader;
	};

	LegacyRuntime &_runtime;
	Common::DisposablePtr<Common::SeekableReadStream> _stream;
	DataReader *_reader;                  // Of the stream of the movie.
	Common::Array<ExternalFile> _external; // The files of the data references that point elsewhere.
	Common::SharedPtr<QuickTime::MovieInfo> _info;
	MovieTimeBase _time;
	MovieOutput _output;
	Common::Array<LegacyTrack *> _tracks; // Owned.
	QuickTime::LoopMode _loop;
	QuickTime::Matrix _matrix;            // The movie matrix of the header.
	TimeValue _selectionStart;
	TimeValue _selectionDuration;
	uint32 _hints;                        // SetMoviePlayHints, kept by the releases that keep them.
	int16 _volume;                        // 8.8.
	bool _active;
	bool _prerollDone;
	bool _updateFlag;
	bool _popupInSurface;                 // The controller draws the slider of the volume into the picture.
	bool _stale;                          // State that the picture depends on has changed.
	bool _paletteReported;                // What paletteChanged() answers.
	bool _inTask;
	bool _forcedTask;
	uint32 _taskClock;
	uint32 _enabledMask;
	RectFractions _otherBoxes[16];        // The movie box at loading, by enabled mask.
	Common::Array<Common::Rect> _covered; // Boxes of the enabled tracks at the last SetMovieBox.
	Common::ScopedPtr<StandardController> _controller;
};

} // End of namespace QuickTimeLegacy

#endif
