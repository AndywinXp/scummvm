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

#ifndef VIDEO_QUICKTIME_MODERN_CONTROLLER_BAR_H
#define VIDEO_QUICKTIME_MODERN_CONTROLLER_BAR_H

#include "common/rect.h"
#include "common/scummsys.h"
#include "graphics/managed_surface.h"
#include "graphics/surface.h"

#include "video/quicktime/resources.h"
#include "video/quicktime/types.h"

namespace QuickTimeModern {

static const int kControllerBarHeight = 16;

/**
 * The parts of the bar, as the controller numbers them. The thumb and the track
 * of the time slider are two parts: the track is the rectangle that the thumb
 * moves in, the thumb is the part that follows the movie time.
 */
enum ControllerElement {
	kElementNone = -1,
	kElementSpeaker = 0,
	kElementPlay = 1,
	kElementThumb = 2,
	kElementTrack = 3,
	kElementStepBack = 4,
	kElementStepForward = 5,
	kElementSizeBox = 6,
	kElementChapter = 7,
	kElementCustom = 8,
	kElementCount = 9
};

/**
 * The flags of the controller (SetFlags and GetFlags of the movie controller).
 */
enum ControllerFlag {
	kFlagSuppressMovieFrame = 1,
	kFlagSuppressStepButtons = 2,
	kFlagSuppressSpeakerButton = 4,
	kFlagUseWindowPalette = 8,
	kFlagDontInvalidate = 16,
	kFlagUseCustomButton = 32,
	kFlagLogicalMask = 0x80, // The one that tells the movie handlers that the controller has a bar of its own.
	kFlagLeaveMovieClickAlone = 0x200 // A press on the picture of the movie does not stop or start it (4.1.2 and later).
};

/**
 * Where the parts of the bar are. A part that does not fit has an empty
 * rectangle.
 *
 * The rectangles are in the coordinates of the picture that the movie draws
 * into; the thumb follows the movie time and is set apart from the layout.
 */
class ControllerLayout {
public:
	ControllerLayout();

	/**
	 * Place the parts of a bar.
	 *
	 * The buttons are 16 pixels wide and overlap by one pixel; what is left of the
	 * width is the time track. A bar that is too narrow for a track gives its
	 * pixels to the buttons that fit, in the order of the speaker, the play button
	 * and the step buttons.
	 *
	 * @param bar        The rectangle of the whole bar.
	 * @param flags      ControllerFlag bits.
	 * @param showSound  Whether the speaker button is wanted (the movie has sound).
	 * @param sizeBox    Whether the bar has a grow box in its corner.
	 */
	void place(const Common::Rect &bar, uint32 flags, bool showSound, bool sizeBox);

	/**
	 * Place the parts of a bar the way the newest release does: every button is 17
	 * pixels wide and starts 16 pixels after the previous one, and a time track of
	 * 32 pixels or less has no thumb.
	 */
	void placeSlots(const Common::Rect &bar, uint32 flags, bool showSound, bool sizeBox);

	const Common::Rect &bar() const { return _bar; }
	const Common::Rect &element(int index) const { return _elements[index]; }

	/** The part under a point, or kElementNone. */
	int hitTest(const Common::Point &point) const;

	/** Whether there is a time slider at all. */
	bool hasTrack() const { return !_elements[kElementTrack].isEmpty(); }

	/**
	 * Whether the time slider has a thumb: a track that is very narrow is drawn
	 * without one.
	 */
	bool hasThumb() const { return hasTrack() && !_narrowTrack; }

private:
	Common::Rect _bar;
	Common::Rect _elements[kElementCount];
	bool _narrowTrack;
};

/**
 * The step buttons as a slider of rates. A press on one of them with the control key held turns the two
 * buttons into a slider: the pointer over the middle is a rate of 0, to the left the movie plays backward
 * and to the right forward, at up to 2.5 times the preferred rate (3 times in 5.02), and a marker shows
 * the rate. The pointer far from the buttons gives the rate that the movie had.
 */
class ControllerShuttle {
public:
	/** The rectangle of the slider: the two step buttons together, in the way that the release looks at it. */
	static Common::Rect area(QuickTime::Version version, const ControllerLayout &layout);

