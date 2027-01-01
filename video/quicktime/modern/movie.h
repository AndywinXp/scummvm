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

#ifndef VIDEO_QUICKTIME_MODERN_MOVIE_H
#define VIDEO_QUICKTIME_MODERN_MOVIE_H

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/modern/compositor.h"
#include "video/quicktime/modern/controller.h"
#include "video/quicktime/modern/sound.h"
#include "video/quicktime/modern/timebase.h"
#include "video/quicktime/modern/track.h"
#include "video/quicktime/runtime.h"

namespace QuickTimeModern {

class ModernRuntime;
class VrSupport;
class WiredEngine;
class WiredEventSink;

/**
 * The play hints of SetMoviePlayHints (Movies.h of the SDK); the movie hands
 * them to the handlers of its tracks.
 */
enum PlayHint {
	kHintScrubMode = 1 << 0,
	kHintLoop = 1 << 1,
	kHintUseScreenBuffer = 1 << 5,
	kHintAllowInterlace = 1 << 6,
	kHintUseSoundInterp = 1 << 7,
	kHintHighQuality = 1 << 8,
	kHintPalindrome = 1 << 9,
	kHintInactive = 1 << 11,
	kHintOffscreen = 1 << 12,
	kHintDontDraw = 1 << 13,
	kHintAllowBlacklining = 1 << 14
};

/**
 * The flags a movie task is given (TaskMovie): they are passed on to the media
 * handlers with the task flags of media.h that the movie adds.
 */
enum MovieTaskFlag {
	kMovieTaskSkipActions = 0x0200,
	kMovieTaskScreenLocked = 0x0400,
	kMovieTaskChildMovie = 0x1000   // A movie that plays in a track of another one: it does not run the idle actions first.
};

/**
 * A movie of the modern engine: the movie record of the toolbox, its time
 * base, its tracks and the picture they make.
 *
 * Time. The movie has a time base; its clock is the system clock, or the
 * sound clock of the first track whose handler offers one. The rate of the
 * movie is the rate of the time base, the time of the movie its time, the end
 * of the active segment its stop time. The movie watches its time base with
 * two callbacks that re-arm themselves: when the rate changes it tells every
 * enabled handler the new effective rate and marks the tracks for evaluation if
 * the direction turned; when the time is set it tells every handler that the
 * time jumped. SetMovieRate prerolls the handlers first when the rate goes from
 * 0 to something else and the rate was not prepared (a rate of the preroll
 * that equals the new rate counts as prepared once), stores the rate in the
 * time base and lets the callbacks do the rest. Start makes the movie active,
 * prepares the handlers at the current time with the preferred rate and sets
 * that rate; stop only sets the rate to 0 (the movie stays active).
 *
 * Tracks. The tracks that show media at the movie time are the active ones, in
 * a list sorted by layer from the highest number (at the back) to the lowest,
 * tracks of one layer in file order; the tracks that change their own matrix
 * come before the others. The movie works the list out again when a track, the
 * layer, the usage or an edit changed (trackEvaluationDirty) or when the movie
 * time passes the earliest time at which a track starts or stops showing media
 * (nextTrackTaskTime): a track that stops showing media has the area it
 * covered erased with the background (the uncovering), one that starts is
 * primed first.
 *
 * Pictures. The movie draws straight into the surface of its compositor: the
 * handlers of the tracks draw into it from the back to the front. A track
 * whose pictures hide nothing (a blend or transparent mode, a matte, alpha)
 * makes the area it covers a composite area: before the tracks that meet a
 * changed part of it draw again, the part is erased with the background, and
 * every track that is not drawn straight over opaque ones is told to draw
 * again (the flag kTaskVisible). The composite layer of the compositor is not
 * used.
 *
 * Task. task() of the runtime calls taskMovie() of each active movie. It reads
 * the time base, clips the time to the duration, adds the at-end flag when the
 * time is at the end of the active segment, evaluates the tracks, and calls
 * the task of the handler of every active track from the back to the front.
 * Whether any track drew tells the host that the picture changed
 * (needsRender). After the task the loop policy acts if the movie ran out of
 * its range.
 *
 * It is not re-entrant: from 4.1.2 a task that is asked for while the movie is in one
 * does nothing, 3.0 would run it again.
 */
class ModernMovie : public QuickTime::Movie {
public:
	typedef void (*DrawingCompleteProc)(ModernMovie &movie, void *refCon);

