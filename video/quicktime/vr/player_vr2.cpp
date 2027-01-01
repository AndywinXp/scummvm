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

#include "common/endian.h"

#include "video/quicktime/vr/numerics.h"
#include "video/quicktime/vr/player_vr2.h"

namespace QuickTimeVr {

// The default view of a node is shown with all four parts of the view of a link or of a node that
// is returned to.
static const uint32 kAllViewParts = 1 | 2 | 4 | 8;

class Vr2Player::Services : public ControlHost, public HotSpotHost, public BarHost {
public:
	explicit Services(Vr2Player &player) : _player(player) {}

	NodeView &view() override { return *_player._view; }
	QuickTime::Version version() const override { return _player._version; }
	uint32 ticks() const override { return _player._host->ticks(); }
	uint64 microseconds() const override { return _player._host->microseconds(); }
	uint32 keyFlags() const override { return _player.keyFlags(); }
	bool translateKeyHeld() const override { return _player.translateKeyHeld(); }
	Common::Rect viewRect() const override { return _player._viewRect; }
	const NodeData &node() const override { return _player._node; }

	float horizontalFieldOfView() override {
		return _player._views->horizontalFieldOfView(*_player._view);
	}

	void updateView(ImagingMode mode) override { _player.drawAgain(mode); }
	void setDrawMode(ImagingMode mode) override { _player._drawMode = mode; }
	uint32 hotSpotAt(const Common::Point &point) override { return _player.hotSpotAt(point); }
	bool hotSpotOver(uint32 id) override { return _player._hotSpots.pointerOver(id); }
	bool hotSpotPressed(uint32 id) override { return _player.hotSpotPressed(id); }
	bool hotSpotReleased(uint32 id) override { return _player._hotSpots.pointerReleased(id); }
	void showCursor(const CursorRef &cursor) override { _player.showCursor(cursor, true); }

	void objectCell(float pan, float tilt, int &row, int &column) override {
		_player._views->objectCell(*_player._view, pan, tilt, row, column);
	}

	void objectAngles(int row, int column, float &pan, float &tilt) override {
		_player._views->objectAngles(*_player._view, row, column, pan, tilt);
	}

	void setObjectViewState(uint16 state) override { _player._views->setObjectViewState(*_player._view, state); }
	void stopViewAnimation() override {}

	const HotSpot *findHotSpot(uint32 id) const override {
		for (uint i = 0; i < _player._node.hotSpots.size(); i++) {
			if (_player._node.hotSpots[i].id == id)
				return &_player._node.hotSpots[i];
		}

		return nullptr;
	}

	void tellMouseOver(uint32 id, HotSpotEvent event) override { _player._host->mouseOverHotSpot(id, event); }
	void tellNodeEvent(QuickTime::OSType type, uint32 id) override { _player.runNodeEvent(type, id); }
	int32 activate(const HotSpot &hotSpot) override { return _player.activateHotSpot(hotSpot); }

	// The name of a hot spot is the text of the bar, which tells the host; without a bar the host
	// is told directly
	void showStatus(const Common::String &text) override {
		if (_player._statusLocked)
			return;

		if (_player._bar)
			_player._bar->setStatusText(text, false);
		else
			_player._host->statusText(text);
	}

	int modifiers() const override { return _player._host->modifiers(); }
	bool keysEnabled() const override { return _player._keysEnabled; }
	bool hasSound() const override { return _player._host->hasSound(); }
	int volume() const override { return _player._host->volume(); }
	void setVolume(int volume) override { _player._host->setVolume(volume); }
	bool canGoBack() const override { return !_player._history.empty(); }
	void goBack() override { _player.goToNode(kNodeIdBack, 0, nullptr); }
	bool canZoom() const override { return _player.canZoomNode(); }

	void holdZoom(BarZoom zoom) override {
		_player._requestedKeyFlags = zoom == kBarZoomingIn ? kKeyZoomIn : (zoom == kBarZoomingOut ? kKeyZoomOut : 0);
	}