	/** The part of the area that the rates are spread over. */
	static Common::Rect span(QuickTime::Version version, const Common::Rect &area);

	/** How far from the area the pointer still works the slider. */
	static int reach() { return 8; }

	/** The rate at a horizontal position, in units of the preferred rate, 16.16. */
	static QuickTime::Fixed rateAt(QuickTime::Version version, const Common::Rect &span, int x);

	/** The horizontal position of a rate, in units of the preferred rate, 16.16. */
	static int positionOf(QuickTime::Version version, const Common::Rect &span, QuickTime::Fixed rate);
};

/**
 * The parts of the bar that were drawn again, one at a time, after the whole bar
 * was drawn. The pixels that two parts share belong to the one that was drawn
 * last, so the order is part of what the bar looks like.
 */
struct ControllerRedrawList {
	enum Look {
		kLookNormal,        // The picture of the part at rest.
		kLookHeld,          // The picture of a pressed part, inside the border of the part.
		kLookHeldWhole      // The picture of a pressed part over the whole part, border and all.
	};

	int8 parts[kElementCount * 3];
	uint8 looks[kElementCount * 3];
	uint8 count;

	ControllerRedrawList() : count(0) {
		for (int i = 0; i < kElementCount * 3; i++) {
			parts[i] = (int8)kElementNone;
			looks[i] = kLookNormal;
		}
	}

	/** A part that is drawn again, in a look, moves to the end of the list. */
	void add(int element, uint8 look = kLookNormal) {
		uint kept = 0;
		for (uint i = 0; i < count; i++) {
			if (parts[i] != element || looks[i] != look) {
				parts[kept] = parts[i];
				looks[kept] = looks[i];
				kept++;
			}
		}

		parts[kept] = (int8)element;
		looks[kept] = look;
		count = (uint8)(kept + 1);
	}

	void clear() { count = 0; }

	bool operator==(const ControllerRedrawList &other) const {
		if (count != other.count)
			return false;

		for (uint i = 0; i < count; i++) {
			if (parts[i] != other.parts[i] || looks[i] != other.looks[i])
				return false;
		}

		return true;
	}
};

/**
 * The slider that pops up over the picture while the speaker is held down.
 * Its pictures are those of the release; the numbers say how the thumb
 * moves in them.
 */
struct ControllerPopup {
	int width;
	int height;
	int thumbHeight;    // The height of the thumb that the position of the thumb is worked out from.
	int span;           // How far the thumb moves.
	int markReach;      // The marks at the thirds cover the pixels from 0 to this at the left edge.
	int gap;            // The pixels between the window of the original and the speaker that it opens from.

	static ControllerPopup forVersion(QuickTime::Version version);
};

/**
 * What the bar shows: the state of the controller at the moment of the drawing.
 */
struct ControllerBarState {
	bool hasSound;          // The movie has a sound track: the speaker button is live.
	int16 volume;           // The volume of the movie, 8.8; it decides which speaker is shown.
	bool playing;           // The pause symbol is shown instead of the play symbol.
	bool pending;           // The play button waits for the movie to be ready.
	int pressedElement;     // The part that the mouse button holds down, or kElementNone.
	bool thumbPressed;      // The thumb is being dragged.
	bool editing;           // The selection of the movie can be edited: the thumb has a frame.
	QuickTime::TimeValue movieTime;    // The time that the thumb stands for.
	QuickTime::TimeValue duration;     // The length of the time track.
	QuickTime::TimeValue selectionStart;
	QuickTime::TimeValue selectionDuration;
	bool showSelection;     // The selection is drawn in the track.
	bool active;            // The controller is in the front: the buttons are drawn alive.
	ControllerRedrawList redrawn;   // The parts that were drawn again after the whole bar was.
	bool popup;             // The slider of the volume is up.
	Common::Point popupOrigin;      // Where its top left corner is in the picture.
	Common::Rect popupClip;         // The part of the picture that it may cover.
	int popupVolume;        // The volume that its thumb shows, from 0 to popupMaxVolume.
	int popupMaxVolume;     // 256, or 768 when the slider was opened with the shift key.
	bool shuttle;           // The step buttons are a slider of rates.
	QuickTime::Fixed shuttleRate;   // The rate over the preferred rate, 16.16: where the marker is.