	/**
	 * @param runtime  The owner.
	 * @param info     The parsed movie; the movie keeps it and the tracks
	 *                 borrow what it holds.
	 * @param dataRef  The reference of the movie's own data, kStreamDataRefType.
	 * @param streamId The entry of the StreamTable that the reference names; the
	 *                 movie removes it when it goes.
	 */
	ModernMovie(ModernRuntime &runtime, const Common::SharedPtr<QuickTime::MovieInfo> &info, const QuickTime::DataRef &dataRef, uint32 streamId);
	~ModernMovie() override;

	/**
	 * Build the movie from its parsed atoms, as the loader of the toolbox does:
	 * the tracks in file order, each with its edits, clip, matte and media; the
	 * data source and the handler of every media; the alternates; the master
	 * clock; the box; the first evaluation of the tracks.
	 *
	 * A track whose media or handler cannot be opened is disabled and left in
	 * the movie, as the original does (the error is recorded). A movie that
	 * ends up with no track that can play is not an error.
	 *
	 * @return kNoErr, or the error that makes the movie unusable
	 */
	QuickTime::ComponentResult assemble();

	// Geometry and composition

	/**
	 * The box of the movie: the union of the bounds of the tracks that show
	 * media now, through the movie matrix (GetMovieBox). The surface of the
	 * compositor has this box: the movie resizes it when an evaluation of the
	 * tracks changes the box.
	 */
	Common::Rect box() const override;

	/**
	 * SetMovieBox: the matrix of the movie is rewritten so that the box that
	 * the movie has now maps onto the new one (the scale and the translation of
	 * a matrix that is not rotated; a rotated matrix is reset first).
	 */
	void setBox(const Common::Rect &box) override;

	/**
	 * SetMovieMatrix: every track is evaluated again and the picture is
	 * damaged.
	 */
	void setMatrix(const QuickTime::Matrix &matrix) override;

	const QuickTime::Matrix &matrix() const { return _matrix; }

	/**
	 * The clip region of the movie, in the coordinates of the movie; only what it holds is shown.
	 *
	 * @return the region, or 0 when the movie has none
	 */
	const QuickTime::Region *clip() const override { return _hasClip ? &_clip : nullptr; }

	/**
	 * The bounds of the movie before any matrix (GetMovieNaturalBoundsRect).
	 */
	Common::Rect naturalBounds() const;

	// Time

	QuickTime::TimeScale timeScale() const override { return _info->timeScale; }

	/**
	 * The duration of the movie: the longest of its tracks (the duration of the
	 * header for a movie without tracks).
	 */
	QuickTime::TimeValue duration() const override { return _duration; }
	/** The time of the movie: the time base is read every time. */
	QuickTime::TimeValue getCurrentTime() const override;

	/**
	 * The time that the last task read: what the picture of the movie is for, until something moves
	 * the movie (a new time, a rate, a segment, a clock); before and after that it is the time of
	 * the time base.
	 */
	QuickTime::TimeValue pictureTime() const override;

	/**
	 * SetMovieTime: the time base is set and the handlers are told that the
	 * time jumped.
	 */
	void setCurrentTime(QuickTime::TimeValue time) override;
	QuickTime::Fixed rate() const override;

	/** SetMovieRate, in the order described for the class. */
	void setRate(QuickTime::Fixed rate) override;

	/** StartMovie. */
	void start() override;

	/** StopMovie: the rate becomes 0. */
	void stop() override;

	/**
	 * IsMovieDone: the time base is past its stop time, or before its start time
	 * when it plays backwards).
	 */
	bool isDone() const override;

