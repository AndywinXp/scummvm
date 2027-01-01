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

#ifndef VIDEO_QUICKTIME_VR_BAR_H
#define VIDEO_QUICKTIME_VR_BAR_H

#include "common/array.h"
#include "common/ptr.h"
#include "common/rect.h"
#include "common/str.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/resources.h"

/**
 * @file
 * The bar under the view of a QuickTime VR movie: the buttons that zoom, go back,
 * show the hot spots and set the volume, the text that names what the pointer is
 * over, and what the mouse does to them. The bar looks different in each release;
 * its pictures are read from the resource pack.
 */

namespace QuickTimeVr {

class BarArt;

static const int kBarHeight = 16;

/** The width of the bar of a movie that has no picture. */
static const int kBarDefaultWidth = 160;

/**
 * The parts of the bar, in the order that they are drawn. The releases number
 * them from 0 or from 1; these are the same in all of them.
 */
enum BarPart {
	kBarNone = -1,
	kBarVolume = 0,
	kBarBack,
	kBarZoomOut,
	kBarZoomIn,
	kBarHotSpots,
	kBarTranslate,
	kBarHelp,
	kBarSizeBox,
	kBarStatus,
	kBarPartCount
};

/**
 * The flags of the bar, as the controller of the original takes them; the bits
 * that are not listed are not used.
 */
enum BarFlag {
	kBarFlagNoVolume = 0x4,        // The volume button is left out, whatever the movie has.
	kBarFlagHelp = 0x20,           // The help button is shown.
	kBarFlagNoBack = 0x10000,
	kBarFlagNoZoom = 0x20000,
	kBarFlagNoHotSpots = 0x40000,
	kBarFlagNoTranslate = 0x80000,
	kBarFlagNoHelpText = 0x100000  // The buttons do not name themselves in the status text.
};

/** The flags that a value with the highest bit set gives. */
enum BarExtendedFlag {
	kBarExtendedVolume = 0x4       // The volume button is shown for a movie without sound.
};

/** The way that the zoom buttons are held, for BarHost::holdZoom(). */
enum BarZoom {
	kBarZoomNone = 0,
	kBarZoomingIn = 1,
	kBarZoomingOut = 2
};

/**
 * The volume of a movie after one of the arrow keys that set it, as the
 * controller of the original works it out: a step of 64 up or down, which the alt
 * key makes so large that the volume goes to its end, and a limit of the full
 * volume, which the shift key makes three times as high. The bar does not take
 * the keys; the controller that owns the movie does, with this.
 *
 * @param volume     The volume now: 256 is the full volume, a negative one is silent.
 * @param up         Whether the key is the up arrow.
 * @param modifiers  The modifier keys that are held, as Common::KBD_ALT and Common::KBD_SHIFT.
 * @param step       The step of a key: 64, or the one that a movie of the newest release sets.
 */
int volumeAfterKey(int volume, bool up, int modifiers, int step = 64);

/**
 * The messages of the bar for a movie that cannot be shown, in the order of the list of the resources:
 * no memory, a wrong version, bad data, any other error, no controller for an object, and a host that
 * cannot show the movie.
 */
void loadStatusTexts(const QuickTime::ResourcePack &resources, QuickTime::Version version, Common::Array<Common::String> &texts);

/** Where the parts of the bar are, in pixels from its top left corner. */
struct BarRects {
	Common::Rect part[kBarPartCount];  // An empty rectangle: the part is not shown.
};

/**
 * What the bar shows: the state of every part at the moment of drawing. Two
 * looks that are equal draw the same picture.
 */
struct BarLook {
	int width;
	int8 state[kBarPartCount];    // 0 not shown, 1 unavailable, 2 ready, 3 pressed or switched on.
	uint8 volumeLevel;            // Which speaker the volume button shows: 0 loud, 1 medium, 2 low, 3 silent.
	bool dimmed;                  // The status text is drawn in a lighter colour.
	Common::String text;          // The status text.