	bool operator==(const ControllerBarState &other) const {
		return redrawn == other.redrawn && hasSound == other.hasSound && volume == other.volume && playing == other.playing && pending == other.pending &&
			pressedElement == other.pressedElement && thumbPressed == other.thumbPressed && editing == other.editing && movieTime == other.movieTime &&
			duration == other.duration && selectionStart == other.selectionStart && selectionDuration == other.selectionDuration &&
			showSelection == other.showSelection && active == other.active && popup == other.popup &&
			(!popup || (popupOrigin == other.popupOrigin && popupClip == other.popupClip && popupVolume == other.popupVolume &&
				popupMaxVolume == other.popupMaxVolume)) && shuttle == other.shuttle && (!shuttle || shuttleRate == other.shuttleRate);
	}

	ControllerBarState() : hasSound(false), volume(255), playing(false), pending(false), pressedElement(kElementNone), thumbPressed(false), editing(false),
		movieTime(0), duration(0), selectionStart(0), selectionDuration(0), showSelection(false), active(true), popup(false), popupVolume(0),
		popupMaxVolume(256), shuttle(false), shuttleRate(0) {}
};

/**
 * The look of the bar. It holds the pictures of the original (from the
 * resource pack) and draws a layout into a picture; without the pack the bar is
 * a plain grey strip with the same parts.
 *
 * The three releases draw differently: 3.0 copies flat frames from a sheet of
 * buttons and fills the track with a pattern, 4.1.2 does the same with a sheet of
 * rounded buttons, 5.02 cuts every part from one picture.
 */
class ControllerBar {
public:
	/**
	 * @param resources  The resource pack, or 0 for a plain bar; it must outlive the bar.
	 */
	ControllerBar(QuickTime::Version version, const QuickTime::ResourcePack *resources);
	~ControllerBar();

	/**
	 * Whether the pictures of the original were found; else the bar is plain.
	 */
	bool hasPictures() const { return _sheet != nullptr || _image != nullptr; }

	/**
	 * The colours that the system gives the buttons: the button face and the
	 * text. 3.0 makes the colours of its buttons from them.
	 *
	 * @param face  0xRRGGBB
	 * @param text  0xRRGGBB
	 */
	void setSystemColors(uint32 face, uint32 text);

	/** The x coordinate of the thumb of the slider for a time, left side. */
	int thumbPosition(const ControllerLayout &layout, QuickTime::TimeValue movieTime, QuickTime::TimeValue duration) const;

	QuickTime::TimeValue positionToTime(const ControllerLayout &layout, int x, QuickTime::TimeValue duration) const;

	Common::Rect thumbRect(const ControllerLayout &layout, QuickTime::TimeValue movieTime, QuickTime::TimeValue duration) const;

	/**
	 * Draw the whole bar, and the slider of the volume over the picture when
	 * the state has it up.
	 *
	 * @param surface  The picture of the movie; the bar is drawn at its place in it.
	 * @param layout   Where the parts go.
	 * @param state    What they show.
	 */
	void draw(Graphics::ManagedSurface &surface, const ControllerLayout &layout, const ControllerBarState &state) const;

	/**
	 * Draw the slider that pops up while the speaker is held down. What lies
	 * outside the picture is left out, and so is the slider on a picture of
	 * palette indices.
	 *
	 * @param surface    The picture of the movie.
	 * @param origin     Where the top left corner of the slider goes.
	 * @param clip       The part of the picture that the slider may cover.
	 * @param volume     The volume of the thumb, from 0 to maxVolume.
	 * @param maxVolume  The volume at the top of the slider: 256, or 768 with marks at the thirds.
	 */
	void drawPopup(Graphics::ManagedSurface &surface, const Common::Point &origin, const Common::Rect &clip, int volume, int maxVolume) const;