	/** Set the loop mode of the standard controller: see LoopPolicy. */
	void setLoop(QuickTime::LoopMode mode) override;

	/**
	 * SetMovieActiveSegment: the start and the stop time of the time base, and
	 * the handlers; a start of -1 is the whole movie.
	 */
	void setActiveSegment(QuickTime::TimeValue start, QuickTime::TimeValue duration) override;

	/**
	 * PrerollMovie: updateTrackMediaTimes with the rate; a rate of 1 (the
	 * integer) counts as 0, as in the original.
	 */
	void preroll(QuickTime::TimeValue time, QuickTime::Fixed rate) override;

	/**
	 * Move by interesting times that are frames (GetMovieNextInterestingTime
	 * with nextTimeStep over the visual tracks), the sign giving the direction.
	 */
	void step(int32 frames) override;

	/**
	 * GetMovieNextInterestingTime over the tracks that are enabled and visual
	 * (the characteristic 'eyes'): each track looks through its edits for what
	 * the flags ask (findNextInterestingMovieTime()) and the nearest answer in the
	 * direction of the rate wins, if the pictures that the movie shows at it are
	 * not the ones that it shows at the time asked from; the first time of the movie
	 * that shows a sample is the answer for it, which is not always the time that the
	 * start of the sample converts to. The time found is cut to the active segment
	 * of the movie unless the flags say to ignore it.
	 */
	QuickTime::TimeValue nextInterestingTime(uint32 flags, QuickTime::TimeValue from, QuickTime::Fixed rate, QuickTime::TimeValue *duration) const override;

	/**
	 * GetMovieNextInterestingTime: the search of nextInterestingTime() over the tracks that are
	 * enabled and are of one of the media types, or have one of the characteristics, in the list;
	 * an empty list takes every enabled track.
	 */
	QuickTime::TimeValue nextInterestingTimeOfTypes(uint32 flags, QuickTime::TimeValue from, QuickTime::Fixed rate, QuickTime::TimeValue *duration,
		const QuickTime::OSType *types, int16 typeCount) const;

	/** Whether a track is one that the list of media types and characteristics asks for. */
	bool hasTrackOfTypes(const QuickTime::OSType *types, int16 typeCount) const;

	/** SetMoviePlayHints: kept in the movie and handed to every handler. */
	void setPlayHints(uint32 flags, uint32 mask) override;

	// Activity, selection and status

	/**
	 * SetMovieActive: handlers are primed or released; only an active movie is
	 * tasked.
	 */
	void setActive(bool active) override;
	bool isActive() const override { return _active; }

	/** GetMovieStatus: the first error of the handlers. */
	int32 status() const override;

	/**
	 * GetMovieStatus with the track: the first answer that is not 0 of the enabled tracks, and the
	 * track that gave it.
	 */
	int32 statusWithTrack(QuickTime::Track **firstProblem) const;

	// Sound

	int16 volume() const override { return _volume; }

	/**
	 * The volume that the sound handlers are given: the one of the movie header
	 * when the release passes it on, full until the first SetMovieVolume when it
	 * does not.
	 */
	int16 soundVolume() const { return _soundVolume; }

	/**
	 * SetMovieVolume: every sound handler is given the volume of the movie
	 * times the one of its track divided by 255.
	 */
	void setVolume(int16 volume) override;

	/** The mix of the sound tracks, 0 for a movie without sound. */
	Audio::AudioStream *audioStream() override;

	// Tracks

	uint trackCount() const override { return _tracks.size(); }
	QuickTime::Track *track(uint index) override;

	/** The track with an id, 0 for none (GetMovieTrack). */
	ModernTrack *trackById(uint32 id);

	/** GetMovieTrack for a host: the track with an id, or the error that the original records. */
	QuickTime::Track *trackWithId(uint32 id) override;

	/**
	 * GetMovieIndTrackType: the tracks that are for the preview state of the movie are counted, and
	 * the ones of the type that come at the index win.
	 */
	QuickTime::Track *trackOfType(int32 index, QuickTime::OSType type, uint32 flags) override;

