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

#ifndef VIDEO_QUICKTIME_MODERN_CONTROLLER_H
#define VIDEO_QUICKTIME_MODERN_CONTROLLER_H

#include "common/array.h"
#include "common/events.h"
#include "common/ptr.h"
#include "common/util.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/component/typed_components.h"
#include "video/quicktime/modern/controller_actions.h"
#include "video/quicktime/modern/controller_badge.h"
#include "video/quicktime/modern/controller_bar.h"
#include "video/quicktime/modern/movie_controller.h"
#include "video/quicktime/modern/timebase.h"
#include "video/quicktime/runtime.h"

namespace QuickTimeModern {

class ModernMovie;

/**
 * The actions of MCDoAction of the standard movie controller of the modern
 * releases (Movies.h of the SDK). The parameter of an action is a value or a
 * pointer, as the original has it; ControllerActions.h of this folder names the
 * types of the pointers.
 */
enum ControllerAction {
	kActionIdle = 1,                      // The modifier keys, as a value.
	kActionDraw = 2,                      // The port, which the picture of the movie replaces.
	kActionActivate = 3,
	kActionDeactivate = 4,
	kActionMouseDown = 5,                 // A ControllerEvent.
	kActionKey = 6,                       // A ControllerEvent.
	kActionPlay = 8,                      // The rate, 16.16; the number 1 stands for the preferred rate.
	kActionGoToTime = 12,                 // A ControllerTime.
	kActionSetVolume = 14,                // The volume, 8.8, as a value.
	kActionGetVolume = 15,                // An int16 that is filled in.
	kActionStep = 18,                     // The number of steps, signed, as a value.
	kActionSetLooping = 21,
	kActionGetLooping = 22,               // A byte that is filled in.
	kActionSetLoopIsPalindrome = 23,
	kActionGetLoopIsPalindrome = 24,
	kActionSetGrowBoxBounds = 25,         // A Common::Rect.
	kActionControllerSizeChanged = 26,
	kActionSetSelectionBegin = 29,        // A ControllerTime.
	kActionSetSelectionDuration = 30,     // A ControllerTime.
	kActionSetKeysEnabled = 32,
	kActionGetKeysEnabled = 33,
	kActionSetPlaySelection = 34,
	kActionGetPlaySelection = 35,
	kActionSetUseBadge = 36,
	kActionGetUseBadge = 37,
	kActionSetFlags = 38,                 // ControllerFlag bits.
	kActionGetFlags = 39,                 // A uint32 that is filled in.
	kActionSetPlayEveryFrame = 40,
	kActionGetPlayEveryFrame = 41,
	kActionGetPlayRate = 42,              // A 16.16 rate that is filled in.
	kActionShowBalloon = 43,
	kActionBadgeClick = 44,
	kActionMovieClick = 45,
	kActionSuspend = 46,
	kActionResume = 47,
	kActionSetControllerKeysEnabled = 48,
	kActionGetTimeSliderRect = 49,        // A Common::Rect that is filled in.
	kActionMovieEdited = 50,
	kActionGetDragEnabled = 51,
	kActionSetDragEnabled = 52,
	kActionGetSelectionBegin = 53,        // A ControllerTime that is filled in.
	kActionGetSelectionDuration = 54,
	kActionPrerollAndPlay = 55,           // The rate, 16.16.
	kActionGetCursorSettingEnabled = 56,
	kActionSetCursorSettingEnabled = 57,
	kActionSetColorTable = 58,
	kActionLinkToURL = 59,                // A Common::String with the text of the link; a host opens the address.
	kActionCustomButtonClick = 60,
	kActionForceTimeTableUpdate = 61,
	kActionSetControllerTimeLimits = 62,  // Two time values, the first is not used.
	kActionExecuteAllActionsForQTEvent = 63,
	kActionExecuteOneActionForQTEvent = 64,
	kActionAdjustCursor = 65,
	kActionUseTrackForTimeTable = 66,     // A ControllerTrackUse.
	kActionClickAndHoldPoint = 67,
	kActionShowMessageString = 68,
	kActionShowStatusString = 69,
	kActionGetChapterTime = 71,           // A ControllerChapterTime.
	kActionPerformActionList = 72,
	kActionEvaluateExpression = 73,
	kActionFetchParameterAs = 74,
	kActionGetNextURL = 76,               // A Common::String that holds the 'next' user data and that a filter may replace; 4.1.2.
	kActionRestartAtTime = 79,            // A ControllerRestart.
	kActionGetIndChapter = 80,            // A ControllerChapter.
	kActionLinkToURLExtended = 81,        // A ControllerLinkExtended; 4.1.2.
	kActionSetVolumeStep = 82,
	kActionEndOfMovie = 86,               // The movie reached its end, told once to the filter; 5.02, no parameter.
	kActionEvaluateExpressionWithType = 89, // A ControllerEvaluateTyped; 5.02.
	kActionGetMovieActive = 92
};

/**
 * What the standard controller does to a movie that loops: the looping of a
 * movie is not a call of the toolbox but logic of the controller, which the
 * movie runs by itself until the visible controller takes over.
 *
 * Setting a mode sets the play hints of the movie (loop, 2, and palindrome,
 * 0x200, under the mask 0x202) so that the handlers prepare across the wrap,
 * and keeps a callback of the type callBackAtExtremes on the time base; when
 * the callback fires the policy acts: a loop goes to the start of the active
 * range (the end when the rate is negative) and goes on at the same rate, a
 * palindrome negates the rate. The time base flags are not used. The movie
 * calls handleEnd() after every task as well, for the case where the time ran
 * out between two callbacks.
 */
class LoopPolicy {
public:
	LoopPolicy() : _mode(QuickTime::kLoopNone), _callBack(nullptr) {}