	/**
	 * The same for a slider of other numbers than the one of the standard controller
	 * of the release, as the controller of QuickTime VR has.
	 */
	void drawPopup(Graphics::ManagedSurface &surface, const Common::Point &origin, const Common::Rect &clip, const ControllerPopup &popup, int volume,
		int maxVolume) const;

private:
	struct Painter;

	void loadSheet();
	void loadImage();
	void loadPatterns();
	void loadPopup();
	void buildPalette();

	void drawPlain(Painter &painter, const ControllerLayout &layout, const ControllerBarState &state) const;
	void drawSheet(Painter &painter, const ControllerLayout &layout, const ControllerBarState &state) const;
	void drawSheetPart(Painter &painter, const ControllerLayout &layout, const ControllerBarState &state, int part, int look, bool again) const;
	void drawTrack(Painter &painter, const ControllerLayout &layout, const ControllerBarState &state) const;
	void drawShuttleSheet(Painter &painter, const ControllerLayout &layout, const ControllerBarState &state) const;
	void drawShuttleImage(Painter &painter, const ControllerLayout &layout, const ControllerBarState &state) const;
	void paintOval(Painter &painter, const Common::Rect &oval, uint32 fill, uint32 outline) const;
	void drawImageBar(Graphics::ManagedSurface &surface, const ControllerLayout &layout, const ControllerBarState &state) const;
	void drawImage(Painter &painter, const ControllerLayout &layout, const ControllerBarState &state) const;
	void drawImagePartOf(Painter &painter, const ControllerLayout &layout, const ControllerBarState &state, int part, int look) const;
	void drawImageTrack(Painter &painter, const ControllerLayout &layout, const ControllerBarState &state) const;
	void drawImageElement(Painter &painter, const ControllerLayout &layout, int element, int column, int maskColumn, int row, bool pressed, bool active) const;
	void drawImagePart(Painter &painter, const ControllerLayout &layout, int element, const Common::Rect &target, int column, int maskColumn,
		int row, bool pressed, bool active) const;
	void drawImageStretched(Painter &painter, const ControllerLayout &layout, const Common::Rect &target, int imageLeft, int imageRight, int cap,
		bool active) const;
	void copyImage(Painter &painter, const Common::Rect &source, const Common::Rect &target) const;
	void copyImageMasked(Painter &painter, const Common::Rect &source, const Common::Rect &mask, const Common::Rect &place) const;
	void drawRoundThumb(Painter &painter, int frame, const Common::Rect &thumb) const;
	void drawPopupPlain(Graphics::ManagedSurface &surface, const Common::Point &origin, const Common::Rect &clip, const ControllerPopup &popup, int volume,
		int maxVolume) const;
	void drawFrame(Painter &painter, const Common::Rect &bar, int frame, int row, int sourceWidth, const Common::Rect &target, bool whole = false) const;
	void drawButton(Painter &painter, const Common::Rect &bar, int frame, int look, const Common::Rect &target, bool again) const;
	void fillPattern(Painter &painter, const Common::Rect &bar, const Common::Rect &area, const Graphics::Surface &pattern) const;

	QuickTime::Version _version;
	const QuickTime::ResourcePack *_resources;
	uint32 _faceColor;
	uint32 _textColor;

	Graphics::Surface *_sheet;          // The frames of the buttons, one palette index per pixel.
	byte _sheetPalette[16 * 3];         // Their colours.
	Graphics::Surface *_trackPattern;   // The 16 by 16 pattern that the time track is filled with.
	Graphics::Surface *_image;          // The picture that holds every part of the newest bar.
	Graphics::Surface *_popupBackground; // The slider of the volume and its thumb: one palette index per pixel before 5.02, 32 bits after.
	Graphics::Surface *_popupThumb;
	byte _popupPalette[16 * 3];         // Their colours, in the releases that draw them with the colours of their own.
};

} // End of namespace QuickTimeModern

#endif