	/** A track by its place in the movie, 0 for none. */
	ModernTrack *trackAt(uint index) const { return index < _tracks.size() ? _tracks[index] : nullptr; }

	/** The tracks that show media, back to front. */
	uint activeTrackCount() const { return _activeTracks.size(); }
	ModernTrack *activeTrack(uint index) const { return _activeTracks[index]; }

	/**
	 * Whether a point, in the coordinates of the movie, is over a track that shows something
	 * (PtInMovie); a point that the display clip of the movie leaves out is not.
	 */
	bool containsPoint(const Common::Point &where) const override;

	/** Whether an enabled track has a characteristic (GetMovieIndTrackType by characteristic). */
	bool hasTracksWith(QuickTime::OSType characteristic) const;

	// The header of the movie

	uint32 getCreationTime() const override { return _info->creationTime; }
	uint32 getModificationTime() const override { return _info->modificationTime; }
	QuickTime::Fixed getPreferredRate() const override { return _info->preferredRate; }
	void setPreferredRate(QuickTime::Fixed rate) override { _info->preferredRate = rate; }
	int16 getPreferredVolume() const override { return _info->preferredVolume; }
	void setPreferredVolume(int16 volume) override { _info->preferredVolume = volume; }
	QuickTime::TimeValue getPosterTime() const override { return _info->posterTime; }
	void setPosterTime(QuickTime::TimeValue time) override { _info->posterTime = time; }
	void getPreviewTime(QuickTime::TimeValue &start, QuickTime::TimeValue &duration) const override;

	/**
	 * SetMoviePreviewTime: the segment is kept, and a movie that previews has it as its active
	 * segment at once.
	 */
	void setPreviewTime(QuickTime::TimeValue start, QuickTime::TimeValue duration) override;
	void getActiveSegment(QuickTime::TimeValue &start, QuickTime::TimeValue &duration) const override;

	/** GetMovieSelection, SetMovieSelection: the selection that the header carries. */
	int32 getSelection(QuickTime::TimeValue &start, QuickTime::TimeValue &duration) const override;
	int32 setSelection(QuickTime::TimeValue start, QuickTime::TimeValue duration) override;

	void setClip(const QuickTime::Region *clip) override;
	const QuickTime::Region *displayClip() const override { return _hasDisplayClip ? &_displayClip : nullptr; }
	void setDisplayClip(const QuickTime::Region *clip) override;
	void setAutoAlternates(bool enable) override;
	QuickTime::UserDataView userData() const override;

	// Pictures

	Graphics::Surface *pictureAt(QuickTime::TimeValue time, int32 &error) override;
	Graphics::Surface *posterImage(int32 &error) override;
	void showPoster() override;

	/**
	 * GetTrackPict: the picture that one track makes at a movie time, in the coordinates of the
	 * movie; the other tracks do not draw, except those that move by themselves.
	 */
	Graphics::Surface *trackPicture(ModernTrack &track, QuickTime::TimeValue time, int32 &error);

	// Output

	bool needsRender() const override;

	/**
	 * The picture of the movie at its time.
	 *
	 * A movie that is playing is drawn by task(): render() hands out the surface
	 * and clears the damage. A movie that is not playing and whose state changed
	 * since the last picture (a new time, a new box, an update) is settled
	 * first: the handlers are primed for the time with the rate of 1.0, the movie
	 * is tasked until nothing is due (at most settleLimit() passes) and the
	 * movie is updated, as a host that wants a single picture of a movie that
	 * stands would do.
	 */
	const Graphics::Surface *render() override;

	/**
	 * Whether the palette changed in the picture that the last render() gave,
	 * against the picture before it. The first picture of a movie reports its
	 * palette. Each change is reported once, after the render() that shows it.
	 */
	bool paletteChanged() const override;
	const byte *palette() const override;

	/** The most task passes that render() makes to settle a frame. */
	static uint settleLimit() { return 256; }

	// Controller