	BarLook();
	bool operator==(const BarLook &other) const;
	bool operator!=(const BarLook &other) const { return !(*this == other); }
};

/**
 * The slider of the volume that pops up while the volume button is held down:
 * where the original puts its window and what its thumb shows. The original shows
 * it in a window of its own, at the left of the button, with the thumb under the
 * pointer at the volume that the movie had.
 */
struct BarPopup {
	Common::Rect window;    // From the top left corner of the bar: the window of the original, or where the bar was told to keep it.
	int placeLeft;          // The left side of the window of the original, at the left of the button; the window is at 0.
	int thumbHeight;        // The height of the thumb that the position of the thumb is worked out from.
	int span;               // How far the thumb moves.
	int volume;             // The volume that the thumb shows, from 0 to maxVolume.
	int maxVolume;          // 256, or 768 when the shift key was held at the press.

	BarPopup() : placeLeft(0), thumbHeight(0), span(0), volume(0), maxVolume(256) {}

	bool operator==(const BarPopup &other) const {
		return window == other.window && volume == other.volume && maxVolume == other.maxVolume;
	}

	bool operator!=(const BarPopup &other) const { return !(*this == other); }
};

/**
 * What the bar asks of the player that owns it, and what it does to it.
 */
class BarHost {
public:
	virtual ~BarHost() {}

	/** The time in sixtieths of a second. */
	virtual uint32 ticks() const = 0;

	/** The modifier keys that are held, as Common::KBD_SHIFT and the others. */
	virtual int modifiers() const = 0;

	/** Whether the keys are on: the help texts then name them. */
	virtual bool keysEnabled() const = 0;

	/** Whether the movie has sound, so that the bar has a volume button. */
	virtual bool hasSound() const = 0;

	/**
	 * The volume of the movie: 256 is the full volume, a negative one is
	 * silent.
	 */
	virtual int volume() const = 0;
	virtual void setVolume(int volume) = 0;

	/** Whether there is a view to go back to. */
	virtual bool canGoBack() const = 0;
	virtual void goBack() = 0;

	virtual bool canZoom() const = 0;

	/**
	 * Zoom while a button is held; the view moves as it does for the zoom keys.
	 */
	virtual void holdZoom(BarZoom zoom) = 0;

	/** Whether the node has hot spots to show. */
	virtual bool hotSpotsAvailable() const = 0;
	virtual bool hotSpotsShown() const = 0;

	/**
	 * Show or hide the hot spots.
	 *
	 * @param always  Whether they are shown while the view moves too.
	 */
	virtual void showHotSpots(bool shown, bool always) = 0;

	/**
	 * Whether an object can be moved across its picture, and whether a press
	 * does that.
	 */
	virtual bool canTranslate() const = 0;
	virtual bool translating() const = 0;
	virtual void setTranslating(bool translating) = 0;

	virtual void helpPressed() = 0;

	/**
	 * The size box is dragged.
	 *
	 * @param distance   Where the pointer is now, from where it was pressed.
	 */
	virtual void sizeBoxDragged(const Common::Point &distance, int modifiers) = 0;

	virtual void statusChanged(const Common::String &text) = 0;

	/** The pointer is over the bar: it is the ordinary arrow. */
	virtual void showArrow() = 0;
};

/**
 * The bar of a QuickTime VR movie: where its buttons are, what they show, and
 * what the mouse does to them. It draws nothing of the view.
 *
 * A press on a button is not a loop that waits for the mouse; mouseDown(),
 * stillDown() and mouseUp() are called as the mouse does it, and stillDown()
 * once at every idle while the mouse is held. Points are in pixels from the top
 * left corner of the bar.
 */
class Bar {
public:
	/**
	 * @param host       The player; it must outlive the bar.
	 * @param resources  The resource pack with the pictures and the texts.
	 */
	Bar(QuickTime::Version version, BarHost &host, const QuickTime::ResourcePack &resources);
	~Bar();

	/** Whether the pictures were found: a bar without them is not shown. */
	bool valid() const;

	void setWidth(int width);
	int width() const { return _width; }

	/**
	 * Set the flags of the controller of the original, which choose the buttons.
	 *
	 * A value with the highest bit set is for the extended flags.
	 */
	void setFlags(uint32 flags);

	/** Show or hide the size box in the right corner. */
	void setSizeBox(bool shown);

	BarRects layout(int width) const;

	/** The part under a point, kBarNone for none. */
	int partAt(const Common::Point &point) const;

