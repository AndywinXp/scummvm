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

#ifndef VIDEO_QUICKTIME_VR_PLAYER_H
#define VIDEO_QUICKTIME_VR_PLAYER_H

#include "common/array.h"
#include "common/events.h"
#include "common/rect.h"
#include "common/str.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/common/region.h"
#include "video/quicktime/runtime.h"
#include "video/quicktime/vr/bar.h"
#include "video/quicktime/vr/object.h"
#include "video/quicktime/vr/source.h"
#include "video/quicktime/vr/tiles.h"
#include "video/quicktime/vr/types.h"
#include "video/quicktime/vr/world.h"

/**
 * @file
 * The interface of QuickTime VR for a host: a movie, its nodes, the view, the
 * hot spots, the mouse and the keys. It is the same for every release; the
 * engine behind it is the one that the release had. The glue of an engine makes
 * a player when it opens a movie that holds QuickTime VR, and a game or the
 * testbed drives it through this class.
 */

namespace Graphics {
class Cursor;
}

namespace QuickTimeVr {

/** What happens to a hot spot under the pointer, as the callback is told. */
enum HotSpotEvent {
	kHotSpotEnter = 0,
	kHotSpotWithin = 1,
	kHotSpotLeave = 2
};

/**
 * The directions of a nudge, in degrees counted counter-clockwise from the
 * right.
 */
enum NudgeDirection {
	kNudgeRight = 0,
	kNudgeUp = 90,
	kNudgeLeft = 180,
	kNudgeDown = 270
};

/** The view states of an object that a host can read and set. */
enum ViewStateKind {
	kViewStateDefault = 0,    // The state that a view starts in.
	kViewStateCurrent = 2,
	kViewStateMouseDown = 3   // The state that a press shows.
};

/** The properties of the swing of a panorama. */
enum TransitionProperty {
	kTransitionSpeed = 1,
	kTransitionDirection = 2
};

/**
 * A cursor of the original, by the id that its resource had; the glue looks it
 * up in the resource pack and shows it.
 */
struct CursorRef {
	int32 resourceId;
	bool arrow;         // The host shows its ordinary arrow; resourceId is not used.
	bool custom;        // A hot spot named the cursor: the movie may carry it, and it is looked for there first.

	CursorRef() : resourceId(0), arrow(true), custom(false) {}
};

/**
 * What a player asks of its host and tells it: the clock, the keys that are held
 * and the things that happen to the view.
 *
 * Every call comes from the thread that drives the player. A host that does not
 * care about an event leaves the default.
 */
class PlayerHost {
public:
	virtual ~PlayerHost() {}

	/** The time in sixtieths of a second. */
	virtual uint32 ticks() const = 0;

	/** The time in microseconds, for the speed of a drag. */
	virtual uint64 microseconds() const = 0;

	/**
	 * The modifier keys that are held now, as Common::KBD_SHIFT and the others.
	 */
	virtual int modifiers() const { return 0; }

	/**
	 * The view is about to leave a node. A host that answers false cancels the
	 * move; the call that asked for it then answers kErrUserCanceled or -1 as the
	 * release does (a refusal is a cancel from 4.1.2 on).
	 */
	virtual bool leavingNode(uint32 fromId, uint32 toId) { return true; }

	/**
	 * The view entered a node; the first node is entered when the player is
	 * made.
	 */
	virtual void enteringNode(uint32 nodeId) {}

	/** The pointer entered, moved within, or left a hot spot. */
	virtual void mouseOverHotSpot(uint32 id, HotSpotEvent event) {}

	/**
	 * An event happened to the node, or to one of its hot spots, that the movie may have a script for. It is
	 * told from QuickTime 4.1.2 on, and only when the movie says that its nodes have scripts.
	 *
	 * @param type       The event: 'fram' when a node has been entered, 'idle' every period that the movie
	 *                   chose, 'clik' when a hot spot is pressed, 'cend' when the press ends, 'trig' when a
	 *                   hot spot is triggered, 'entr' and 'exit' when the pointer enters and leaves one.
	 * @param hotSpotId  The hot spot that the event is for, 0 for the node.
	 */
	virtual void nodeEvent(QuickTime::OSType type, uint32 hotSpotId) {}

