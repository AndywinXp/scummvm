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

#ifndef VIDEO_QUICKTIME_LEGACY_CONTROLLER_H
#define VIDEO_QUICKTIME_LEGACY_CONTROLLER_H

#include "common/events.h"
#include "common/ptr.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/component/typed_components.h"
#include "video/quicktime/legacy/controller_actions.h"
#include "video/quicktime/legacy/controller_bar.h"
#include "video/quicktime/legacy/output.h"
#include "video/quicktime/runtime.h"

namespace QuickTimeLegacy {

class LegacyMovie;

/**
 * The standard movie controller of QuickTime 1.1, 2.01 and 2.12, the component
 * {'play', 'std ', 'appl'}: the bar under the movie with a speaker, a play
 * button, a time slider with a thumb and two step buttons, the actions that a
 * host sends it, the mouse and the keys.
 *
 * One object serves one movie. A host that works with the movie API
 * (Movie::setControllerVisible, Movie::handleEvent) never sees it. The bar is
 * under the picture of the movie and as wide as it is; a movie that shows no
 * picture is the bar alone. The bar is drawn from the state of the controller
 * every time that it is asked for, so what it shows is always the state of the
 * movie and of the buttons.
 *
 * The three releases differ in a few answers, in what a press on the movie does
 * and in the arithmetic of the mouse.
 */
class StandardController : public QuickTime::ControllerComponent {
public:
	/**
	 * The filter of the actions (MCSetActionFilter): it sees every action before
	 * the controller does and may take it over by answering true.
	 */
	typedef bool (*ActionFilter)(StandardController &controller, int16 action, void *parameter, void *refCon);

	/**
	 * @param movie  The movie it controls; it must outlive the controller.
	 */
	explicit StandardController(LegacyMovie &movie);
	~StandardController() override;

	// The movie API

	/**
	 * Show or hide the bar (MCSetVisible). A bar that is shown is under the picture
	 * of the movie: the host makes the picture that tall.
	 */
	void setVisible(bool visible);
	bool isVisible() const { return !_hidden; }

	/**
	 * The rectangle of the bar in the coordinates of the picture that
	 * compose() makes, or an empty one when the bar is hidden.
	 */
	Common::Rect barRect() const;

	/** The height that the bar adds to the picture of the movie. */
	static int barHeight() { return kControllerBarHeight; }

	/** The width of the bar of a movie that has no picture. */
	static int defaultBarWidth() { return 10 * kControllerBarHeight; }

	/**
	 * Whether the bar would look different from the last time that it was drawn.
	 */
	bool needsDraw();

	/**
	 * Make the picture of the movie with the bar under it.
	 *
	 * The picture is as tall as the movie and the bar together. The surface that
	 * is returned stays the controller's until the next call.
	 */
	const Graphics::Surface *compose(const MovieOutput &output);

	/**
	 * Whether the badge is up: the host asked for it (kActionSetUseBadge), the bar is hidden and the
	 * movie stands, after the controller drew it once. The badge is the icon of the release near the
	 * bottom left of the picture of the movie; a press on its place shows the bar.
	 */
	bool badgeShown() const;

	/**
	 * Make the picture of a movie whose bar is hidden: the picture of the movie with the badge over
	 * it while the badge is up.
	 *
	 * @return the picture, or 0 when the badge is not up and the picture of the movie is the one to show
	 */
	const Graphics::Surface *composeBadge(const MovieOutput &output);

	/**
	 * Draw the bar alone into a picture that has the bar's place, without the slider
	 * of the volume that may be over it, as the original shows the bar.
	 */
	void drawBarOnly(Graphics::ManagedSurface &surface, const QuickTime::DisplayModel &display) const;

	/**
	 * Handle a mouse or key event.
	 *
	 * Mouse positions are in the coordinates of the picture of the movie, with the
	 * bar under it. A press on the bar and the movement and the release that follow
	 * it belong to the controller. A press on the movie is what the original player
	 * hands to the controller as a message: it stops or starts the movie as the
	 * release does. The keys are taken when keys are enabled. A hidden controller
	 * has no bar to press, but the movie and the keys still go to it.
	 *
	 * @return whether the controller used the event
	 */
	bool handleEvent(const Common::Event &event);