	/**
	 * Show or hide the standard controller. A visible controller adds its bar
	 * under the picture of the movie: the surface that render() hands out is
	 * taller by the height of the bar, and the bar is drawn into it.
	 */
	void setControllerVisible(bool visible) override;
	bool controllerVisible() const override;

	/**
	 * The rectangle of the bar in the coordinates of the picture that render()
	 * hands out; empty while the controller is hidden.
	 */
	Common::Rect controllerRect() const override;
	bool popupImage(QuickTime::PopupImage &image) override;
	void setPopupInSurface(bool inSurface) override;
	void setManageCursor(bool manage) override;

	/**
	 * Mouse and key events for the controller; positions are in the coordinates
	 * of the picture.
	 */
	bool handleEvent(const Common::Event &event) override;

	/**
	 * The standard controller of the movie, 0 until it was shown for the first
	 * time; a movie of QuickTime VR has the controller of its player instead. A
	 * movie whose bar was never shown has a hidden one that wiredController()
	 * gives.
	 */
	StandardController *controller() { return _standardController; }

	/**
	 * The player of a QuickTime VR movie, 0 for any other movie. The movie makes
	 * it when its tracks are open and answers the mouse and the keys of the host
	 * through it.
	 */
	QuickTimeVr::Player *vr() override;

	/** Hold the frame that the view of a QuickTime VR movie shows for the next idle of its controller. */
	void holdViewFrame(bool hold);

	/**
	 * The engine that runs the wired actions of the movie, 0 when the movie does not
	 * run any.
	 */
	WiredEngine *wired() const { return _wired.get(); }

	/**
	 * Make the engine of the wired actions, or take it away. A movie has none until the
	 * host asks for one. The engine takes the host of the actions that leave the movie from
	 * the runtime (ModernRuntime::setWiredHost), and the media handlers of the tracks that
	 * have actions are told to send their events to it.
	 */
	void enableWiredActions(bool enable) override;

	/**
	 * The controller that the actions of the movie that control it (the rate, the time, the
	 * selection, the volume) go through. A movie that has the standard controller uses it; a movie
	 * that has none, or has the controller of a QuickTime VR movie, gets a standard controller that
	 * is never shown, which the movie hands over to the host when it shows the controller
	 * (setControllerVisible()).
	 */
	StandardController *wiredController();

	/**
	 * MCDoAction on the controller of the movie, which is the standard controller that the movie
	 * shows or the one that it keeps hidden.
	 */
	QuickTime::ComponentResult doAction(int16 action, void *parameter) override;

	// The toolbox calls beyond the Movie interface

	const QuickTime::MovieInfo &info() const { return *_info; }
	ModernRuntime &runtime() { return _runtime; }
	const ModernRuntime &runtime() const { return _runtime; }
	TimeBase &timeBase() { return *_timeBase; }
	Compositor &compositor() { return *_compositor; }

	/**
	 * The 16.16 preferred rate of the header (GetMoviePreferredRate); 1.0 when
	 * the header holds 0.
	 */
	QuickTime::Fixed preferredRate() const;

	/** The poster time of the header (GetMoviePosterTime). */
	QuickTime::TimeValue posterTime() const { return (QuickTime::TimeValue)_info->posterTime; }

	uint32 playHints() const { return _hints; }

	/** The active segment: a start of -1 is the whole movie. */
	void activeSegment(QuickTime::TimeValue &start, QuickTime::TimeValue &end) const;

	LoopPolicy &loopPolicy() { return _loop; }

	/**
	 * The rate of the time base times the rates of its masters and of its clock,
	 * as the rate callback of the movie last saw it.
	 */
	QuickTime::Fixed effectiveRate() const { return _effectiveRate; }

	/**
	 * The usage that a track needs to take part: kUsageInMovie unless the movie
	 * previews.
	 */
	uint32 previewState() const { return _previewState; }

	/** Whether the movie plays what its tracks say is for the preview (GetMoviePreviewMode). */
	bool previewMode() const { return (_previewState & kUsageInPreview) != 0; }