	/**
	 * A hot spot of the type 'url ' was triggered: the host opens the address.
	 */
	virtual void openUrl(const Common::String &url) {}

	/**
	 * The text that the bar shows: the name of the hot spot under the pointer,
	 * or empty.
	 */
	virtual void statusText(const Common::String &text) {}

	virtual void cursorChanged(const CursorRef &cursor) {}

	/** The picture is out of date: draw() when convenient. */
	virtual void viewChanged() {}

	/**
	 * The hot spot that the picture of an object shows at a point. The hot spots of an object are
	 * the pixels of a track that the movie shows together with the image track, so the movie
	 * knows them.
	 *
	 * @param hotSpotTrackId  The track of the hot spot pictures of the node.
	 * @param imageTrackId    The image track of the node: the hot spot picture is drawn with the matrix
	 *                        and the clip that this track has.
	 * @param point           In the coordinates of the picture of the movie.
	 * @return the id of the hot spot, 0 for none
	 */
	virtual uint32 objectHotSpotAt(uint32 hotSpotTrackId, uint32 imageTrackId, const Common::Point &point) { return 0; }

	/**
	 * Where the image track of an object lies in the picture of the movie when the view has taken it over: the box that the
	 * view zooms and moves the track in. The track lies at the place that the movie gives it, and one that is smaller than the
	 * track of the nodes is in the middle of it.
	 *
	 * @param imageTrackId  The image track of the node.
	 * @param viewRect      The rectangle of the view.
	 * @return the box; the rectangle of the view when the host does not say
	 */
	virtual Common::Rect objectImageBox(uint32 imageTrackId, const Common::Rect &viewRect) { return viewRect; }

	/** An object node shows another frame: the movie has to go there. */
	virtual void showObjectFrame(const ObjectFrame &frame) {}

	/** @name The volume button of the bar */
	//@{
	/** Whether the movie has sound: the bar then has a volume button. */
	virtual bool hasSound() const { return false; }

	/**
	 * The volume of the movie: 256 is the full volume and a negative number a
	 * silent movie that remembers its volume.
	 */
	virtual int volume() const { return 256; }

	/** The user set the volume with the button of the bar. */
	virtual void setVolume(int volume) {}
	//@}

	/** The user pressed the help button of the bar. */
	virtual void helpPressed() {}

	/**
	 * The user drags the size box of the bar. The first call comes when the box is
	 * pressed, with no distance, and one follows every change of where the pointer
	 * is or of the keys that are held.
	 *
	 * @param distance   Where the pointer is, from where it was pressed, in the
	 *                   coordinates of the picture.
	 * @param modifiers  The modifier keys that are held, as Common::KBD_SHIFT and
	 *                   the others.
	 */
	virtual void sizeBoxDragged(const Common::Point &distance, int modifiers) {}
};

/** What the host decides when it makes a player. */
struct PlayerOptions {
	QuickTime::Version version;          // The release that the player follows.
	MovieSource *source;                      // The movie; must outlive the player.
	TileDecoder *tiles;                       // Decodes the image tracks; must outlive the player.
	PlayerHost *host;                         // Must outlive the player.
	const QuickTime::DisplayModel *display;   // The display that the pictures are made for; must outlive the player.
	const QuickTime::DisplayModel *cubicDisplay; // The display that the faces and the view of a cubic panorama are made for; 0: display.
	QuickTime::ResourcePack *resources;       // Cursors and bar art; 0: the ordinary arrow and no bar.
	QuickTime::IniValues ini;                 // The resolution and the cache size of the first generation.
	Common::Rect viewRect;                    // Where the picture lies in the picture of the movie.