	/**
	 * Tell the controller which modifier keys are down (Common::KBD_SHIFT,
	 * Common::KBD_CTRL). The original asks the keyboard whenever it needs them;
	 * handleEvent() keeps what its events carry, so a host that uses the other
	 * entry points sets them here.
	 */
	void setModifiers(uint32 flags) { _modifiers = flags; }

	/**
	 * MCIdle: what the controller does between two events. It runs the task of
	 * the movie, stops a movie that played to its end or loops it, brings the thumb
	 * up to date and repeats a step button that is held.
	 */
	void idle();

	/**
	 * The same for a movie whose task was just run by the scheduler: the controller
	 * only does what follows the task.
	 */
	void idleAfterTask();

	// The action protocol

	/**
	 * MCDoAction.
	 *
	 * @return the answer of the original: 0 for most actions, 0x8002 for a time
	 *         that is not in the movie
	 */
	QuickTime::ComponentResult doAction(int16 action, void *parameter);

	/** An action with a value for parameter. */
	QuickTime::ComponentResult doAction(int16 action, intptr value) { return doAction(action, reinterpret_cast<void *>(value)); }

	void setActionFilter(ActionFilter filter, void *refCon);

	// The other selectors of the controller

	/** MCGetControllerInfo: the ControllerInfo bits. */
	uint32 info() const;

	QuickTime::ComponentResult activate(bool active);

	/** MCDraw: the part of the movie that the controller keeps up to date. */
	QuickTime::ComponentResult draw();

	QuickTime::ComponentResult key(uint16 code, int32 flags);

	/**
	 * MCClick: a press on the movie. The point is in the coordinates of the
	 * movie.
	 */
	QuickTime::ComponentResult click(const Common::Point &where, uint32 when, uint16 modifiers);

	/**
	 * The message that tells the controller to idle (the registered message of
	 * the player).
	 */
	static const uint32 kPlayerMessageIdle = 0xC000;

	/**
	 * MCIsPlayerMessage for the messages that the host forwards: key presses and
	 * releases, mouse presses on the movie and the idle message.
	 *
	 * @param message  The number of the Windows message.
	 * @param wParam   Its first parameter.
	 * @param lParam   Its second parameter: the position of the pointer for a mouse message, y in
	 *                 the high word.
	 */
	QuickTime::ComponentResult isPlayerMessage(uint32 message, uint32 wParam, uint32 lParam);

	/**
	 * MCGetCurrentTime: the movie time; the scale goes to @p scale when it is
	 * not 0.
	 */
	QuickTime::TimeValue currentTime(QuickTime::TimeScale *scale) const;

	/**
	 * MCGetControllerBoundsRect: the movie and the bar together, in the
	 * coordinates of the movie.
	 */
	Common::Rect controllerBounds() const;

	/**
	 * MCSetControllerBoundsRect: the movie gets the rectangle less the bar and
	 * the bar goes under it.
	 */
	QuickTime::ComponentResult setControllerBounds(const Common::Rect &bounds);

	/** MCMovieChanged: the box of the movie changed, the bar follows. */
	QuickTime::ComponentResult movieChanged();

	// The component protocol

	/**
	 * The standard function that answers whether a selector is implemented is
	 * empty in all three releases: the answer is no for every selector, also for
	 * the ones that work.
	 */
	bool canDo(int16 selector) const override { return false; }

	/**
	 * A selector below the number of selectors of the release is decoded, any
	 * other one is a bad selector.
	 */
	QuickTime::ComponentResult dispatch(QuickTime::ComponentInstance *instance, int16 selector, void *params) override;

	// What the tests and the movie look at

	/** The part of the bar that holds the mouse, or kPartNone. */
	int capturedPart() const;

	/** The movie that the controller controls. */
	QuickTime::Movie *movie() const;

