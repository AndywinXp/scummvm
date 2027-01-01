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

#ifndef VIDEO_QUICKTIME_VR_PLAYER_VR2_H
#define VIDEO_QUICKTIME_VR_PLAYER_VR2_H

#include "common/ptr.h"

#include "video/quicktime/vr/bar.h"
#include "video/quicktime/vr/cursors.h"
#include "video/quicktime/vr/hotspots.h"
#include "video/quicktime/vr/input.h"
#include "video/quicktime/vr/nodes.h"
#include "video/quicktime/vr/overlay.h"
#include "video/quicktime/vr/player.h"

namespace QuickTimeVr {

/**
 * The player of the movies of the second file format, and of the first one
 * through the world that the loader builds for it: the library of QuickTime 3.0
 * and later. It holds the world, the view of the node that the user is in, and
 * the interaction of that kind of node, and it answers every call of Player.
 */
class Vr2Player : public Player {
public:
	/**
	 * @param options  What the host decided; the values are copied.
	 * @param nodes    The nodes of the movie; the player takes them.
	 * @param views    The maker of the views; the player takes it.
	 */
	Vr2Player(const PlayerOptions &options, NodeSource *nodes, ViewFactory *views);
	~Vr2Player() override;

	/**
	 * Enter the node that the movie starts in.
	 *
	 * @return kErrNone, or why the node could not be entered
	 */
	int32 start();

	MovieFormat format() const override;
	uint nodeCount() const override;
	uint32 nodeIdAt(uint index) const override;
	uint32 nodeId() const override { return _nodeId; }
	QuickTime::OSType nodeType(uint32 id) const override;
	const NodeData *node() const override { return _view ? &_node : nullptr; }
	int32 goToNode(uint32 id, uint32 validMask, const ViewState *view) override;

	void setAngularUnits(AngularUnits units) override { _units = units; }
	AngularUnits angularUnits() const override { return _units; }
	int32 setPan(float pan) override;
	int32 setTilt(float tilt) override;
	int32 setFieldOfView(float fieldOfView) override;
	int32 setViewCenter(float x, float y) override;
	float pan() const override;
	float tilt() const override;
	float fieldOfView() const override;
	void getViewCenter(float &x, float &y) const override;
	int32 showDefaultView() override;
	int32 getLimits(ViewKind kind, float &minimum, float &maximum) const override;
	int32 getConstraints(ViewKind kind, float &minimum, float &maximum) const override;
	int32 setConstraints(ViewKind kind, float minimum, float maximum) override;
	int32 wrapAndConstrain(ViewKind kind, float value, float &result) const override;
	uint32 constraintStatus() const override;
	int32 nudge(int direction) override;
	bool pointToAngles(const Common::Point &point, float &pan, float &tilt) const override;
	bool anglesToPoint(float pan, float tilt, Common::Point &point) const override;

	uint32 hotSpotAt(const Common::Point &point) override;
	QuickTime::OSType hotSpotType(uint32 id) const override;
	int32 visibleHotSpots(Common::Array<uint32> &ids) override;
	int32 hotSpotRegion(uint32 id, QuickTime::Region &region) override;
	int32 enableHotSpot(uint32 kind, uint32 value, bool enable) override;
	int32 triggerHotSpot(uint32 id) override;

	int32 update(ImagingMode mode) override;
	int32 setImagingProperty(ImagingMode mode, ImagingProperty property, int32 value) override;
	bool needsDraw() const override;
	const Graphics::PixelFormat *viewFormat() const override;
	bool draw(Graphics::ManagedSurface &target) override;
	bool objectFrame(ObjectFrame &frame) const override;

	bool handleEvent(const Common::Event &event) override;
	void idle() override;
	void announceNode() override;
	void setKeysEnabled(bool enabled) override { _keysEnabled = enabled; }
	CursorRef cursor() const override { return _cursor; }
	const Graphics::Cursor *cursorImage(const CursorRef &cursor) override;
	void pointerLeft() override;
	int32 setInteractionProperty(uint32 property, double value) override;
	int32 getInteractionProperty(uint32 property, double &value) const override;