	QuickTime::LoopMode mode() const { return _mode; }

	void setMode(ModernMovie &movie, QuickTime::LoopMode mode);

	/**
	 * Act when the movie ran out of its active range in the direction it plays.
	 *
	 * @return true when the movie was wrapped or turned around
	 */
	bool handleEnd(ModernMovie &movie);

	/**
	 * The movie goes: drop the callback of the time base. Called before the time
	 * base is given back.
	 */
	void release(ModernMovie &movie);

private:
	static void extremesCallBack(CallBack *callback, void *refCon);

	/** Wrap or turn around a movie that plays; the callback is armed again. */
	bool wrap(ModernMovie &movie);

	QuickTime::LoopMode _mode;
	CallBack *_callBack;
};

/**
 * The standard movie controller of the modern releases, {'play', '\0std',
 * 'appl'}: the logic of the actions, the mouse and the keys, and the bar drawn
 * with the look of the original from the resource pack.
 *
 * One object serves one movie. A host that works with the movie API
 * (Movie::setControllerVisible, Movie::handleEvent) never sees it; a host that
 * works with components opens it through the manager and calls it by selector.
 *
 * The bar is under the picture of the movie. It stands for what the original
 * calls the controller of a movie in a window: a speaker, a play button, a
 * time slider with a thumb that follows the movie, and two step buttons. Its
 * state is what the user last saw: the thumb moves when the controller is told
 * to idle and half a second has passed (30 ticks), not with every frame.
 */
class StandardController : public QuickTime::ControllerComponent, public MovieController {
public:
	/**
	 * The filter of the actions (MCSetActionFilterWithRefCon): it sees every
	 * action before the controller does and may take it over by answering true.
	 */
	typedef bool (*ActionFilter)(StandardController &controller, int16 &action, void *parameter, void *refCon);

	/** A controller without a movie, as the component manager makes it. */
	StandardController();

	/**
	 * @param movie  The movie it controls; it must outlive the controller.
	 */
	explicit StandardController(ModernMovie &movie);
	~StandardController() override;

	// The movie API