	PlayerOptions() : version(QuickTime::kVersion1_1), source(nullptr), tiles(nullptr), host(nullptr), display(nullptr), cubicDisplay(nullptr), resources(nullptr) {}
};

/**
 * The player of a QuickTime VR movie.
 *
 * Angles are in the units of setAngularUnits(): degrees by default, and a value
 * that is read back is rounded down to 1/65536 of a degree. Calls answer 0 or a
 * value of Error. Points are in the coordinates of the picture of the movie.
 */
class Player {
public:
	virtual ~Player() {}

	/** @name The movie and its nodes */
	//@{
	virtual MovieFormat format() const = 0;
	virtual uint nodeCount() const = 0;

	/**
	 * The id of the node at a place of the table, counted from 0; 0 for none.
	 */
	virtual uint32 nodeIdAt(uint index) const = 0;

	/** The id of the node that the view is in. */
	virtual uint32 nodeId() const = 0;

	/**
	 * The type of a node: kNodePanorama or kNodeObject; 0 for an id that is not
	 * a node.
	 */
	virtual QuickTime::OSType nodeType(uint32 id) const = 0;

	/** The node that the view is in: its name and its hot spots. */
	virtual const NodeData *node() const = 0;

	/**
	 * Go to a node.
	 *
	 * @param id         A node id, or kNodeIdBack, kNodeIdDefault, kNodeIdCurrent.
	 * @param validMask  Which parts of @p view to use for the new view: 1 pan, 2 tilt,
	 *                   4 field of view, 8 centre. The rest is the default of the node.
	 * @param view       The view, in radians; may be 0 when validMask is 0.
	 * @return kErrNone, kErrNodeNotFound, kErrUserCanceled, kErrBadNodeData
	 */
	virtual int32 goToNode(uint32 id, uint32 validMask, const ViewState *view) = 0;
	//@}

	/** @name The view */
	//@{
	virtual void setAngularUnits(AngularUnits units) = 0;
	virtual AngularUnits angularUnits() const = 0;
	virtual int32 setPan(float pan) = 0;
	virtual int32 setTilt(float tilt) = 0;
	virtual int32 setFieldOfView(float fieldOfView) = 0;
	virtual int32 setViewCenter(float x, float y) = 0;
	virtual float pan() const = 0;
	virtual float tilt() const = 0;
	virtual float fieldOfView() const = 0;
	virtual void getViewCenter(float &x, float &y) const = 0;
	virtual int32 showDefaultView() = 0;

	/** The limits of the node of a ViewKind. */
	virtual int32 getLimits(ViewKind kind, float &minimum, float &maximum) const = 0;

	/** The constraints of the view now, which are inside the limits. */
	virtual int32 getConstraints(ViewKind kind, float &minimum, float &maximum) const = 0;
	virtual int32 setConstraints(ViewKind kind, float minimum, float maximum) = 0;

	/** Bring a value inside the constraints, wrapping a pan that wraps. */
	virtual int32 wrapAndConstrain(ViewKind kind, float value, float &result) const = 0;

	/** The ConstraintBits of the limits that the view is at. */
	virtual uint32 constraintStatus() const = 0;

	/**
	 * Move the view by one step of the keys in a direction.
	 *
	 * @param direction  A NudgeDirection or any other angle in degrees.
	 */
	virtual int32 nudge(int direction) = 0;

	virtual bool pointToAngles(const Common::Point &point, float &pan, float &tilt) const = 0;
	virtual bool anglesToPoint(float pan, float tilt, Common::Point &point) const = 0;
	//@}

	/** @name Hot spots */
	//@{
	virtual uint32 hotSpotAt(const Common::Point &point) = 0;
	virtual QuickTime::OSType hotSpotType(uint32 id) const = 0;
	virtual int32 visibleHotSpots(Common::Array<uint32> &ids) = 0;
	virtual int32 hotSpotRegion(uint32 id, QuickTime::Region &region) = 0;

	/**
	 * Enable or disable hot spots.
	 *
	 * @param kind    0 one id, 1 every hot spot of a type, 2 all of them.
	 * @param value   The id or the type, for kinds 0 and 1.
	 * @param enable  Whether they answer the pointer.
	 */
	virtual int32 enableHotSpot(uint32 kind, uint32 value, bool enable) = 0;