	/**
	 * SetMoviePreviewMode: the tracks that are for the preview play instead of the ones for the movie, and the controller is
	 * told that the movie changed, which makes it keep the preview interval of the header as what the slider and the play
	 * stand for.
	 */
	void setPreviewMode(bool preview) override;

	bool getPreviewMode() const override { return previewMode(); }

	/**
	 * PlayMoviePreview: the movie previews, from the start of the preview segment at the rate 1.0
	 * until it is done or the procedure stops it, and is put back as it was.
	 */
	void playPreview(bool (*callOut)(void *refCon), void *refCon) override;

	/** The language of the movie (SetMovieLanguage). */
	int32 language() const { return _language; }

	/**
	 * TaskMovie: one task of the movie in the order described for the class.
	 *
	 * @param flags  MovieTaskFlag bits.
	 * @return whether a picture was drawn
	 */
	bool taskMovie(uint32 flags);

	/**
	 * TaskMovie, answering what it did: the MediaTaskResult bits of the tracks,
	 * kResultDrew when a picture was drawn and kResultDue when a frame was due
	 * and not drawn.
	 */
	uint32 runTask(uint32 flags);

	/** UpdateMovie: the whole picture is drawn again at the next task. */
	void updateMovie();

	/**
	 * InvalidateMovieRegion: the part of the picture is drawn again at the next
	 * task; 0 for all of it.
	 */
	void invalidateRegion(const QuickTime::Region *region);

	/**
	 * What PrerollMovie and StartMovie run: every enabled handler is told the
	 * time and the rate (preroll), the tracks are evaluated at the time, and the
	 * prepared time and rate are remembered.
	 *
	 * @param rate       The rate to prepare; 0 prepares for the preferred rate.
	 */
	QuickTime::ComponentResult updateTrackMediaTimes(QuickTime::TimeValue movieTime, QuickTime::Fixed rate);

	/**
	 * Work out which tracks show media at a time and when to look again. Only a movie that is
	 * marked dirty, or whose time passed the next time that a track asked to be looked at,
	 * evaluates its tracks; the regions that the tracks cover and the box of the movie are made
	 * again after an evaluation.
	 *
	 * @param requestedTime  The movie time, -1 for the time of the time base.
	 */
	void evaluateTracks(QuickTime::TimeValue requestedTime);

	/**
	 * SelectMovieAlternates: of each alternate group one track plays, by
	 * language, the depth of the display and the speed.
	 */
	void selectAlternates();

	/** SetMovieLanguage. */
	void setLanguage(int32 language) override;

	/**
	 * SetMovieDrawingCompleteProc: called after a task that drew (or always,
	 * with flag 1).
	 */
	void setDrawingCompleteProc(DrawingCompleteProc proc, void *refCon, uint32 flags);

	// What the tracks tell the movie

	/**
	 * A property of a track changed: the movie evaluates its tracks again at
	 * the next task.
	 */
	void trackChanged(ModernTrack *track);

	/**
	 * The edits of a track were changed by a call that edits it: the duration of the movie and what
	 * the tracks show are worked out again.
	 */
	void trackEditsChanged(ModernTrack *track);

	/**
	 * A modifier changed what a track shows or how: the tracks are looked at again at
	 * the next task, and nothing else is worked out again.
	 */
	void invalidateEvaluation() { _trackEvaluationDirty = true; }

	/**
	 * The usage of a track changed: the movie applies it before its next task,
	 * as a deferred edit.
	 */
	void trackUsageChanged(ModernTrack *track);

	/**
	 * The rate, the loop or the preview of the movie changed by itself: the controller, if the movie has one, follows it
	 * (MCMovieChanged).
	 */
	void controllerMovieChanged();

	/**
	 * The layer, the usage or the matrix of the tracks changed: the list of the
	 * tracks that show media is made again.
	 */
	void rebuildActiveList();

	/**
	 * Everything that depends on the matrices, clips and sizes of the tracks is
	 * worked out again at the next evaluation.
	 */
	void invalidateDisplay();