	/**
	 * Show or hide the bar. A bar that is shown is drawn under the picture of the
	 * movie: the host makes the picture that tall.
	 */
	void setVisible(bool visible) override;
	bool isVisible() const override { return _visible; }

	/**
	 * The rectangle of the bar in the coordinates of the picture of the movie, or
	 * an empty one when the bar is hidden.
	 */
	Common::Rect barRect() const override;

	/** The height that the bar adds to the picture of the movie. */
	static int barHeight() { return kControllerBarHeight; }
	int extraHeight() const override { return kControllerBarHeight; }

	/** The width of the bar of a movie that has no picture. */
	static int defaultBarWidth() { return 160; }
	int widthWithoutPicture() const override { return defaultBarWidth(); }

	/**
	 * Whether the bar would look different from the last time it was drawn: the
	 * host draws the picture again.
	 */
	bool needsDraw() const override;

	/**
	 * The movie moved or changed its rate without the controller: the thumb
	 * follows at the next idle and the play button shows what the movie does.
	 */
	void movieChanged() override;

	/**
	 * Handle a mouse or key event.
	 *
	 * Mouse positions are in the coordinates of the picture of the movie. A press
	 * on the bar and the movement and release that follow it belong to the
	 * controller; the keys of the keyboard are taken when keys are enabled.
	 *
	 * @return whether the controller used the event
	 */
	bool handleEvent(const Common::Event &event) override;

	void drawBar(Graphics::ManagedSurface &surface) override;

	/**
	 * Draw the bar alone, without the slider of the volume that may be over it, as the
	 * original shows the bar: the slider is a window of its own there.
	 */
	void drawBarOnly(Graphics::ManagedSurface &surface) const;

	/**
	 * What the controller does between two events (MCIdle): it stops a movie that
	 * played to its end, brings the play button and the thumb up to date, and
	 * repeats a step button that is held.
	 */
	void idle() override;

	// The action protocol

	/**
	 * MCDoAction.
	 *
	 * @return the original's answer: true when the action was taken or answered,
	 *         false when the controller leaves it to the host
	 */
	QuickTime::ComponentResult doAction(int16 action, void *parameter);

	/** An action with a value for parameter. */
	QuickTime::ComponentResult doAction(int16 action, intptr value) { return doAction(action, reinterpret_cast<void *>(value)); }

	void setActionFilter(ActionFilter filter, void *refCon);

	/** MCGetControllerInfo: the ControllerInfo bits. */
	uint32 info();

	/** Whether the host asked for the badge (kActionSetUseBadge). */
	bool usesBadge() const { return _useBadge; }

	/** The flags that were set (kActionSetFlags). */
	uint32 flags() const { return _flags; }

	/**
	 * The colours of the system that the bar is made of (3.0 draws its buttons
	 * from them); the defaults are the grey and the black of Windows.
	 */
	void setSystemColors(uint32 face, uint32 text);

	// The component protocol

	bool canDo(int16 selector) const override { return answers(selector); }

	/** Whether the controller of a movie answers a selector. */
	static bool answers(int16 selector);

	/** The part of the component a call can address: the movie it controls. */
	ModernMovie *movie() const { return _movie; }

	// What the tests and the movie look at

	/** The part of the bar that is held down, or kElementNone. */
	int pressedElement() const { return _pressed; }

	/** The time that the thumb stands for, as of the last update. */
	QuickTime::TimeValue thumbTime() const { return _thumbTime; }

	/**
	 * The parts of the bar that were drawn again since it was drawn whole, the
	 * last one last.
	 */
	const ControllerRedrawList &redrawn() const { return _redrawn; }

	/** The layout and the look of the bar. */
	const ControllerLayout &layout() const { return _layout; }
	const ControllerBar &bar() const { return *_bar; }

	/** Whether the slider of the volume is up: the speaker is held down. */
	bool volumePopupShown() const { return _tracking == kTrackVolume; }