	/**
	 * Do what the hot spot does: go to the node of a link, hand an address to
	 * the host.
	 */
	virtual int32 triggerHotSpot(uint32 id) = 0;
	//@}

	/** @name Drawing */
	//@{
	/**
	 * Ask for the picture to be made again; the host gets viewChanged().
	 *
	 * @param mode  kImagingStatic or kImagingMotion.
	 */
	virtual int32 update(ImagingMode mode) = 0;
	virtual int32 setImagingProperty(ImagingMode mode, ImagingProperty property, int32 value) = 0;

	virtual bool needsDraw() const = 0;

	/**
	 * The pixel format that draw() makes the picture of the node in when it is not the one of
	 * the display (the faces of a cubic panorama); 0 when the target has the format of the display.
	 */
	virtual const Graphics::PixelFormat *viewFormat() const { return nullptr; }

	/**
	 * Draw the picture of the node. An object node draws nothing: its picture
	 * is a frame of the movie, which objectFrame() describes.
	 *
	 * The picture is made in the pixel format of the target. The original made every
	 * picture with 8 bits for each colour and let the display convert it, dithering it
	 * when it had fewer bits: a host that shows such a display draws into a surface of
	 * 32 bits and converts that, as the movie of the library does.
	 *
	 * @param target  The surface of the picture of the movie.
	 * @return false when nothing was drawn
	 */
	virtual bool draw(Graphics::ManagedSurface &target) = 0;

	/**
	 * The frame that an object node shows.
	 *
	 * @return false for a panorama
	 */
	virtual bool objectFrame(ObjectFrame &frame) const = 0;
	//@}

	/** @name The mouse and the keys */
	//@{
	/**
	 * Handle a mouse or key event. The mouse positions are in the coordinates of
	 * the picture of the movie.
	 *
	 * @return whether the player used the event
	 */
	virtual bool handleEvent(const Common::Event &event) = 0;

	/**
	 * Let the player act between two events: a drag, a held zoom key, the
	 * pointer over a hot spot.
	 */
	virtual void idle() = 0;

	/**
	 * Tell the host, as nodeEvent(), that the node was entered. A host that starts to run the scripts of the
	 * nodes after the player was made, and so did not hear of the first node, asks for it once.
	 */
	virtual void announceNode() {}

	/** Switch the keys on or off; they are off when the player is made. */
	virtual void setKeysEnabled(bool enabled) = 0;

	/** The cursor that is over the view now. */
	virtual CursorRef cursor() const = 0;

	/**
	 * The picture of a cursor that cursor() or the host was told about, as the
	 * original had it, read from the resource pack.
	 *
	 * @return the cursor, which the player keeps; 0 when the host shows its
	 *         ordinary arrow, or when there is no resource pack or the pack does
	 *         not have the cursor
	 */
	virtual const Graphics::Cursor *cursorImage(const CursorRef &cursor) { return nullptr; }

	/**
	 * The pointer is no longer over the view, or the bar, and no button is held: the cursor
	 * goes back to the host's, as cursorChanged() with the arrow says.
	 */
	virtual void pointerLeft() {}

	/**
	 * @param property  An InteractionProperty, with kInteractionRestoreDefault
	 * added to restore it.
	 */
	virtual int32 setInteractionProperty(uint32 property, double value) = 0;
	virtual int32 getInteractionProperty(uint32 property, double &value) const = 0;

	/**
	 * Tell the player whether its movie has the focus of the user. The cursor of
	 * some releases changes only while it has; a player is active when it is
	 * made.
	 */
	virtual void setActive(bool active) {}
	//@}

	/** @name The bar */
	//@{
	/**
	 * Where the bar is: the strip under the view, in the coordinates of the
	 * picture of the movie. It is as wide as the view, or 160 pixels for a movie
	 * with no picture. The events in that strip never reach the view.
	 *
	 * @return the strip, an empty rectangle when there are no resources to draw
	 *         the bar from
	 */
	virtual Common::Rect barRect() const { return Common::Rect(); }