	int32 enableTransition(bool enable) override;
	int32 setTransitionProperty(uint32 property, int32 value) override;
	int32 setViewParameter(uint32 parameter, float x, float y, uint32 flags) override;
	int32 getViewParameter(uint32 parameter, uint32 flags, float &x, float &y, uint32 &flagsOut) override;
	void setActive(bool active) override { _active = active; }

	uint16 viewStateCount() const override;
	int32 getViewState(uint32 kind, uint16 &state) const override;
	int32 setViewState(uint32 kind, uint16 state) override;
	int32 enableFrameAnimation(bool enable) override;
	int32 enableViewAnimation(bool enable) override;
	bool frameAnimation() const override;
	int32 getAnimationSetting(int setting, bool &enabled) const override;
	int32 setAnimationSetting(int setting, bool enabled) override;
	float frameRate() const override;
	float viewRate() const override;
	int32 setFrameRate(float rate) override;
	int32 setViewRate(float rate) override;
	QuickTime::TimeValue viewCurrentTime() override;
	int32 setViewCurrentTime(QuickTime::TimeValue time) override;
	QuickTime::TimeValue currentViewDuration() const override;

	Common::Rect barRect() const override;
	bool barNeedsDraw() const override;
	void drawBar(Graphics::ManagedSurface &surface, const Common::Rect &area) override;
	bool barPopup(BarPopup &popup) const override;
	void setBarPopupBounds(const Common::Rect &bounds) override;
	void setBarFlags(uint32 flags) override;
	void setSizeBox(const Common::Rect &bounds) override;

private:
	class Services;
	friend class Services;

	/**
	 * The views of the three motions of a swing: pan, tilt and field of view.
	 */
	struct Swing {
		bool done;
		int stepIndex;
		int stepCount;
		float start[3];
		float target[3];
		float delta[3];
		float current[3];
		float stepSize[3];

		Swing();
	};

	struct ImagingValues {
		uint32 quality;
		uint32 directDraw;
		uint32 correction;

		ImagingValues() : quality(0), directDraw(3), correction(2) {}
	};

	int32 enterNode(uint32 id, uint32 validMask, const ViewState *view, bool announceLeaving);
	void readEventSettings();
	void runNodeEvent(QuickTime::OSType type, uint32 hotSpotId);
	void sendIdleEvent();
	bool hotSpotPressed(uint32 id);
	int32 applyView(uint32 validMask, const ViewState &view);
	void setPart(int part, float radians);
	ViewState reportedView() const;
	void setUpWaitingView();
	void activate();
	void applyImagingOfWorld();
	void pushImaging(ImagingMode mode);
	void invalidate();
	void drawAgain(ImagingMode mode);

	bool isPanorama() const { return _view && _view->type() == kNodePanorama; }
	bool isObject() const { return _view && _view->type() == kNodeObject; }
	bool worldHas(QuickTime::OSType type) const;

	float toRadians(float value) const;
	float toUnits(float radians) const;
	bool convertsKind(ViewKind kind) const;

	uint32 keyFlags() const;
	bool translateKeyHeld() const;
	bool pointerInView() const { return _viewRect.contains(_mouse); }
	Common::Point inView(const Common::Point &point) const;

	bool mouseDown(const Common::Point &point);
	void mouseStillDown();
	bool mouseUp(const Common::Point &point);
	void mouseEnter();
	void mouseWithin();
	void mouseLeave();
	void pollMouse();
	bool keyDown(const Common::KeyState &key);
	void updateMovieStatus();
	void setStatusText(const Common::String &text);
	bool nudgeFromKey(int degrees);
	bool objectKey(const Common::KeyState &key);
	bool volumeKey(const Common::KeyState &key);
	ObjectView *objectViewOfNode() const;