	/**
	 * Where the slider of the volume is, in the coordinates of the picture, or an empty rectangle
	 * when it is not up. The original shows it in a window of its own at the left of the speaker
	 * with the thumb under the pointer at the volume that the movie had. Without the slider in the
	 * picture (setPopupInSurface(false)) this is that window, which reaches beyond the picture;
	 * with it the window is moved to lie wholly inside the picture, as the original pins its window
	 * inside the screen, and the pointer works on it where it is.
	 */
	Common::Rect volumePopupRect() const;

	/** The part of the picture that the slider covers. */
	Common::Rect volumePopupArea() const;

	/** The slider for the host: see Movie::popupImage(). */
	bool popupImage(QuickTime::PopupImage &image) override;

	// The badge

	/**
	 * Whether the badge is up: the host asked for it (kActionSetUseBadge), the bar is hidden and the
	 * movie stands. The badge is the icon of the release at the bottom left of the picture; a press on
	 * it, let go over it, shows the bar.
	 */
	bool badgeShown() const;

	/** Where the icon is in the picture while the badge is up, otherwise an empty rectangle. */
	Common::Rect badgeRect() const;

	/** Draw the icon of the badge; the host draws it over the picture when the bar is hidden. */
	void drawBadge(Graphics::ManagedSurface &surface);

	/** Whether the badge would look different from the last time that it was drawn. */
	bool badgeNeedsDraw() const;

	void setPopupInSurface(bool inSurface) override { _popupInSurface = inSurface; }

	/** The volume that the thumb of the slider shows. */
	int volumePopupVolume() const { return CLIP<int>(_volumeApplied, 0, _volumeMax); }

	/** The volume at the top of the slider: 256, or 768 with the shift key. */
	int volumePopupMaxVolume() const { return _volumeMax; }

	/** Make the layout again: the movie box or the flags changed. */
	void layoutChanged() override;

	/**
	 * The movie was set to loop, to turn around or to stand at its end without the controller: the mode is the one of the
	 * controller too.
	 */
	void loopModeChanged(QuickTime::LoopMode mode);

	// The chapters of the movie

	/** The number of chapters that the movie has. */
	int chapterCount() const { return _chapterCount; }

	/**
	 * The number of the first chapter that has a name, counted from 1; 0 when none has it. The names
	 * are compared as the release compares them.
	 *
	 * @param name  A Pascal string.
	 */
	int findChapter(const byte *name) const;

	/** Where a chapter starts, in the time scale of the movie. */
	ControllerTime chapterStartTime(int index) const;

	/**
	 * The name of a chapter.
	 *
	 * @param pascal  Receives the name as a Pascal string.
	 * @return 0, or an error when the chapter is not there or its name cannot be read
	 */
	int chapterName(int index, byte *pascal) const;

	/** The chapter that the movie is in, counted from 1; 0 when the movie has no chapters. */
	int currentChapter() const;

	/** Where the chapters are found again: the tracks of the movie changed. */
	void rebuildChapters();

	/**
	 * The part of the movie that the time slider stands for: the whole movie, or the chapter that the
	 * movie is in when the movie says that the slider is for a chapter (4.1.2).
	 */
	void sliderRange(QuickTime::TimeValue &start, QuickTime::TimeValue &duration) const;

	// The links of the movie

	/**
	 * A press on the picture of a movie that holds an 'href' in its user data, in the movie or in a track
	 * under the pointer. The link is followed before the objects of the tracks see the press, as the original
	 * looks at it first: the filter of the actions may take the press (kActionMovieClick), then the text
	 * goes to kActionLinkToURLExtended with the place of the press in the coordinates of the holder.
	 *
	 * @param event  The press of the mouse button; its position is in the coordinates of the picture of the movie.
	 * @return whether the press was for a link
	 */
	bool linkPress(const Common::Event &event);

protected:
	QuickTime::ComponentResult controllerCall(QuickTime::ComponentInstance *instance, int16 selector, void *params) override;

private:
	enum Tracking {
		kTrackNone,
		kTrackButton,
		kTrackScrub,
		kTrackVolume,
		kTrackBadge,
		kTrackShuttle
	};