	/** Whether the bar looks different from the last time that it was drawn. */
	virtual bool barNeedsDraw() const { return false; }

	/**
	 * Draw the bar.
	 *
	 * @param surface  The picture of the movie, which already holds the picture of
	 *                 the view.
	 * @param area     Where the bar goes in it; the width is the width of the bar.
	 */
	virtual void drawBar(Graphics::ManagedSurface &surface, const Common::Rect &area) {}

	/**
	 * The slider of the volume that pops up while the volume button of the bar is
	 * held down. The original shows it in a window of its own beside the movie; the
	 * controller of the movie draws it over the picture.
	 *
	 * @param popup  Receives the window of the original from the corner of the bar,
	 *               and what the thumb shows.
	 * @return whether the slider is up
	 */
	virtual bool barPopup(BarPopup &popup) const { return false; }

	/**
	 * Keep the slider of the volume inside a rectangle, from the corner of the bar; see
	 * Bar::setPopupBounds().
	 */
	virtual void setBarPopupBounds(const Common::Rect &bounds) {}

	/**
	 * Choose the buttons of the bar. The value is the one that the movie controller
	 * of the original takes for its flags: with the highest bit set it gives the
	 * extended flags. Among the flags of the controller 0x4 leaves out the volume
	 * button, 0x20 shows the help button and the bits 0x10000, 0x20000, 0x40000
	 * and 0x80000 leave out the buttons that go back, zoom, show the hot spots and
	 * move an object; with 0x100000 the buttons do not name themselves.
	 */
	virtual void setBarFlags(uint32 flags) {}

	/**
	 * Give the bar a size box in its right corner, or take it away.
	 *
	 * @param bounds  The rectangle that the box may be dragged to; an empty one
	 *                takes the box away.
	 */
	virtual void setSizeBox(const Common::Rect &bounds) {}
	//@}

	/** @name Transitions and the view by number */
	//@{
	/**
	 * Switch the swing of a panorama on or off. With the swing on, a view that
	 * update() brings about is reached by turning through the views in between,
	 * one step at every idle, instead of at once.
	 */
	virtual int32 enableTransition(bool enable) { return kErrUnimplemented; }

	/**
	 * @param property  A TransitionProperty.
	 * @param value     The speed, 1 to 10; or the direction, 0 or 180 for the way
	 *                  that the swing turns, and -1 for the shorter one.
	 */
	virtual int32 setTransitionProperty(uint32 property, int32 value) { return kErrUnimplemented; }

	/**
	 * Set a parameter of the view by its number (QuickTime 5.02 and later).
	 *
	 * The angles are in radians, as the call of the original takes them.
	 *
	 * @param parameter  A ViewParameter.
	 * @param x          The value; for the centre its first coordinate; for the
	 *                   hot spots, 0 hides them and anything else shows them.
	 * @param y          The second coordinate of the centre.
	 * @param flags      ViewParameterFlags.
	 */
	virtual int32 setViewParameter(uint32 parameter, float x, float y, uint32 flags) { return kErrUnimplemented; }

	/**
	 * Read a parameter of the view by its number.
	 *
	 * @param parameter  A ViewParameter.
	 * @param flags      What is asked for, as for setViewParameter().
	 * @param x          Receives the value.
	 * @param y          Receives the second coordinate of the centre.
	 * @param flagsOut   Receives what the answer is: 0, or kParameterUserPreference
	 *                   for a value that the user's choice stands for.
	 */
	virtual int32 getViewParameter(uint32 parameter, uint32 flags, float &x, float &y, uint32 &flagsOut) { return kErrUnimplemented; }
	//@}

	/**
	 * @name Object movies
	 *
	 * The animation, the rates and the view states of the object that the view is in. A node that
	 * is not an object answers kErrUnimplemented, and 0 where a number is the answer, as the
	 * original does.
	 */
	//@{
	/** How many view states the object has. */
	virtual uint16 viewStateCount() const { return 0; }