	bool barContains(const Common::Point &point) const;
	Common::Point barPoint(const Common::Point &point) const;
	void enterBar();
	void leaveBar();
	void leaveContent();
	void clearStatus();
	void setOverlay(bool shown, bool always);
	void drawOverlay(Graphics::ManagedSurface &target);
	bool canZoomNode() const;
	bool canTranslateNode() const;
	bool hasHotSpotImage() const;
	uint32 objectHotSpotAt(const Common::Point &point);
	int32 objectVisibleHotSpots(Common::Array<uint32> &ids);
	bool objectHotSpotRegion(uint32 id, QuickTime::Region &region);

	void showCursor(const CursorRef &cursor, bool requireInView);
	int32 activateHotSpot(const HotSpot &hotSpot);

	void startSwing();
	void stepSwing();

	int32 setPanoramaProperty(uint32 property, double value);
	int32 setObjectProperty(uint32 property, double value);
	int32 getPanoramaProperty(uint32 property, double &value) const;
	int32 getObjectProperty(uint32 property, double &value) const;
	int32 setMouseMotionScale(float scale);
	void setImagingSlot(int slot, uint32 property, int32 value);
	int32 getViewValue(uint32 parameter, float &x, float &y) const;
	int32 setViewValue(uint32 parameter, float x, float y);

	const PlayerOptions _options;
	QuickTime::Version _version;
	Common::ScopedPtr<NodeSource> _nodes;
	Common::ScopedPtr<ViewFactory> _views;
	PlayerHost *_host;
	Common::Rect _viewRect;
	Common::Rect _objectBox; // Where the image track of an object lies, in the coordinates of the view.
	Common::ScopedPtr<Services> _services;

	uint32 _nodeId;
	NodeData _node;
	Common::ScopedPtr<NodeView> _view;
	ViewHistory _history;
	HotSpotTracker _hotSpots;
	AngularUnits _units;

	bool _keysEnabled;
	bool _active;
	bool _cursorSettingEnabled;
	bool _mouseOverTracking;
	CursorRef _cursor;

	ImagingValues _imaging[3];
	ImagingValues _imagingDefaults[3];
	ImagingMode _drawMode;
	bool _redraw;
	ViewState _drawn;

	// A panorama that was entered is set up when it is drawn first. Until then the angles that are
	// set go to the values that it will start with, and a part that was set that way is never taken
	// from a node again.
	bool _waiting;
	bool _beforeKnown;
	float _pending[3];
	uint32 _pendingParts;
	ViewState _before;
	uint32 _beforeStatus;

	PanoramaTuning _panoramaTuning;
	PanoramaTuning _panoramaDefaults;
	ObjectTuning _objectTuning;
	ObjectTuning _objectDefaults;
	PanoramaPointer _panoramaPointer;
	Common::ScopedPtr<ObjectPointer> _objectPointer;

	Common::Point _mouse;
	bool _mouseKnown;
	bool _mouseWasOver;
	bool _overContent;
	bool _pressed;
	bool _pressInView;
	uint32 _requestedKeyFlags;
	bool _overlayVisible;
	bool _overlayAlways;
	bool _barPressed;
	bool _overBar;
	Common::ScopedPtr<Bar> _bar;
	Common::ScopedPtr<CursorSet> _cursorSet;
	HotSpotPicture _hotSpotPicture;

	// The scripts of the nodes (4.1.2 and later): whether the movie has them, the period of the idle event
	// in ticks (-1 for none) and when it was sent last, and the hot spot whose click waits for its end.
	bool _nodeEvents;
	int32 _idlePeriod;
	int32 _idleLast;
	uint32 _clickedHotSpot;

	// What the bar says of a movie that cannot be shown: the status that a node left, the one that the bar
	// shows, and whether that text keeps the hot spots from replacing it; the texts are the messages.
	int32 _movieStatus;
	int32 _shownStatus;
	bool _statusLocked;
	Common::Array<Common::String> _statusTexts;

	bool _transitionEnabled;
	float _transitionStep;
	int32 _transitionDirection;
	Swing _swing;
};

} // End of namespace QuickTimeVr

#endif