	// controller.cpp
	void init();
	Common::Rect movieRect() const;
	bool hasSoundTrack() const;
	void refreshLayout();
	ControllerBarState barState() const;
	uint32 ticks() const;
	void updatePlayState();
	uint8 playLook() const;
	void updateThumb(QuickTime::TimeValue movieTime);

	// controller_actions.cpp
	QuickTime::ComponentResult dispatchAction(int16 action, void *parameter);
	void play(QuickTime::Fixed rate);
	void goToTime(const ControllerTime &time);
	void step(int16 steps);
	void setSelection(const ControllerTime &time, bool begin);
	void runWiredEvent(int16 action, const ControllerActionEvent *event);
	void runWiredRequest(int16 action, void *parameter);
	void getPlayableRange(QuickTime::TimeValue &start, QuickTime::TimeValue &end) const;
	void applyActiveSegment();
	void setLooping(bool looping, bool palindrome);
	void setVolume(int16 volume);
	QuickTime::TimeValue nextStepTime(int direction) const;
	bool keyAction(const ControllerEvent &event);

	// controller_chapters.cpp
	struct ChapterEntry {
		QuickTime::TimeValue movieTime;    // Where the chapter starts, movie scale.
		QuickTime::TimeValue mediaTime;    // Where it is in the media of the chapter track, -1 for a name in the user data of a track.
		uint32 trackId;                    // That track.
	};

	void rebuildChapters30();
	void rebuildChapters412();
	bool readChapterSample(QuickTime::TimeValue mediaTime, byte *pascal) const;
	QuickTime::TimeValue nextBoundary(int direction) const;

	// controller_links.cpp
	bool findPictureLink(const Common::Point &where, Common::String &text, Common::Point &click) const;
	void followPictureLink(const Common::String &text, const Common::Point &click);
	void linkToURL(const Common::String &text);
	void linkToURLExtended(const ControllerLinkExtended &link);
	void linkToChapter(const Common::String &name);
	void linkToNextMovieAtEnd();
	bool readNextLink(Common::String &text) const;
	bool playbackEnded() const;
	void updateNextLink();
	void updatePreview();

	// controller_events.cpp
	bool mouseDown(const Common::Point &where, uint16 modifiers, uint32 when);
	bool moviePress(const Common::Point &where, uint16 modifiers, uint32 when);
	bool badgePress(const Common::Point &where);
	void trackBadge(const Common::Point &where);
	bool badgeHit(const Common::Point &where) const;
	void updateBadge();
	bool mouseMove(const Common::Point &where);
	bool mouseUp(const Common::Point &where);
	void startButtonTracking(int element, uint16 modifiers, const Common::Point &where);
	void startShuttle(const Common::Point &where);
	void trackShuttle(const Common::Point &where, bool idleTick);
	void startScrub(const Common::Point &where, uint16 modifiers);
	void startVolume(const Common::Point &where, uint16 modifiers);
	void trackButton(const Common::Point &where, bool idleTick);
	void trackScrub(const Common::Point &where);
	void trackVolume(const Common::Point &where);
	void finishTracking();
	void refreshDisplay();
	static uint16 modifierBits(uint32 flags);

	ModernMovie *_movie;
	QuickTime::Version _version;
	Common::ScopedPtr<ControllerBar> _bar;
	ControllerLayout _layout;

	// What the host set
	uint32 _flags;
	bool _visible;
	bool _active;
	bool _suspended;
	bool _keysEnabled;
	bool _controllerKeysEnabled;
	bool _looping;
	bool _palindrome;
	bool _playSelection;
	bool _playEveryFrame;
	bool _playEveryFrameOnce;     // The play that is being done asked for preroll.
	bool _useBadge;
	bool _dragEnabled;
	bool _cursorSettingEnabled;
	Common::Rect _growBox;
	int16 _volumeStep;
	ActionFilter _filter;
	void *_filterRefCon;