	/** The flags that SetFlags set. */
	uint32 flags() const { return _controllerFlags; }

	const ControllerLayout &layout() const { return _layout; }
	const ControllerBar &bar() const { return *_bar; }

	/**
	 * The volume slider that pops up beside the speaker while it is pressed. It is a
	 * window of its own in the original, at the left of the speaker and past the edges
	 * of the window of the movie; compose() draws it over the picture of the movie.
	 */
	bool faderShown() const { return _faderShown; }

	/**
	 * Where the slider is while it is up, in the coordinates of the picture, or an empty rectangle
	 * when it is not up. The original shows it in a window of its own at the left of the speaker.
	 * Without the slider in the picture (setPopupInSurface(false)) this is that window, which may
	 * reach beyond the picture; with it the window is moved to lie wholly inside the picture, as
	 * the original pins its window inside the screen, and the pointer works on it where it is.
	 */
	Common::Rect faderRect() const;

	/** The part of the picture that the slider covers. */
	Common::Rect faderArea() const;

	/** The slider for the host: see Movie::popupImage(). */
	bool popupImage(QuickTime::PopupImage &image, const QuickTime::DisplayModel &display) const;

	/** Whether compose() draws the slider into the picture. */
	void setPopupInSurface(bool inSurface) { _popupInSurface = inSurface; }

	/** The volume that the knob of the slider shows. */
	int faderVolume() const { return _faderVolume; }

	/** Make the layout again: the box of the movie changed. */
	void layoutChanged();

protected:
	QuickTime::ComponentResult controllerCall(QuickTime::ComponentInstance *instance, int16 selector, void *params) override;

private:
	/** Who holds the mouse. */
	enum Capture {
		kCaptureNone,
		kCapturePart,   // One of the parts of the bar; the member that follows says which.
		kCaptureFader
	};

	// controller.cpp
	void init();
	void setMovie();
	QuickTime::TimeValue movieDuration() const;
	QuickTime::TimeValue movieTime() const;
	int16 movieVolume() const;
	Common::Rect movieBox() const;
	Common::Rect barUnder(const Common::Rect &box) const;
	Common::Rect barInMovie() const;
	Common::Point pictureOffset() const;
	void updateLayout();
	ControllerBarState barState() const;
	void updateSliderThumb(QuickTime::TimeValue time);
	void clearSelectionBounds();
	void updateMovieDisplay(bool forcePlayback);
	void drawBadge();
	Common::Rect badgeArea() const;
	void runMovieTask();
	QuickTime::TimeValue nextFrameTime(QuickTime::TimeValue time, int direction) const;
	uint32 clockMillis() const;

	// controller_actions.cpp
	QuickTime::ComponentResult doActionNow(int16 action, void *parameter, bool internal);
	void idleBody();
	void idlePlayingEveryFrame();
	void idleWhenDone();
	void actionPlay(int32 rate, bool internal);
	void actionStep(int32 count, bool internal);
	void actionGoToTime(const ControllerTime &time, QuickTime::ComponentResult &result);
	void actionSetPlaySelection(int32 enable);
	QuickTime::ComponentResult actionMouseDown(const ControllerMouseDown &event);
	void actionKey(const ControllerKey &key);
	void goToEndOfSelection(bool useSelection);
	void goToBeginningOfSelection(bool useSelection);
	void jumpToInterestingPoint(bool forward);
	void setSelectionLimits(uint32 time);
	void setSelectionBegin(const ControllerTime &time, QuickTime::ComponentResult &result);
	void setSelectionDuration(const ControllerTime &time, QuickTime::ComponentResult &result);
	void applySelectionToMovie();
	void setPlayEveryFrame(bool enable, QuickTime::ComponentResult &result);
	void answerFlag(void *parameter, bool value) const;
	bool shiftDown() const;
	bool controlDown() const;