	/** Add or take away the stream of a sound track of the mix of the movie. */
	void updateAudioSource(ModernTrack *track);

	/**
	 * The movie lost its master clock or has a new one: the track whose handler
	 * gives the clock.
	 */
	void selectMasterClock();

	bool inTask() const { return _inTask; }

	/**
	 * The track of another movie that plays this one (the media of movies in a track); 0 for a
	 * movie that is not played by one. The track that plays it sets it and takes it away.
	 */
	ModernTrack *parentTrack() const { return _parentTrack; }
	void setParentTrack(ModernTrack *track) { _parentTrack = track; }

	/**
	 * Move the movie to a time that the next task draws: the picture that stands is not made again at once.
	 */
	void setCurrentTimeForNextTask(QuickTime::TimeValue time);

	/**
	 * Whether render() is making the picture of a movie that stands: the tasks that
	 * it runs are not the ones of the host, so nothing that depends on the passing
	 * of time moves.
	 */
	bool settling() const { return _settling; }

	/** The part of the picture that shows tracks, in movie coordinates. */
	const QuickTime::Region &visibleRegion() const { return _visible; }

	/**
	 * The part of the picture that the last task uncovered, which the movie
	 * erased with the background: what showed a track before and shows none
	 * now.
	 */
	const QuickTime::Region &uncoveredRegion() const { return _uncovered; }

	/** The area of the tracks that hide nothing; empty when there are none. */
	const QuickTime::Region &compositeRegion() const { return _compositeArea; }
	bool hasCompositeArea() const { return _hasCompositeArea; }

private:
	static void rateCallBack(CallBack *callback, void *refCon);
	static void timeCallBack(CallBack *callback, void *refCon);

	void rateChanged(CallBack *callback);
	void rememberTaskTime(QuickTime::TimeValue time) {
		_taskTime = time;
		_taskTimeKnown = true;
	}
	void forgetTaskTime() { _taskTimeKnown = false; }
	void timeChanged(bool fromCallBack);
	void armCallBacks();
	void taskTimeAndFlags(uint32 taskFlags, QuickTime::TimeValue &movieTime, uint32 &flagsIn);
	void attachWiredSinks(WiredEventSink *sink);

	/** A press or a move of the pointer that a track takes for the movie that it plays. */
	bool handleTrackEvent(const Common::Event &event);

	/** A press on a link in the user data of the movie or of a track: see StandardController::linkPress(). */
	bool linkPressed(const Common::Event &event);
	void recomputeDuration();
	void processDeferredEdits();
	QuickTime::ComponentResult activate(bool active);
	void selectAlternatesBy(bool requireLanguageMatch);

	// What a picture of the movie saves and gives back
	struct Capture {
		bool active;
		QuickTime::Fixed rate;
		QuickTime::TimeValue time;
		QuickTime::TimeValue segmentStart;
		QuickTime::TimeValue segmentDuration;
		uint32 previewState;
	};

	void beginCapture(Capture &capture, uint32 previewState);
	void drawAt(QuickTime::TimeValue time);
	void endCapture(const Capture &capture);
	void setPreviewState(uint32 state);
	Graphics::Surface *copyPicture(const Common::Rect &area);
	void ensureBox() const;
	void buildDisplayRegions(QuickTime::TimeValue movieTime);
	void saveVisibleRegion(const QuickTime::Region &current);
	Common::Rect pictureBox(const Common::Rect &movieBox) const;
	void handleActivationChanges();
	void updateCompositor(const Common::Rect &newBox);
	void drawControllerBar();
	StandardController *badgeController() const;
	void settle();
	void eraseRegion(const QuickTime::Region &area, bool quickDraw = true);
	void setBackground();
	// The tracks that a search for interesting times looks at
	struct TrackFilter {
		const QuickTime::OSType *types;
		int16 typeCount;

		TrackFilter(const QuickTime::OSType *t, int16 count) : types(t), typeCount(count) {}
		bool wants(const ModernTrack &track) const;
	};