	// What the controller remembers of the movie
	QuickTime::Fixed _playRate;
	QuickTime::TimeValue _selectionStart;
	QuickTime::TimeValue _selectionDuration;
	QuickTime::TimeValue _maxLoadedTime;
	int _playDirection;     // 0: stopped, 1 forward, -1 backward: the symbol on the play button.
	bool _inScrub;
	bool _thumbValid;
	ControllerRedrawList _redrawn;   // The parts of the bar drawn again since the whole bar was drawn.
	QuickTime::TimeValue _thumbTime;
	uint32 _nextUpdateTick;
	uint32 _palindromeDeadline;

	// What the last draw showed
	ControllerBarState _drawnState;
	bool _drawn;

	// The chapters
	Common::Array<ChapterEntry> _chapters;
	int _chapterCount;                        // 3.0 counts a sample of the chapter track that it cannot read, which has no entry.
	ModernTrack *_chapterTrack;               // The text track that the chapters are the samples of, 0 for none.
	bool _chapterModeSlider;                  // The movie says that the time slider stands for the chapter that the movie is in (4.1.2).

	// The preview of the movie
	QuickTime::TimeValue _previewStart;   // Where the preview of the movie starts while the movie previews, else -1.
	QuickTime::TimeValue _previewEnd;     // Where it ends.

	// The links
	bool _hasNextLink;            // The movie has a 'next' user data.
	bool _nextLinkFollowed;       // The link of the 'next' user data was followed once.
	bool _endNotified;            // The filter was told that the movie reached its end (5.02).

	// The press on the picture of the movie
	uint32 _lastClickTime;        // When a press stopped a movie, in ticks; 0 when it was a press that cannot begin a double click.
	Common::Point _lastMousePoint;

	// The badge
	Common::ScopedPtr<ControllerBadge> _badge;
	bool _badgeWasShown;
	bool _badgeHeld;              // The press that took the badge is still down and the pointer is over the icon.
	bool _badgeDrawn;
	bool _badgeDrawnHeld;
	Common::Rect _badgeArea;      // Where the icon was when it was last up.

	// The mouse
	Tracking _tracking;
	int _pressed;                // The part that a button press started on.
	bool _inside;                // The pointer is over that part.
	bool _thumbPressed;
	uint32 _nextRepeatTick;
	uint32 _repeatDelay;
	uint16 _trackModifiers;
	Common::Point _lastPoint;
	int16 _primaryAction;        // Done when the pointer is over the held button.
	intptr _primaryValue;
	ControllerTime _primaryTime;
	int16 _alternateAction;      // Done when the pointer leaves it.
	intptr _alternateValue;
	ControllerTime _alternateTime;
	bool _repeatAction;
	bool _slowRepeat;
	int _volumeAtDown;
	int _volumeMax;
	int _volumePressY;           // Where the pointer was when the speaker was pressed.
	int _volumeLocalY;           // Where that is in the slider that pops up.
	bool _popupInSurface;        // The slider of the volume is drawn into the picture.
	int _volumeApplied;
	bool _volumeFirst;           // The slider has not looked at the pointer yet.
	bool _volumeSeenInside;      // The pointer was over the slider: the slider takes a wider part of the picture.
	QuickTime::TimeValue _scrubStartTime;
	bool _scrubFirst;
	bool _scrubStartedOutside;
	bool _scrubHintPending;      // A movie that stood when the thumb was pressed is told that it is scrubbed after its first task.
	Common::Point _scrubPoint;
	QuickTime::Fixed _scrubRate;
	bool _scrubPlayEveryFrame;
	QuickTime::Fixed _shuttleStartRate;   // The rate that the movie had when the step buttons were pressed.
	QuickTime::Fixed _shuttleRate;        // The rate that the pointer gives.
};

/** The parameters of the call by selector that sets the action filter. */
struct ControllerCallFilter {
	StandardController::ActionFilter filter;
	void *refCon;

	ControllerCallFilter() : filter(nullptr), refCon(nullptr) {}
};

} // End of namespace QuickTimeModern

#endif