	bool contains(const Common::Point &point) const;

	void enter();

	/**
	 * The pointer is over the bar, with no button of the mouse down: the status
	 * text names the button under it.
	 */
	void hover(const Common::Point &point);

	/** The pointer left the bar, or the movie. */
	void leave();

	/**
	 * The mouse button went down.
	 *
	 * @return whether the press is in the bar
	 */
	bool mouseDown(const Common::Point &point);

	void stillDown(const Common::Point &point);

	void mouseUp(const Common::Point &point);

	/** What the bar does between two events: a click waits for a second one. */
	void idle();

	/**
	 * Set the status text, as the name of a hot spot is.
	 *
	 * @param text    The text; empty for none.
	 * @param dimmed  Whether it is drawn in a lighter colour.
	 */
	void setStatusText(const Common::String &text, bool dimmed);
	const Common::String &statusText() const { return _text; }

	BarLook look() const { return lookFor(_width); }

	/**
	 * The slider of the volume.
	 *
	 * @param popup  Receives where it is and what it shows.
	 * @return whether it is up: the volume button is held down
	 */
	bool popup(BarPopup &popup) const;

	/**
	 * Keep the window of the slider of the volume inside a rectangle, as the original pins its
	 * window inside the screen; the pointer then works on the window where it is. A press that
	 * starts the slider takes the rectangle as it is then.
	 *
	 * @param bounds  From the top left corner of the bar; an empty rectangle keeps nothing.
	 */
	void setPopupBounds(const Common::Rect &bounds) { _popupBounds = bounds; }

	/** Whether it looks different from the last time it was drawn. */
	bool needsDraw() const;

	/**
	 * Draw the bar.
	 *
	 * @param area     Where it goes in the picture; its width is the width of the bar.
	 */
	void draw(Graphics::ManagedSurface &surface, const Common::Rect &area);

private:
	enum HeldAction {
		kHeldNothing,
		kHeldBack,
		kHeldZoomOut,
		kHeldZoomIn,
		kHeldHotSpots,
		kHeldMute
	};

	/** The button that is held, and how its press is going. */
	struct Held {
		int part;
		HeldAction action;
		bool pointerInside;
		bool drawnDown;
		int volume;

		Held() : part(kBarNone), action(kHeldNothing), pointerInside(false), drawnDown(false), volume(0) {}
	};

	BarLook lookFor(int width) const;
	void loadTexts(const QuickTime::ResourcePack &resources);
	bool partEnabled(int part) const;
	int stateOf(int part) const;
	Common::String helpText(int part) const;
	void setStatus(const Common::String &text, bool dimmed);

	void beginPress(int part, HeldAction action, const Common::Point &point);
	void trackPress(const Common::Point &point);
	bool endPress(const Common::Point &point);
	void pressDown();
	void pressUp();
	void finishLongClick();

	void pressHotSpots(bool sameClick, const Common::Point &point);
	void startVolume(const Common::Point &point);
	void trackVolume(const Common::Point &point);
	void startSizeBox(const Common::Point &point);

	QuickTime::Version _version;
	BarHost &_host;
	Common::ScopedPtr<BarArt> _art;
	Common::Array<Common::String> _help;
	Common::Array<Common::String> _helpWithKeys;

	int _width;
	uint32 _flags;
	uint32 _extendedFlags;
	bool _sizeBox;

	Common::String _text;
	bool _textDimmed;
	bool _overBar;
	int _hovered;
	bool _buttonDown[kBarPartCount];

	Held _held;
	bool _longClickPending;
	bool _releasedInside;
	uint32 _lastClickWhen;
	Common::Point _lastClickPoint;
	int _lastClickPart;
	int _pressModifiers;

	bool _volumeTracking;
	int _volumeMax;
	int _volumeAtDown;
	int _volumeApplied;
	int _volumeLocalY;
	int _volumePressY;
	bool _volumeSeenInside;
	bool _volumeFirst;
	Common::Rect _popupBounds;

	bool _sizeBoxDragging;
	Common::Point _sizeBoxPress;
	Common::Point _sizeBoxLast;
	int _sizeBoxModifiers;

	bool _drawnKnown;
	BarLook _drawn;
};

} // End of namespace QuickTimeVr

#endif