	QuickTime::TimeValue nearestInterestingTime(uint32 flags, QuickTime::TimeValue searchTime, QuickTime::Fixed rate,
		QuickTime::TimeValue comparisonTime, const TrackFilter &filter) const;
	bool picturesChange(uint32 flags, QuickTime::TimeValue startTime, QuickTime::TimeValue foundTime, const TrackFilter &filter) const;

	ModernRuntime &_runtime;
	Common::SharedPtr<QuickTime::MovieInfo> _info;
	QuickTime::DataRef _dataRef;
	uint32 _streamId;
	TimeBase *_timeBase;                        // Owned by the runtime's TimeBaseSet.
	Common::ScopedPtr<Compositor> _compositor;
	Common::ScopedPtr<MovieController> _controller;
	bool _manageCursor;                        // The VR player sets the cursor of the system itself.
	bool _popupInSurface;                      // The controller draws the slider of the volume into the picture.
	StandardController *_standardController;   // The controller when it is the standard one, otherwise 0.
	Common::ScopedPtr<StandardController> _hiddenController;   // The controller that the actions use when the movie has no standard one; never shown.
	Common::ScopedPtr<VrSupport> _vr;          // What a QuickTime VR movie adds to the movie: the player and its glue.
	Common::ScopedPtr<WiredEngine> _wired;     // Runs the wired actions; 0 until they are enabled.
	Common::Array<ModernTrack *> _tracks;      // Owned, in file order.
	Common::Array<ModernTrack *> _activeTracks; // Not owned, back to front.
	MovieAudio _audio;
	LoopPolicy _loop;
	QuickTime::Matrix _matrix;
	QuickTime::Region _clip;
	bool _hasClip;
	QuickTime::Region _displayClip;            // SetMovieDisplayClipRgn: in the coordinates of the picture.
	bool _hasDisplayClip;
	bool _autoAlternates;                      // SetAutoTrackAlternatesEnabled.
	int16 _volume;
	int16 _soundVolume;
	bool _active;
	uint32 _hints;
	uint32 _previewState;
	QuickTime::TimeValue _duration;
	QuickTime::TimeValue _activeStart;         // -1: the whole movie.
	QuickTime::TimeValue _activeEnd;
	QuickTime::Fixed _rate;
	QuickTime::Fixed _effectiveRate;
	QuickTime::Fixed _preparedRate;
	QuickTime::TimeValue _preparedTime;
	bool _trackEvaluationDirty;
	QuickTime::TimeValue _nextTrackTaskTime;
	bool _deferredEditsPending;
	QuickTime::TimeValue _taskTime;
	bool _taskTimeKnown;
	bool _inTask;
	bool _settling;
	bool _screenLocked;
	bool _stale;
	bool _paletteReported; // what paletteChanged() answers: the palette changed in the picture that render() handed out
	int32 _language;
	CallBack *_rateCallBack;
	CallBack *_timeCallBack;
	ModernTrack *_masterClockTrack;
	DrawingCompleteProc _drawingCompleteProc;
	void *_drawingCompleteRefCon;
	uint32 _drawingCompleteFlags;
	ModernTrack *_parentTrack;

	// The picture
	mutable bool _boxValid;
	mutable Common::Rect _movieBox;
	mutable Common::Rect _naturalBox;
	QuickTime::Region _visible;                // The union of the visible regions of the tracks now.
	QuickTime::Region _previousVisible;        // The same at the evaluation before.
	QuickTime::Region _pendingUncover;         // What was visible before the evaluation that has not been erased yet.
	QuickTime::Region _uncovered;              // What the last uncovering erased.
	bool _hasPendingUncover;
	QuickTime::Region _compositeArea;
	bool _hasCompositeArea;
	bool _hasActiveVisualMedia;                // Some track hides nothing and has a visible region.
	bool _activationChangesPending;
	bool _regionInvalidated;
};

} // End of namespace QuickTimeModern

#endif
