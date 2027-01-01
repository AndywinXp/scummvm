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

#ifndef VIDEO_QUICKTIME_LEGACY_CONTROLLER_BAR_H
#define VIDEO_QUICKTIME_LEGACY_CONTROLLER_BAR_H

#include "common/array.h"
#include "common/rect.h"
#include "common/scummsys.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/display.h"
#include "video/quicktime/resources.h"
#include "video/quicktime/types.h"

namespace QuickTimeLegacy {

class ControllerCanvas;

/**
 * The height of the bar, and the side of a button counting its frame, on the
 * display that the player ran on.
 */
static const int kControllerBarHeight = 18;

/** The same on a display with large scroll bars. */
static const int kControllerLargeBarHeight = 26;

/**
 * The parts of the bar, in the order in which the original draws them: a part
 * that comes later is drawn over the one before. Where two parts overlap the
 * one with the higher number is on top, and it is the one that a mouse press
 * finds first.
 */
enum ControllerPart {
	kPartNone = -1,
	kPartGrowBox = 0,
	kPartPlay,
	kPartSlider,
	kPartStepBack,
	kPartStepForward,
	kPartVolume,
	kPartCount
};

/**
 * The numbers of a bar that depend on the size of its buttons: where the track
 * of the slider starts, how big its thumb is and how the panel of the volume
 * slider is made.
 */
struct ControllerMetrics {
	int button;          // The width and the height of a button, counting its frame.
	int sliderX;         // The margin of the slider track on both sides.
	int sliderY;         // The margin above and below the track.
	int thumbWidth;
	int thumbHeight;
	int panelWidth;      // The size of the panel of the volume slider that pops up.
	int panelHeight;
	int knobX;           // How far the knob of the volume slider is from the top of its track when it is at the bottom.
	int faderTrack;      // The distance that the knob moves.
	int faderY;          // The top of the track in the panel.

	static ControllerMetrics forButtonSize(int button);
};

/**
 * Where the parts of a bar are.
 *
 * The bar is a window with six parts that overlap by one pixel, so that their
 * frames are shared; the narrower the bar, the fewer parts it shows (six
 * layouts, the first one whose width fits). A part that the layout leaves out
 * is hidden. Rectangles are in the coordinates of the bar and include the
 * frame; a press is found by the inside of the frame only.
 */
class ControllerLayout {
public:
	ControllerLayout();

	/**
	 * Place the parts for a bar of a width. A bar that is narrower than the
	 * narrowest layout leaves the parts where they are.
	 *
	 * @param button           The size of a button.
	 * @param controllerFlags  Bit 2 takes the step buttons away, bit 4 the speaker.
	 * @return the number of the layout, or -1
	 */
	int place(int width, int height, int button, uint32 controllerFlags, bool growBox);

	bool shown(int part) const { return _shown[part]; }
	const Common::Rect &rect(int part) const { return _rects[part]; }

	/** The inside of the frame of a part. */
	Common::Rect client(int part) const;

	/**
	 * The part whose inside holds a point of the bar, the one on top first, or
	 * kPartNone.
	 */
	int hitTest(const Common::Point &point) const;

	int number() const { return _number; }

private:
	void show(int part, int left, int top, int width, int height);
	void hide(int part);

	Common::Rect _rects[kPartCount];
	bool _shown[kPartCount];
	int _number;
};

enum SpeakerLook {
	kSpeakerNoSupport,  // The sound device is missing.
	kSpeakerMuted,      // The movie has no sound, or plays every frame.
	kSpeakerLoud,       // Above 192.
	kSpeakerMedium,     // Above 64.
	kSpeakerLow,        // Above 0.
	kSpeakerSilent
};

/**
 * What the bar shows at the moment of the drawing; the controller makes it from
 * its own state.
 */
struct ControllerBarState {
	bool active;            // The controller is activated: the buttons are drawn alive.
	bool monochrome;        // The display has two colours.
	bool playing;           // The pause symbol is shown instead of the play symbol.
	int pressedPart;        // The button that holds the mouse, or kPartNone.
	bool volumePressed;     // The speaker or the slider that pops up holds the mouse.
	bool growBoxPressed;    // The grow box is being dragged.
	bool thumbPressed;      // The thumb of the time slider is being dragged.
	SpeakerLook speaker;
	QuickTime::TimeValue movieTime;
	QuickTime::TimeValue duration;           // The time that the whole track stands for.
	QuickTime::TimeValue selectionStart;     // -1 for no selection.
	QuickTime::TimeValue selectionDuration;
	int trackWidth;         // The width of the track of the slider between its margins.
	bool fader;             // The slider of the volume is up.
	Common::Point faderOrigin;      // Where its top left corner is in the picture.
	Common::Rect faderClip;         // The part of the picture that it may cover.
	int faderVolume;        // The volume that its knob shows.