	/**
	 * @param kind  A ViewStateKind.
	 * @return kErrNone, kErrParam for a kind that does not exist, or kErrUnimplemented for a node that is
	 *         not an object
	 */
	virtual int32 getViewState(uint32 kind, uint16 &state) const { return kErrUnimplemented; }

	/**
	 * @return kErrNone, kErrViewState when the state was outside the states of the object and was brought
	 *         inside, or kErrParam for a kind that does not exist
	 */
	virtual int32 setViewState(uint32 kind, uint16 state) { return kErrUnimplemented; }

	/** Start or stop the animation of the frames of a view, or of the views themselves. */
	virtual int32 enableFrameAnimation(bool enable) { return kErrUnimplemented; }
	virtual int32 enableViewAnimation(bool enable) { return kErrUnimplemented; }

	/**
	 * Whether the frames of the view animate. The original answers nothing for the views: its call
	 * that asks whether they animate leaves the answer as it was, so viewAnimation() is always false.
	 */
	virtual bool frameAnimation() const { return false; }
	virtual bool viewAnimation() const { return false; }

	/**
	 * @param setting  An ObjectAnimationSetting.
	 * @return kErrNone, or kErrSetting for a setting that does not exist
	 */
	virtual int32 getAnimationSetting(int setting, bool &enabled) const { return kErrUnimplemented; }
	virtual int32 setAnimationSetting(int setting, bool enabled) { return kErrUnimplemented; }

	/** The rates of the frames and of the views, in a second. */
	virtual float frameRate() const { return 0.0f; }
	virtual float viewRate() const { return 0.0f; }

	/** @return kErrNone, or kErrOutOfRange when the rate was beyond a hundred and was brought in */
	virtual int32 setFrameRate(float rate) { return kErrUnimplemented; }
	virtual int32 setViewRate(float rate) { return kErrUnimplemented; }

	/** Where the movie is inside the frames of the current view, counted from the first one. */
	virtual QuickTime::TimeValue viewCurrentTime() { return 0; }

	/** @return kErrNone, or kErrOutOfRange when the time was outside the view and was brought in */
	virtual int32 setViewCurrentTime(QuickTime::TimeValue time) { return kErrUnimplemented; }

	/** The duration of the frames of one view. */
	virtual QuickTime::TimeValue currentViewDuration() const { return 0; }
	//@}
};

enum PlayerKind {
	kPlayerNone,              // The movie has none: it is an ordinary movie.
	kPlayerVr2,               // The library of the second file format (3.0 and later).
	kPlayerLegacyPanorama,    // The player of panoramas of the first format (2.12).
	kPlayerLegacyObject,      // The player of objects of the first format (2.12).
	kPlayerNavigation         // The navigation controller of the movies that carry a navigation atom (2.01, 2.12).
};

/**
 * Choose the player that a release gives a movie.
 *
 * The releases before 3.0 choose by the 'ctyp' atom of the movie, as the
 * original did: 'STpn' and 'stna' need the player of that name, and a movie that
 * has no 'ctyp' but has a 'NAVG' atom goes to the navigation controller; a name
 * that the release does not have gives no player and the standard controller
 * plays the movie. From 3.0 on the movie is a VR movie when detectFormat()
 * says so, whichever format it has.
 *
 * @param info    The parsed movie.
 */
PlayerKind choosePlayerKind(QuickTime::Version version, const QuickTime::MovieInfo &info);

/**
 * Make the player of a movie.
 *
 * @param options  What the host decided; the release, the source, the decoder and
 *                 the host are needed.
 * @return the player, 0 when the movie needs none or cannot be played
 */
Player *createPlayer(const PlayerOptions &options);

/**
 * Make the player of the library of the second file format: the world, the view
 * of the current node and the controller of the release.
 *
 * @return the player, 0 when the movie cannot be played
 */
Player *createVr2Player(const PlayerOptions &options);

} // End of namespace QuickTimeVr

#endif