	// controller_events.cpp
	bool mouseDown(const Common::Point &where, uint32 wParam);
	bool mouseMove(const Common::Point &where);
	bool mouseUp(const Common::Point &where);
	void deliverDown(int part, const Common::Point &local, uint32 wParam);
	void deliverMove(int part, const Common::Point &local, uint32 wParam);
	void deliverUp(int part);
	void playDown();
	void playUp();
	void stepDown(int part, bool repeat);
	void stepUp();
	void stepTimers();
	void volumeDown();
	void volumeMove(const Common::Point &local);
	void volumeUp();
	void faderMove(const Common::Point &local);
	void faderUp();
	void sliderDown(const Common::Point &local, uint32 wParam);
	void sliderMove(const Common::Point &local, uint32 wParam);
	void sliderUp();
	void growBoxDown();
	void growBoxUp();
	void showFader();
	void hideFader();
	void setCapture(int part);
	void releaseCapture();
	int faderVolumeAt(int y) const;
	void movieClick(const Common::Point &where, bool doubleClick, uint32 now);
	bool moviePress(const Common::Point &where, uint32 wParam);

	LegacyMovie &_movie;
	QuickTime::Version _version;
	Common::ScopedPtr<ControllerBar> _bar;
	ControllerLayout _layout;
	int _button;

	// What the host set
	uint32 _controllerFlags;             // Of SetFlags: the step buttons, the volume, the palette.
	bool _hidden;
	bool _active;
	bool _keysEnabled;
	bool _looping;
	bool _palindrome;
	bool _playSelection;
	bool _playEveryFrame;
	bool _useBadge;
	Common::Rect _growBoxBounds;
	Common::Rect _ownBar;                // Where the bar is, in the coordinates of the movie.
	ActionFilter _filter;
	void *_filterRefCon;

	// What the controller remembers of the movie
	bool _playing;                       // The play button shows the pause symbol.
	bool _hasSound;
	bool _selectionGrows;
	bool _dragging;                      // The thumb of the time slider is held.
	bool _growBoxHeld;
	int32 _stickyError;
	int32 _videoTrackError;
	int32 _playRate;
	int32 _savedPlayRate;
	int32 _selectionBegin;
	int32 _selectionDuration;
	int32 _selectionAnchor;
	int32 _savedCurrentTime;
	int32 _lastDisplayedTime;
	int32 _movieTime;
	int32 _currentTime;
	uint32 _nextUpdateTime;
	int _trackWidth;
	bool _sliderSized;                   // The slider was placed with a size at least once.
	Common::Rect _timeSliderRect;
	int16 _fetchedVolume;
	int16 _faderVolume;
	Common::Point _lastClick;
	int32 _lastClickTime;
	uint32 _lastStopClickTime;
	uint32 _lastPressTime;
	Common::Point _lastPress;
	bool _taskDone;

	// The badge
	Common::Rect _badgeRegion;           // Where the badge was drawn last, in the coordinates of the movie; empty before the first time.
	bool _badgeOnScreen;                 // The last picture had the badge.

	// The mouse
	int _captureKind;
	int _capturePart;
	bool _faderShown;
	Common::Rect _faderRect;             // In the picture: the window that the pointer works on.
	int _faderPlaceLeft;                 // The left side of the window of the original.
	bool _popupInSurface;                // The slider is drawn into the picture.
	uint32 _stepFirstDue;                // When the delay of the held step button is over; 0 when there is none.
	uint32 _stepRepeatDue;               // The timer that repeats the step; 0 when there is none.
	int _stepPart;                       // The step button that holds the timers.
	uint32 _modifiers;                   // The keys that were down at the last event.

	// What the last draw showed
	Common::ScopedPtr<Graphics::ManagedSurface> _picture;
	ControllerBarState _drawnState;
	int _drawnLayout;
	Common::Rect _drawnBar;
	bool _drawn;
};

/** The parameters of the call by selector that sets the action filter. */
struct ControllerCallFilter {
	StandardController::ActionFilter filter;
	void *refCon;

	ControllerCallFilter() : filter(nullptr), refCon(nullptr) {}
};

} // End of namespace QuickTimeLegacy

#endif