	ControllerBarState();
};

/**
 * The look of the bar. It holds the pictures of the original (from the resource
 * pack) and draws a layout into a picture; without the pack the buttons are
 * plain grey and the slider has no thumb.
 */
class ControllerBar {
public:
	/**
	 * @param version    The release whose bar is drawn.
	 * @param button     The size of a button, 18 or 26.
	 * @param resources  The resource pack, or 0 for a plain bar; it must outlive the bar.
	 */
	ControllerBar(QuickTime::Version version, int button, const QuickTime::ResourcePack *resources);

	/** Whether the pictures of the original were found. */
	bool hasPictures() const { return _hasPictures; }

	const ControllerMetrics &metrics() const { return _metrics; }

	/**
	 * The width of the track of a slider that is as wide as given (the frame
	 * included): the part between its two margins.
	 */
	int trackWidth(int sliderWidth) const;

	/**
	 * The position of the left side of the thumb, in the slider, for a time.
	 */
	int thumbPosition(int trackWidth, QuickTime::TimeValue movieTime, QuickTime::TimeValue duration) const;

	QuickTime::TimeValue positionToTime(int trackWidth, int position, QuickTime::TimeValue duration) const;

	/**
	 * Draw the whole bar.
	 *
	 * @param surface  The picture of the movie.
	 * @param bar      The place of the bar in it; nothing is drawn outside.
	 * @param display  The display that the picture is for: it chooses the colours.
	 */
	void draw(Graphics::ManagedSurface &surface, const Common::Rect &bar, const QuickTime::DisplayModel &display, const ControllerLayout &layout,
		const ControllerBarState &state) const;

	/**
	 * Draw the panel of the volume slider and its knob.
	 *
	 * @param surface  The picture of the movie.
	 * @param origin   Where the top left corner of the panel goes.
	 * @param clip     The part of the picture that the panel may cover; what is outside of it
	 *                 is left out.
	 * @param display  The display that the picture is for.
	 * @param volume   The volume that the knob shows; the sign is not looked at.
	 */
	void drawFader(Graphics::ManagedSurface &surface, const Common::Point &origin, const Common::Rect &clip, const QuickTime::DisplayModel &display,
		int volume) const;

	/** The height of the knob above the bottom of the track, for a volume. */
	int knobPosition(int volume) const;

	/**
	 * Draw the badge, the icon that a movie with a hidden controller shows while it stands. What the
	 * mask of the icon leaves out is not drawn.
	 *
	 * @param surface  The picture of the movie.
	 * @param origin   Where the top left corner of the icon goes.
	 * @param display  The display that the picture is for: it chooses the colours.
	 */
	void drawBadge(Graphics::ManagedSurface &surface, const Common::Point &origin, const QuickTime::DisplayModel &display) const;

private:
	/** A picture of the original: one 0xAARRGGBB word for each pixel. */
	struct Picture {
		int width;
		int height;
		Common::Array<uint32> pixels;

		Picture() : width(0), height(0) {}
		bool empty() const { return pixels.empty(); }
	};

	void load(Picture &picture, QuickTime::ResourcePack::Kind kind, int id);
	int bitmapOf(int part, const ControllerBarState &state) const;
	void drawPart(ControllerCanvas &canvas, int part, const Common::Rect &inside, const ControllerBarState &state) const;
	void drawSlider(ControllerCanvas &canvas, const Common::Rect &inside, const ControllerBarState &state) const;

	QuickTime::Version _version;
	ControllerMetrics _metrics;
	const QuickTime::ResourcePack *_resources;
	bool _hasPictures;
	Common::Array<Picture> _bitmaps;  // By the number of the resource: the buttons 1 to 29, and 101 to 129 for the large bar.
	Common::Array<Picture> _icons;    // By the number of the resource, 500 to 508.
	Common::Array<Picture> _panels;   // The panel of the volume slider, 507 and 508.
};

} // End of namespace QuickTimeLegacy

#endif