	bool hotSpotsAvailable() const override { return _player.hasHotSpotImage(); }
	bool hotSpotsShown() const override { return _player._overlayVisible; }
	void showHotSpots(bool shown, bool always) override { _player.setOverlay(shown, always); }
	bool canTranslate() const override { return _player.canTranslateNode(); }
	bool translating() const override { return _player._objectTuning.translateOnMouseDown; }
	void setTranslating(bool translating) override { _player.setInteractionProperty(kInteractionTranslateOnMouseDown, translating ? 1.0 : 0.0); }
	void helpPressed() override { _player._host->helpPressed(); }
	void sizeBoxDragged(const Common::Point &distance, int modifiers) override { _player._host->sizeBoxDragged(distance, modifiers); }
	void statusChanged(const Common::String &text) override { _player._host->statusText(text); }
	void showArrow() override { _player.showCursor(arrowCursor(), false); }

private:
	Vr2Player &_player;
};

Vr2Player::Swing::Swing() : done(true), stepIndex(0), stepCount(0) {
	for (int i = 0; i < 3; i++)
		start[i] = target[i] = delta[i] = current[i] = stepSize[i] = 0.0f;
}

Vr2Player::Vr2Player(const PlayerOptions &options, NodeSource *nodes, ViewFactory *views)
	: _options(options), _version(options.version), _nodes(nodes), _views(views), _host(options.host), _viewRect(options.viewRect),
	  _services(new Services(*this)), _nodeId(0), _hotSpots(*_services), _units(kUnitsDegrees), _keysEnabled(false), _active(true),
	  _cursorSettingEnabled(true), _mouseOverTracking(true), _drawMode(kImagingStatic), _redraw(false), _waiting(false), _beforeKnown(false),
	  _pendingParts(0), _beforeStatus(0), _panoramaPointer(*_services, _panoramaTuning),
	  _objectPointer(new ObjectPointer(*_services, _objectTuning)), _mouseKnown(false),
	  _mouseWasOver(false), _overContent(false), _pressed(false), _pressInView(false), _requestedKeyFlags(0), _overlayVisible(false), _overlayAlways(true),
	  _barPressed(false), _overBar(false), _nodeEvents(false), _idlePeriod(-1), _idleLast(0), _clickedHotSpot(0), _movieStatus(0), _shownStatus(0), _statusLocked(false), _transitionEnabled(false), _transitionStep(0.034906585f), _transitionDirection(-1) {
	for (int i = 0; i < 3; i++)
		_pending[i] = 0.0f;

	// The bar is made from the resource pack; without one the player has no bar and shows the
	// ordinary arrow
	if (options.resources) {
		loadStatusTexts(*options.resources, _version, _statusTexts);

		Common::ScopedPtr<Bar> bar(new Bar(_version, *_services, *options.resources));

		if (bar->valid()) {
			bar->setWidth(_viewRect.width() > 0 ? _viewRect.width() : kBarDefaultWidth);
			_bar.reset(bar.release());
		}

		_cursorSet.reset(new CursorSet(options.resources, _version, nullptr));
		_cursorSet->setCursorSource(_nodes.get());
	}

	// What a user starts with: a picture at rest is drawn at 768 and one that is being moved at
	// 256.
	_imaging[kImagingStatic].quality = 768;
	_imaging[kImagingMotion].quality = 256;
	_imagingDefaults[kImagingStatic] = _imaging[kImagingStatic];
	_imagingDefaults[kImagingMotion] = _imaging[kImagingMotion];

	_panoramaDefaults = _panoramaTuning;
	_objectDefaults = _objectTuning;

	readEventSettings();
}

Vr2Player::~Vr2Player() {
}

// The media of the world track says whether the nodes have scripts (property 105, a byte) and how many
// ticks lie between two idle events (property 107, a number of 32 bits; none without it).
void Vr2Player::readEventSettings() {
	if (_version < QuickTime::kVersion4_12 || !_options.source)
		return;

	const QuickTime::TrackInfo *track = _options.source->findTrack(MKTAG('q', 't', 'v', 'r'));
	if (!track || track->media.propertyAtoms.empty())
		return;

	QuickTime::AtomContainer properties;
	if (!properties.load(track->media.propertyAtoms.data(), track->media.propertyAtoms.size()))
		return;

	byte raw[4];
	QuickTime::AtomContainer::Atom atom = properties.findChild(0, 105, 1);
	if (atom && properties.copyData(atom, raw, 1) == 1)
		_nodeEvents = raw[0] != 0;

	atom = properties.findChild(0, 107, 1);
	if (atom && properties.copyData(atom, raw, 4) == 4)
		_idlePeriod = (int32)READ_BE_UINT32(raw);
}

void Vr2Player::runNodeEvent(QuickTime::OSType type, uint32 hotSpotId) {
	if (_version >= QuickTime::kVersion4_12 && _nodeEvents)
		_host->nodeEvent(type, hotSpotId);
}

void Vr2Player::announceNode() {
	if (_view)
		runNodeEvent(MKTAG('f', 'r', 'a', 'm'), 0);
}

bool Vr2Player::hotSpotPressed(uint32 id) {
	const bool enabled = _hotSpots.pointerPressed(id);

	// 4.1.2 tells the click of every hot spot that is pressed and keeps it for the end of the press; 5.02
	// only the click of one that answers
	if (_version >= QuickTime::kVersion4_12 && (_version < QuickTime::kVersion5_02 || enabled)) {
		runNodeEvent(MKTAG('c', 'l', 'i', 'k'), id);
		_clickedHotSpot = id;
	}

	return enabled;
}

void Vr2Player::sendIdleEvent() {
	const uint32 now = _host->ticks();

	if (_version >= QuickTime::kVersion4_12 && _idlePeriod != -1 && (uint32)_idlePeriod + (uint32)_idleLast < now) {
		runNodeEvent(MKTAG('i', 'd', 'l', 'e'), 0);
		_idleLast = (int32)now;
	}
}

MovieFormat Vr2Player::format() const {
	return _nodes->format();
}

uint Vr2Player::nodeCount() const {
	return _nodes->nodeCount();
}

uint32 Vr2Player::nodeIdAt(uint index) const {
	return index < _nodes->nodeCount() ? _nodes->nodeAt(index).id : 0;
}

QuickTime::OSType Vr2Player::nodeType(uint32 id) const {
	const NodeEntry *entry = _nodes->findNode(id == kNodeIdCurrent ? _nodeId : id);
	return entry ? entry->type : 0;
}

bool Vr2Player::worldHas(QuickTime::OSType type) const {
	for (uint i = 0; i < _nodes->nodeCount(); i++) {
		if (_nodes->nodeAt(i).type == type)
			return true;
	}

	return false;
}

int32 Vr2Player::start() {
	return enterNode(kNodeIdDefault, 0, nullptr, false);
}

int32 Vr2Player::goToNode(uint32 id, uint32 validMask, const ViewState *view) {
	return enterNode(id, validMask, view, true);
}

int32 Vr2Player::enterNode(uint32 id, uint32 validMask, const ViewState *view, bool announceLeaving) {
	const bool goingBack = id == kNodeIdBack;
	const bool askAfterLookup = _version >= QuickTime::kVersion4_12;
	ViewSnapshot destination;
	bool popped = false;

	if (goingBack) {
		if (_history.empty())
			return kErrNone;

		_history.pop(destination);
		popped = true;
		id = destination.nodeId;
	}

	// The first releases ask the host before they look for the node, and a refusal is -1; the later
	// ones after, and it is a cancel.
	if (announceLeaving && !askAfterLookup && !_host->leavingNode(_nodeId, id)) {
		if (popped)
			_history.push(destination.nodeId, destination.view);

		return -1;
	}

	if (id == kNodeIdDefault)
		id = _nodes->defaultNodeId();
	else if (id == kNodeIdCurrent)
		id = _nodeId != 0 ? _nodeId : _nodes->defaultNodeId();

	if (!_nodes->findNode(id))
		return kErrNodeNotFound;

	if (announceLeaving && askAfterLookup && !_host->leavingNode(_nodeId, id)) {
		if (popped)
			_history.push(destination.nodeId, destination.view);

		return kErrUserCanceled;
	}

	NodeData data;
	int32 error = _nodes->loadNode(id, data);
	if (error != kErrNone) {
		// A node of a type that is neither a panorama nor an object leaves the bar saying so.
		if (error == kErrInvalidNodeType)
			_movieStatus = kErrInvalidNodeType;

		return error;
	}

	NodeView *fresh = _views->createView(data);
	if (!fresh)
		return kErrBadNodeData;

	const uint32 previousNode = _nodeId;

	// The angles that the host reads while a node is entered are the ones that the view shows, or
	// the ones that it will show; what a panorama that is left shows is also what the next one
	// continues from when it keeps a part.
	const ViewState previousView = reportedView();
	if (_view && isPanorama() && !_waiting) {
		_pending[0] = previousView.pan;
		_pending[1] = previousView.tilt;
		_pending[2] = previousView.fieldOfView;
		_before = previousView;
		_beforeStatus = _view->constraintStatus();
		_beforeKnown = true;
	}

	_view.reset(fresh);
	_node = data;
	_nodeId = id;
	_view->setViewSize(_viewRect.width(), _viewRect.height());

	// The image track of an object lies where the movie puts it, which is not always the whole view
	if (_view->type() == kNodeObject) {
		_objectBox = _host->objectImageBox(_node.object.imageTrackId, _viewRect);
		_views->setObjectBox(*_view, _objectBox);
	}

	// The first load of an object is finished once the movie is active, and the default view is applied then, so that the angles it
	// reports are those of the frame that the movie is at. A node that is entered later is loaded at once, and only the first release
	// applies the default view for it.
	if (_view->type() == kNodeObject && (previousNode == 0 || _version < QuickTime::kVersion4_12))
		_view->resetToDefaults();

	setUpWaitingView();

	_drawn = _view->viewState();

	// The imaging settings of the node count from its start, and the new view is given all of them.
	applyImagingOfWorld();
	pushImaging(kImagingStatic);
	pushImaging(kImagingMotion);

	_drawMode = kImagingStatic;
	_swing.done = true;
	if (_view->type() == kNodeObject) {
		// An object that is entered starts from the defaults of its settings, with the turn across
		// the picture that its node names.
		_objectDefaults.mouseMotionScale = (float)((double)degreesToRadians(_node.object.mouseMotionScale, _version >= QuickTime::kVersion5_02));
		_objectTuning = _objectDefaults;
	}

	_objectPointer->refresh();

	if (goingBack) {
		applyView(kAllViewParts, destination.view);
	} else {
		_history.push(previousNode, previousView);

		if (validMask != 0 && view)
			applyView(validMask, *view);
	}

	_hotSpots.enables().reset();
	_overContent = false;
	runNodeEvent(MKTAG('f', 'r', 'a', 'm'), 0);
	_host->enteringNode(id);
	clearStatus();
	_movieStatus = 0;
	invalidate();
	return kErrNone;
}

// A panorama that is entered starts from the values of its node for the parts that were never set
// while a node was waiting.
void Vr2Player::setUpWaitingView() {
	_waiting = isPanorama();

	if (!_waiting)
		return;

	const ViewState fresh = _view->viewState();

	// What the node starts with is what its sample gives as the default view, not what the view made of it inside its limits:
	// the limits are those of the field of view that the node has when it is set up
	if ((_pendingParts & 1) == 0)
		_pending[0] = _node.panorama.defaultPan;

	if ((_pendingParts & 2) == 0)
		_pending[1] = _node.panorama.defaultTilt;

	if ((_pendingParts & 4) == 0)
		_pending[2] = _node.panorama.defaultFieldOfView;

	if (!_beforeKnown)
		_before = fresh;
}

// The first draw of a panorama gives its view the values that were kept for it, in the order field
// of view, tilt, pan.
void Vr2Player::activate() {
	if (!_waiting)
		return;

	_waiting = false;
	_view->setFieldOfView(_pending[2]);
	_view->setTilt(_pending[1]);
	_view->setPan(_pending[0]);
	invalidate();
}

// What the host reads: the view, or while a panorama waits what the release answers for it.
ViewState Vr2Player::reportedView() const {
	ViewState state = _view ? _view->viewState() : ViewState();

	if (_waiting) {
		const ViewState &source = _version == QuickTime::kVersion3_0 && _beforeKnown ? _before : state;

		if (_version == QuickTime::kVersion3_0 && _beforeKnown) {
			state.pan = source.pan;
			state.tilt = source.tilt;
			state.fieldOfView = source.fieldOfView;
		} else {
			state.pan = _pending[0];
			state.tilt = _pending[1];
			state.fieldOfView = _pending[2];
		}
	}

	return state;
}

// Part 0 is the pan, 1 the tilt and 2 the field of view, in radians.
void Vr2Player::setPart(int part, float radians) {
	if (_waiting) {
		_pending[part] = radians;
		_pendingParts |= 1u << part;
		return;
	}

	if (part == 0)
		_view->setPan(radians);
	else if (part == 1)
		_view->setTilt(radians);
	else
		_view->setFieldOfView(radians);
}

int32 Vr2Player::applyView(uint32 validMask, const ViewState &view) {
	if ((validMask & 4) != 0)
		setPart(2, view.fieldOfView);

	if ((validMask & 1) != 0)
		setPart(0, view.pan);

	if ((validMask & 2) != 0)
		setPart(1, view.tilt);

	if ((validMask & 8) != 0)
		_view->setViewCenter(view.centerX, view.centerY);

	return kErrNone;
}

void Vr2Player::applyImagingOfWorld() {
	for (int mode = kImagingStatic; mode <= kImagingMotion; mode++) {
		const ImagingSettings &settings = _nodes->imaging((ImagingMode)mode);

		if (!settings.present)
			continue;

		if ((settings.validFlags & 1) != 0)
			_imaging[mode].correction = (uint16)settings.correction;

		if ((settings.validFlags & 2) != 0)
			_imaging[mode].quality = settings.quality;

		if ((settings.validFlags & 4) != 0)
			_imaging[mode].directDraw = settings.directDraw == 0 ? 1 : 3;
	}
}

void Vr2Player::pushImaging(ImagingMode mode) {
	_view->setImaging(mode, kPropertyCorrection, _imaging[mode].correction);
	_view->setImaging(mode, kPropertyQuality, _imaging[mode].quality);
	_view->setImaging(mode, kPropertyDirectDraw, _imaging[mode].directDraw);
}

void Vr2Player::invalidate() {
	_redraw = true;
	_host->viewChanged();
}

void Vr2Player::drawAgain(ImagingMode mode) {
	_drawMode = mode;
	invalidate();
}

float Vr2Player::toRadians(float value) const {
	return _units == kUnitsDegrees ? degreesToRadians(value, _version >= QuickTime::kVersion5_02) : value;
}

float Vr2Player::toUnits(float radians) const {
	return _units == kUnitsDegrees ? radiansToDegrees(radians, _version >= QuickTime::kVersion5_02) : radians;
}

bool Vr2Player::convertsKind(ViewKind kind) const {
	return kind == kViewPan || kind == kViewTilt || kind == kViewFieldOfView;
}

int32 Vr2Player::setPan(float pan) {
	if (!_view)
		return kErrParam;

	if (_waiting) {
		setPart(0, toRadians(pan));
		return kErrNone;
	}

	const int32 error = _view->setPan(toRadians(pan));
	if (error == kErrNone || error == kErrConstrained)
		invalidate();

	return error;
}

int32 Vr2Player::setTilt(float tilt) {
	if (!_view)
		return kErrParam;

	if (_waiting) {
		setPart(1, toRadians(tilt));
		return kErrNone;
	}

	const int32 error = _view->setTilt(toRadians(tilt));
	if (error == kErrNone || error == kErrConstrained)
		invalidate();

	return error;
}

int32 Vr2Player::setFieldOfView(float fieldOfView) {
	if (!_view)
		return kErrParam;

	if (_waiting) {
		setPart(2, toRadians(fieldOfView));
		return kErrNone;
	}

	const int32 error = _view->setFieldOfView(toRadians(fieldOfView));
	if (error == kErrNone || error == kErrConstrained)
		invalidate();

	return error;
}

int32 Vr2Player::setViewCenter(float x, float y) {
	if (!_view)
		return kErrParam;

	const int32 error = _view->setViewCenter(x, y);
	if (error == kErrNone || error == kErrConstrained)
		invalidate();

	return error;
}

float Vr2Player::pan() const {
	return _view ? toUnits(reportedView().pan) : 0.0f;
}

float Vr2Player::tilt() const {
	return _view ? toUnits(reportedView().tilt) : 0.0f;
}

float Vr2Player::fieldOfView() const {
	return _view ? toUnits(reportedView().fieldOfView) : 0.0f;
}

void Vr2Player::getViewCenter(float &x, float &y) const {
	const ViewState state = _view ? _view->viewState() : ViewState();
	x = state.centerX;
	y = state.centerY;
}

int32 Vr2Player::showDefaultView() {
	if (!_view)
		return kErrParam;

	_view->resetToDefaults();
	invalidate();
	return isObject() ? (_version == QuickTime::kVersion3_0 ? -50 : 0) : kErrNone;
}

int32 Vr2Player::getLimits(ViewKind kind, float &minimum, float &maximum) const {
	if (!_view)
		return kErrParam;

	if (!convertsKind(kind))
		return _version >= QuickTime::kVersion4_12 ? -30542 : -50;

	const int32 error = _view->getLimits(kind, minimum, maximum);
	if (error == kErrNone) {
		minimum = toUnits(minimum);
		maximum = toUnits(maximum);
	}

	return error;
}

int32 Vr2Player::getConstraints(ViewKind kind, float &minimum, float &maximum) const {
	if (!_view)
		return kErrParam;

	if (!convertsKind(kind))
		return _version >= QuickTime::kVersion4_12 ? -30542 : -50;

	const int32 error = _view->getConstraints(kind, minimum, maximum);
	if (error == kErrNone) {
		minimum = toUnits(minimum);
		maximum = toUnits(maximum);
	}

	return error;
}

int32 Vr2Player::setConstraints(ViewKind kind, float minimum, float maximum) {
	if (!_view)
		return kErrParam;

	if (!convertsKind(kind))
		return _version >= QuickTime::kVersion4_12 ? -30542 : -50;

	return _view->setConstraints(kind, toRadians(minimum), toRadians(maximum));
}

int32 Vr2Player::wrapAndConstrain(ViewKind kind, float value, float &result) const {
	if (!_view)
		return kErrParam;

	if (!convertsKind(kind) && kind != kViewCenterH && kind != kViewCenterV)
		return _version >= QuickTime::kVersion4_12 ? -30542 : -50;

	const bool converts = convertsKind(kind);
	const int32 error = _view->wrapAndConstrain(kind, converts ? toRadians(value) : value, result);

	if (converts && (error == kErrNone || error == kErrConstrained))
		result = toUnits(result);

	return error;
}

uint32 Vr2Player::constraintStatus() const {
	if (!_view)
		return 0;

	// A panorama that waits to be set up has no limits of its own to report: the node that was left
	// answers.
	return _waiting && _beforeKnown ? _beforeStatus : _view->constraintStatus();
}

int32 Vr2Player::nudge(int direction) {
	if (!_view)
		return kErrParam;

	if (isPanorama()) {
		// A view that is at its limit does not move and that is no error.
		_panoramaPointer.nudge(direction);
		return kErrNone;
	}

	const bool folded = _version >= QuickTime::kVersion5_02;
	const float angle = degreesToRadians((float)(uint32)direction, folded);
	const int32 error = _objectPointer->nudge(angle, 1.0f, 0);

	if (error == kErrNone)
		invalidate();

	return error;
}

Common::Point Vr2Player::inView(const Common::Point &point) const {
	return Common::Point(point.x - _viewRect.left, point.y - _viewRect.top);
}

bool Vr2Player::pointToAngles(const Common::Point &point, float &pan, float &tilt) const {
	if (!_view || !_view->pointToAngles(inView(point), pan, tilt))
		return false;

	pan = toUnits(pan);
	tilt = toUnits(tilt);
	return true;
}

bool Vr2Player::anglesToPoint(float pan, float tilt, Common::Point &point) const {
	Common::Point local;

	if (!_view || !_view->anglesToPoint(toRadians(pan), toRadians(tilt), local))
		return false;

	point = Common::Point(local.x + _viewRect.left, local.y + _viewRect.top);
	return true;
}

uint32 Vr2Player::hotSpotAt(const Common::Point &point) {
	if (!_view)
		return 0;

	if (isObject())
		return objectHotSpotAt(point);

	return _view->hotSpotAt(inView(point));
}

// The hot spots of an object are in a track that the movie shows with the image track, and only
// the points of the view answer
uint32 Vr2Player::objectHotSpotAt(const Common::Point &point) {
	const ObjectSample &object = _node.object;

	if (object.hotSpotTrackId == 0 || !_viewRect.contains(point))
		return 0;

	return _host->objectHotSpotAt(object.hotSpotTrackId, object.imageTrackId, point);
}

QuickTime::OSType Vr2Player::hotSpotType(uint32 id) const {
	return _hotSpots.typeOf(id);
}

int32 Vr2Player::visibleHotSpots(Common::Array<uint32> &ids) {
	ids.clear();

	if (!_view)
		return kErrParam;

	if (isObject())
		return objectVisibleHotSpots(ids);

	_view->visibleHotSpots(ids);
	return kErrNone;
}

// The ids that the hot spot picture has in the view, the smallest first; an object that has no hot spot
// pictures has no answer
int32 Vr2Player::objectVisibleHotSpots(Common::Array<uint32> &ids) {
	if (_node.object.hotSpotTrackId == 0)
		return kErrParam;

	bool seen[256];
	for (int i = 0; i < 256; i++)
		seen[i] = false;

	for (int y = _viewRect.top; y < _viewRect.bottom; y++) {
		for (int x = _viewRect.left; x < _viewRect.right; x++)
			seen[objectHotSpotAt(Common::Point(x, y)) & 0xFF] = true;
	}

	for (uint32 id = 1; id < 256; id++) {
		if (seen[id])
			ids.push_back(id);
	}

	return kErrNone;
}

// The pixels of the hot spot picture that have the id, in the coordinates of the view
bool Vr2Player::objectHotSpotRegion(uint32 id, QuickTime::Region &region) {
	region.clear();

	if (_node.object.hotSpotTrackId == 0 || id == 0)
		return false;

	for (int y = _viewRect.top; y < _viewRect.bottom; y++) {
		int start = -1;

		for (int x = _viewRect.left; x <= _viewRect.right; x++) {
			const bool inside = x < _viewRect.right && objectHotSpotAt(Common::Point(x, y)) == id;

			if (inside && start < 0) {
				start = x;
			} else if (!inside && start >= 0) {
				region.unionRect(Common::Rect(start - _viewRect.left, y - _viewRect.top, x - _viewRect.left, y - _viewRect.top + 1));
				start = -1;
			}
		}
	}

	return !region.isEmpty();
}

int32 Vr2Player::hotSpotRegion(uint32 id, QuickTime::Region &region) {
	if (!_view)
		return kErrParam;

	if (isObject()) {
		// An object without hot spot pictures has no region to give and says nothing is wrong
		if (_node.object.hotSpotTrackId == 0) {
			region.clear();
			return kErrNone;
		}

		if (!objectHotSpotRegion(id, region))
			return kErrBadHotSpot;
	} else if (!_view->hotSpotRegion(id, region)) {
		return kErrBadHotSpot;
	}

	// The region is in the picture of the view; what the host gets is the part of it that is in the
	// picture of the movie.
	region.offset(_viewRect.left, _viewRect.top);
	region.intersectRect(_viewRect);
	return kErrNone;
}

int32 Vr2Player::enableHotSpot(uint32 kind, uint32 value, bool enable) {
	if (kind == 0) {
		// A hot spot with no id is not one: nothing is switched.
		if (value == 0)
			return kErrNone;

		_hotSpots.enables().set(kind, value, _hotSpots.typeOf(value), enable);
	} else {
		_hotSpots.enables().set(kind, value, 0, enable);
	}

	return kErrNone;
}

int32 Vr2Player::activateHotSpot(const HotSpot &picked) {
	// The script of the trigger may take the view to another node, which replaces the hot spots
	const HotSpot hotSpot = picked;
	const uint32 node = _nodeId;

	runNodeEvent(MKTAG('t', 'r', 'i', 'g'), hotSpot.id);
	if (_version >= QuickTime::kVersion4_12 && _nodeId != node)
		return kErrNone;

	const QuickTime::OSType type = hotSpot.type;

	if (type == kHotSpotLink) {
		LinkTarget link = hotSpot.link;
		uint32 mask = link.validMask;
		ViewState target;

		// A link without a field of view of its own keeps the one that the view has.
		if (link.fieldOfView == 0.0f) {
			link.fieldOfView = _view ? reportedView().fieldOfView : 0.0f;
			mask |= 4;
		}

		target.pan = link.pan;
		target.tilt = link.tilt;
		target.fieldOfView = link.fieldOfView;
		target.centerX = link.centerX;
		target.centerY = link.centerY;
		return enterNode(link.nodeId, mask, &target, true);
	}

	if (type == kHotSpotUrl) {
		const Common::String url = hotSpot.url;
		_host->openUrl(url);
	}

	return kErrNone;
}

int32 Vr2Player::triggerHotSpot(uint32 id) {
	const HotSpot *found = _services->findHotSpot(id);
	if (!found)
		return kErrBadHotSpot;

	// A hot spot is a part of the node that may be replaced by the call, so the call gets a copy.
	const HotSpot hotSpot = *found;
	return activateHotSpot(hotSpot);
}

const Graphics::PixelFormat *Vr2Player::viewFormat() const {
	return _view ? _view->pictureFormat() : nullptr;
}

bool Vr2Player::needsDraw() const {
	return _view && (_redraw || _view->needsDraw());
}

bool Vr2Player::draw(Graphics::ManagedSurface &target) {
	activate();

	if (!_view || !_view->drawsItself())
		return false;

	const bool drawn = _view->draw(target, _viewRect, _drawMode);

	if (drawn) {
		_redraw = false;
		_drawn = _view->viewState();
		drawOverlay(target);
	}

	return drawn;
}

void Vr2Player::clearStatus() {
	if (!_statusLocked)
		setStatusText(Common::String());
}

void Vr2Player::setStatusText(const Common::String &text) {
	if (_bar)
		_bar->setStatusText(text, false);
	else
		_host->statusText(text);
}

// The bar tells why a movie cannot be shown, once for every status, and the text stays until the status is gone.
void Vr2Player::updateMovieStatus() {
	const int32 status = _movieStatus;

	if (!status) {
		if (_shownStatus) {
			_shownStatus = 0;
			_statusLocked = false;
			setStatusText(Common::String());
		}

		return;
	}

	if (_shownStatus == status)
		return;

	_shownStatus = status;
	_statusLocked = false;

	uint index;

	switch (status) {
	case -108:
	case -149:
		index = 0;
		break;
	case kErrBadVersion:
	case kErrInvalidNodeType:
		index = 1;
		break;
	case kErrBadNodeData:
		index = 2;
		break;
	case kErrNoObjectPlayer:
		index = 4;
		break;
	case 666:
		index = 5;
		break;
	default:
		index = 3;
		break;
	}

	setStatusText(index < _statusTexts.size() ? _statusTexts[index] : Common::String("?"));
	_statusLocked = true;
}

bool Vr2Player::canZoomNode() const {
	if (isObject())
		return (_node.object.controlSettings & kCanZoom) != 0;

	return isPanorama();
}

bool Vr2Player::canTranslateNode() const {
	return isObject() && (_node.object.controlSettings & kTranslation) != 0;
}

bool Vr2Player::hasHotSpotImage() const {
	if (isObject())
		return _node.object.hotSpotTrackId != 0;

	return isPanorama() && _node.panorama.hotSpots.trackId != 0;
}

void Vr2Player::setOverlay(bool shown, bool always) {
	_overlayAlways = shown ? always : true;

	if (shown != _overlayVisible) {
		_overlayVisible = shown;
		invalidate();
	}
}

// The hot spots that answer are marked on the picture of a panorama: always, or only while it is at
// rest when the user asked for that
void Vr2Player::drawOverlay(Graphics::ManagedSurface &target) {
	if (!_overlayVisible || !isPanorama())
		return;

	if (!_overlayAlways && _drawMode != kImagingStatic)
		return;

	_hotSpotPicture.create(_viewRect.width(), _viewRect.height());

	Common::Array<uint32> ids;

	_view->visibleHotSpots(ids);

	for (uint i = 0; i < ids.size(); i++) {
		QuickTime::Region region;

		if (_view->hotSpotRegion(ids[i], region))
			_hotSpotPicture.addRegion(ids[i], region);

		_hotSpotPicture.setAnswering(ids[i], _hotSpots.enables().isEnabled(ids[i], _hotSpots.typeOf(ids[i])));
	}

	HotSpotOverlay overlay(_version);

	overlay.draw(target, _viewRect, _hotSpotPicture);
}

Common::Rect Vr2Player::barRect() const {
	if (!_bar)
		return Common::Rect();

	// The bar is under the view, as wide as the picture of the movie
	const int width = _viewRect.width() > 0 ? _viewRect.width() : kBarDefaultWidth;

	return Common::Rect(_viewRect.left, _viewRect.bottom, _viewRect.left + width, _viewRect.bottom + kBarHeight);
}

bool Vr2Player::barNeedsDraw() const {
	return _bar && _bar->needsDraw();
}

void Vr2Player::drawBar(Graphics::ManagedSurface &surface, const Common::Rect &area) {
	if (_bar)
		_bar->draw(surface, area);
}

bool Vr2Player::barPopup(BarPopup &popup) const {
	return _bar && _bar->popup(popup);
}

void Vr2Player::setBarPopupBounds(const Common::Rect &bounds) {
	if (_bar)
		_bar->setPopupBounds(bounds);
}

void Vr2Player::setBarFlags(uint32 flags) {
	if (_bar)
		_bar->setFlags(flags);
}

void Vr2Player::setSizeBox(const Common::Rect &bounds) {
	if (_bar)
		_bar->setSizeBox(!bounds.isEmpty());
}

const Graphics::Cursor *Vr2Player::cursorImage(const CursorRef &cursor) {
	return _cursorSet ? _cursorSet->find(cursor) : nullptr;
}

bool Vr2Player::objectFrame(ObjectFrame &frame) const {
	return _view && isObject() && _views->objectFrame(*_view, _objectBox, frame);
}

} // End of namespace QuickTimeVr
