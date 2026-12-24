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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/events/interface_event.h"
#include "gk3/events/cursor_time_event.h"
#include "gk3/events/layer_event.h"
#include "gk3/game/binocs_layer.h"
#include "gk3/game/driving_layer.h"
#include "gk3/game/fingerprint_layer.h"
#include "gk3/game/sound_track_mgr.h"
#include "gk3/game/srep_rtti_base.h"
#include "gk3/interface/app.h"
#include "gk3/interface/caption_mgr.h"
#include "gk3/interface/close_up_layer.h"
#include "gk3/interface/config_controls_layer.h"
#include "gk3/interface/confirm_quit_layer.h"
#include "gk3/interface/death_layer.h"
#include "gk3/interface/finished_layer.h"
#include "gk3/interface/game_help_layer.h"
#include "gk3/interface/game_layer.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/inventory_layer.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/layer_border.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/layer_stack_entry.h"
#include "gk3/interface/layer_transition.h"
#include "gk3/interface/load_game_layer.h"
#include "gk3/interface/lsr_layer.h"
#include "gk3/interface/modal_message_layer.h"
#include "gk3/interface/movie_layer.h"
#include "gk3/interface/pause_cookie.h"
#include "gk3/interface/pause_layer.h"
#include "gk3/interface/rc_bar_popper.h"
#include "gk3/interface/save_game_layer.h"
#include "gk3/interface/time_block_layer.h"
#include "gk3/interface/title_layer.h"
#include "gk3/interface/wait_cursor.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_mgr.h"

namespace Gk3 {

LayerBorder::LayerBorder() : _rect(Rect::zero) {
}

LayerBorder::~LayerBorder() {
	_sprite.release();
}

void LayerBorder::create(const char *name, const Rect *rect) {
	_rect = *rect;
	_sprite.create(name, _rect.right - _rect.left, _rect.bottom - _rect.top, 0);
}

void LayerBorder::clear() {
	_rect = Rect::zero;
	_sprite.assign(0);
}

void LayerBorder::draw(int surface, const RectList *clip) {
	Point position(_rect.left, _rect.top);

	g_engine->blitSpriteClipped(surface, _sprite.getHandle(), &position, nullptr, clip, nullptr);
}

bool LayerBorder::persist(Persist *persist, const char *name) {
	persist->beginObject(name);

	bool result = _sprite.persist(persist, name);

	if (!Persist::serializeRect(persist, "mRect", &_rect.left, &Rect::zero.left))
		result = false;

	persist->endObject();
	return result;
}

LayerStackEntry::LayerStackEntry() : layer(nullptr), saveAmbientSound(0) {
}

bool LayerStackEntry::persist(Persist *persist, const char *name) {
	const int defaultSaveAmbient = 0;
	bool result = true;

	persist->beginObject(name);

	if (!persist->persistInstanceReference("mLayer", (void **)&layer, ClassInfo::findByName("Layer")))
		result = false;

	SRepRttiBase *pauseBlock = pauseCookie.getBlock();
	if (!persist->persistInstanceReference("mPauseCookie", (void **)&pauseBlock, ClassInfo::findByName("SRepRttiBase")))
		result = false;

	pauseCookie.setBlock(pauseBlock);

	SRepRttiBase *sndPauseBlock = sndPauseCookie.getBlock();
	if (!persist->persistInstanceReference("mSndPauseCookie", (void **)&sndPauseBlock, ClassInfo::findByName("SRepRttiBase")))
		result = false;

	sndPauseCookie.setBlock(sndPauseBlock);

	if (!persist->persistBoolTextInt("mSaveAmbientSound", &saveAmbientSound, &defaultSaveAmbient))
		result = false;

	persist->endObject();
	return result;
}

Layer::Layer() : ParentControl(), _timeDelay(0) {
	ClassInfo::registerObject("Layer", this);

	_savedTime = g_engine->getTime();
}

Layer::Layer(const Rect *rect) : ParentControl(rect), _timeDelay(0) {
	ClassInfo::registerObject("Layer", this);

	_savedTime = g_engine->getTime();
}

Layer::Layer(const Point *position, int sprite) : ParentControl(position, sprite), _timeDelay(0) {
	ClassInfo::registerObject("Layer", this);

	_savedTime = g_engine->getTime();
}

Layer::Layer(int dynamicCtor) : ParentControl(dynamicCtor), _timeDelay(0), _savedTime(0) {
	ClassInfo::registerObject("Layer", this);
}

Layer::~Layer() {
	ClassInfo::unregisterObject("Layer", this);
}

ClassInfo *Layer::initClassInfo() {
	static const char *const parents[] = {"ParentControl"};

	return new ClassInfo("Layer", 2, 320, 500, reinterpret_cast<CreateInstanceFunction>(&Layer::createInstance), reinterpret_cast<PersistCallbackFunction>(&Layer::serializeFieldsCallback), nullptr, 1, parents);
}

void *Layer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Layer", kInstanceKindHeap);
}

Layer *Layer::createInstance() {
	return new Layer(0);
}

void Layer::serializeFieldsCallback(Layer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Layer::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mTimeDelay", &_timeDelay, &defaultZero);
	Persist::persistValue(persist, "mSavedTime", &_savedTime, &defaultZero);
	_left.persist(persist, "mLeft");
	_top.persist(persist, "mTop");
	_right.persist(persist, "mRight");
	_bottom.persist(persist, "mBottom");

	if (Gk3Engine::isDeveloperMode())
		Persist::persistString(persist, "mLayerName", &_layerName);
}

void Layer::enable() {
	if (!_isActive) {
		_left.clear();
		_top.clear();
		_right.clear();
		_bottom.clear();
		BroadcastTarget::enable();
		_timeDelay += g_engine->getTime() - _savedTime;
	}
}

void Layer::disable() {
	if (_isActive) {
		_savedTime = g_engine->getTime();
		BroadcastTarget::disable();
	}
}

void Layer::dispatchEvent(const RefPtr<InterfaceEvent> &event) {
	RefPtr<InterfaceEvent> rebased = event;
	InterfaceEvent *action = event.get();
	if (action && action->getCategory() == 2) {
		int time = static_cast<CursorTimeEvent *>(action)->getTime();

		if (!_isActive)
			time = _savedTime;

		rebased = CursorTimeEvent::create(action->getId(), time - _timeDelay);
	}

	BroadcastTarget::dispatchEvent(rebased);
	forwardToAll(rebased, &BroadcastTarget::dispatchEvent);
}

void Layer::onLayerActivated(Layer *layer, Layer *other) {
	acquireResources();
}

void Layer::push(int mode) {
	LayerPush transition(this, mode);

	transition.finishPush();
}

void Layer::popIfTopMode1() {
	if (isTop()) {
		LayerPop transition(true);

		transition.finishPop();
	}
}

void Layer::popIfTopMode0() {
	if (isTop()) {
		LayerPop transition(false);

		transition.finishPop();
	}
}

bool Layer::isTop() {
	return this == InterfaceMgr::getTopOrPendingLayer();
}

bool Layer::isOpen() {
	return g_engine->getApp()->getInterfaceMgr()->isLayerOnStack(this);
}

void Layer::captureBorders(int surface, const Rect *rect) {
	Rect inner = *rect;
	Rect leftRect;
	Rect topRect;
	Rect rightRect;
	Rect bottomRect;
	const Point origin(0, 0);

	g_engine->getScreenRect()->getBorderRects(&inner, &leftRect, &topRect, &rightRect, &bottomRect);

	if (leftRect.left | leftRect.bottom | leftRect.right | leftRect.top) {
		_left.create("Layer", &leftRect);
		_left._sprite.blitFrom(surface, &origin, &_left._rect);
		g_engine->fillSpriteRectFactor(_left._sprite.getHandle(), 0, nullptr, 0.5f);
	}

	if (topRect.left | topRect.bottom | topRect.right | topRect.top) {
		_top.create("Layer", &topRect);
		_top._sprite.blitFrom(surface, &origin, &_top._rect);
		g_engine->fillSpriteRectFactor(_top._sprite.getHandle(), 0, nullptr, 0.5f);
	}

	if (rightRect.left | rightRect.bottom | rightRect.right | rightRect.top) {
		_right.create("Layer", &rightRect);
		_right._sprite.blitFrom(surface, &origin, &_right._rect);
		g_engine->fillSpriteRectFactor(_right._sprite.getHandle(), 0, nullptr, 0.5f);
	}

	if (bottomRect.left | bottomRect.bottom | bottomRect.right | bottomRect.top) {
		_bottom.create("Layer", &bottomRect);
		_bottom._sprite.blitFrom(surface, &origin, &_bottom._rect);
		g_engine->fillSpriteRectFactor(_bottom._sprite.getHandle(), 0, nullptr, 0.5f);
	}
}

void Layer::drawBorders(int surface, const RectList *clip) {
	if (_left._sprite.getHandle())
		_left.draw(surface, clip);

	if (_top._sprite.getHandle())
		_top.draw(surface, clip);

	if (_right._sprite.getHandle())
		_right.draw(surface, clip);

	if (_bottom._sprite.getHandle())
		_bottom.draw(surface, clip);
}

void Layer::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	const Rect *currentScreen = g_engine->getScreenRect();
	Point layerSize;

	_rect.getSize(&layerSize);

	if (layerSize.x == size->x && layerSize.y == size->y) {
		setRect(currentScreen);
	} else {
		Rect centered = _rect;

		centered.centerOn(designRect);

		if (centered.left == _rect.left && centered.top == _rect.top && centered.right == _rect.right && centered.bottom == _rect.bottom) {
			centered.centerOn(screenRect);

			Point position(centered.left, centered.top);

			moveTo(&position);
		}
	}

	int32 bottom = size->y;
	int32 right = size->x;
	int32 top = 0;
	int32 left = 0;

	if (_bottom._rect.left < _bottom._rect.right && _bottom._rect.top < _bottom._rect.bottom)
		bottom = _bottom._rect.top;

	if (_right._rect.left < _right._rect.right && _right._rect.top < _right._rect.bottom)
		right = _right._rect.left;

	if (_top._rect.left < _top._rect.right && _top._rect.top < _top._rect.bottom)
		top = _top._rect.bottom;

	if (_left._rect.left < _left._rect.right && _left._rect.top < _left._rect.bottom)
		left = _left._rect.right;

	Rect covered(left, top, right, bottom);

	if (left == currentScreen->left && top == currentScreen->top && right == currentScreen->right && bottom == currentScreen->bottom) {
		_left.clear();
		_top.clear();
		_right.clear();
		_bottom.clear();
	} else {
		Rect leftRect;
		Rect topRect;
		Rect rightRect;
		Rect bottomRect;
		Point borderSize;

		covered.centerOn(currentScreen);
		currentScreen->getBorderRects(&covered, &leftRect, &topRect, &rightRect, &bottomRect);

		_left._rect = leftRect;
		_left._rect.getSize(&borderSize);
		_left._sprite.create("Layer", &borderSize, 0);
		_top._rect = topRect;
		_top._rect.getSize(&borderSize);
		_top._sprite.create("Layer", &borderSize, 0);
		_right.create("Layer", &rightRect);
		_bottom.create("Layer", &bottomRect);
	}
}

int32 Layer::getTime() {
	int32 time = g_engine->getTime();

	if (!_isActive)
		time = _savedTime;

	return time - _timeDelay;
}

LayerTransition::LayerTransition() {
	_interfaceMgr = g_engine->getApp()->getInterfaceMgr();
}

LayerTransition::~LayerTransition() {
}

LayerPush::LayerPush(Layer *layer, int saveAmbientSound) : LayerTransition(), _state(0), _layer(layer), _previousTop(nullptr) {
	if (_interfaceMgr->_layerStack.empty())
		warning("LayerPush::LayerPush(): the layer stack is empty");
	else
		_previousTop = _interfaceMgr->_layerStack.back().layer;

	_entry.layer = _previousTop;
	_entry.saveAmbientSound = saveAmbientSound;
}

LayerPush::~LayerPush() {
	if (_state != 4)
		_interfaceMgr->_pendingLayer = nullptr;
}

void LayerPush::beginPush() {
	_state = 1;
	_previousTop->dispatchEvent(LayerEvent::makeDeactivatedEvent(_previousTop, _layer));
	_interfaceMgr->beginLayerChange(_layer, _previousTop);
}

void LayerPush::pauseBelow() {
	if (_state != 1)
		beginPush();

	_state = 2;

	if (_entry.saveAmbientSound != 2) {
		int mode = 9;

		if (!_entry.saveAmbientSound)
			mode = 15;

		_entry.sndPauseCookie.reset(new SoundTrackPauseCookie());
		g_engine->getApp()->getSoundTrackMgr()->pauseTracks(_entry.sndPauseCookie.get(), mode, false);
		_entry.pauseCookie.reset(new PauseCookie());
		g_engine->pauseAnimsAndSounds(_entry.pauseCookie.get());
	}

	if (_interfaceMgr->_layerStack.empty())
		warning("LayerPush::pauseBelow(): the layer stack is empty");
	else
		_interfaceMgr->_layerStack.back() = _entry;
}

void LayerPush::openLayer() {
	if (_state != 2)
		pauseBelow();

	_state = 3;
	_interfaceMgr->_pendingLayer = _layer;
	_layer->dispatchEvent(LayerEvent::makeOpeningEvent(_previousTop, _layer));
	_layer->dispatchEvent(InterfaceEvent::create(1037));
}

void LayerPush::finishPush() {
	if (_state != 3)
		openLayer();

	_state = 4;

	LayerStackEntry entry;

	entry.layer = _layer;
	_interfaceMgr->_layerStack.push_back(entry);
	_interfaceMgr->_pendingLayer = nullptr;
	_interfaceMgr->activateLayer(_layer);
	_layer->dispatchEvent(LayerEvent::makeActivatedEvent(_previousTop, _layer));
	g_engine->addDirtyRect(&_layer->getRect());
}

LayerPop::LayerPop(bool resumeBelow) : LayerTransition(), _resumeBelow(resumeBelow), _state(0), _poppedLayer(nullptr), _revealedLayer(nullptr) {
	if (_interfaceMgr->_layerStack.empty())
		warning("LayerPop::LayerPop(): the layer stack is empty");
	else
		_poppedLayer = _interfaceMgr->_layerStack.back().layer;

	if (_interfaceMgr->_layerStack.size() <= 1)
		_entry.layer = nullptr;
	else
		_entry = _interfaceMgr->_layerStack[_interfaceMgr->_layerStack.size() - 2];

	_revealedLayer = _entry.layer;
}

LayerPop::~LayerPop() {
}

void LayerPop::beginPop() {
	_state = 1;
	_poppedLayer->dispatchEvent(InterfaceEvent::create(1038));
	_poppedLayer->dispatchEvent(LayerEvent::makeDeactivatedEvent(_poppedLayer, _revealedLayer));
	g_engine->addDirtyRect(&_poppedLayer->getRect());
	_interfaceMgr->beginLayerChange(nullptr, _poppedLayer);

	if (_entry.saveAmbientSound == 0 || _entry.saveAmbientSound == 2)
		g_engine->getApp()->getSoundTrackMgr()->destroyAllTracks();

	if (_interfaceMgr->_layerStack.empty())
		warning("LayerPop::beginPop(): the layer stack is empty");
	else
		_interfaceMgr->_layerStack.pop_back();
}

void LayerPop::resumeBelow() {
	if (_state != 1)
		beginPop();

	_state = 2;

	if (_resumeBelow) {
		if (_entry.pauseCookie.get())
			g_engine->resumeAnimsAndSounds(_entry.pauseCookie.get());

		if (_entry.sndPauseCookie.get())
			g_engine->getApp()->getSoundTrackMgr()->resumeTracks(_entry.sndPauseCookie.get());
	}

	_entry.pauseCookie.reset();
	_entry.sndPauseCookie.reset();
}

void LayerPop::finishPop() {
	if (_state != 2)
		resumeBelow();

	_state = 3;
	_interfaceMgr->activateLayer(_revealedLayer);

	if (_revealedLayer)
		_revealedLayer->dispatchEvent(LayerEvent::makeActivatedEvent(_poppedLayer, _revealedLayer));

	if (_poppedLayer)
		_poppedLayer->dispatchEvent(LayerEvent::makeClosedEvent(_poppedLayer, _revealedLayer));
}

LayerMgr::LayerMgr() : _captionMgr(nullptr), _invalidSlot(nullptr) {
	ClassInfo::registerObject("LayerMgr", this);

	for (int i = 0; i < kLayerCount; i++)
		_layers[i] = nullptr;

	RCBarPopper::getInstance();
}

LayerMgr::LayerMgr(int dynamicCtor) : _captionMgr(nullptr), _invalidSlot(nullptr) {
	ClassInfo::registerObject("LayerMgr", this);

	for (int i = 0; i < kLayerCount; i++)
		_layers[i] = nullptr;
}

LayerMgr::~LayerMgr() {
	ClassInfo::unregisterObject("LayerMgr", this);

	if (RCBarPopper::hasInstance())
		RCBarPopper::destroyInstance();

	delete _captionMgr;
	_captionMgr = nullptr;

	for (int i = 0; i < kLayerCount; i++) {
		delete _layers[i];
		_layers[i] = nullptr;
	}
}

ClassInfo *LayerMgr::initClassInfo() {
	return new ClassInfo("LayerMgr", 1, 92, 200, reinterpret_cast<CreateInstanceFunction>(&LayerMgr::createInstance), reinterpret_cast<PersistCallbackFunction>(&LayerMgr::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *LayerMgr::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "LayerMgr", kInstanceKindHeap);
}

LayerMgr *LayerMgr::createInstance() {
	return new LayerMgr(0);
}

void LayerMgr::serializeFieldsCallback(LayerMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void LayerMgr::serializeFields(Persist *persist, int version) {
	persist->persistLayerPtrRange("mLayers", _layers, _layers + kLayerCount, true);
	persist->persistInstanceReference("mCaptionMgr", (void **)&_captionMgr, ClassInfo::findByName("CaptionMgr"));
}

void LayerMgr::push(int index, int mode) {
	Layer *layer = *getLayerSlot(index, true);
	if (!layer) {
		warning("LayerMgr::push(): there is no layer %d", index);
		return;
	}

	layer->push(mode);
}

void LayerMgr::popIfTopMode1(int index) {
	Layer *layer = *getLayerSlot(index, false);
	if (!layer) {
		warning("LayerMgr::popIfTopMode1(): there is no layer %d", index);
		return;
	}

	layer->popIfTopMode1();
}

void LayerMgr::popIfTopMode0(int index) {
	Layer *layer = *getLayerSlot(index, false);
	if (!layer) {
		warning("LayerMgr::popIfTopMode0(): there is no layer %d", index);
		return;
	}

	layer->popIfTopMode0();
}

void LayerMgr::popAboveMode1(int index) {
	WaitCursor waitCursor;
	InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();
	bool updateOnLayerChange = interfaceMgr->_updateOnLayerChange;

	interfaceMgr->_updateOnLayerChange = false;

	while (!g_engine->getApp()->getInterfaceMgr()->_layerStack.empty() && !isTop(index))
		popIfTopMode1(getTopLayerIndex());

	g_engine->getApp()->getInterfaceMgr()->_updateOnLayerChange = updateOnLayerChange;
}

void LayerMgr::popAboveMode0(int index) {
	WaitCursor waitCursor;

	g_engine->getApp()->getInterfaceMgr()->_updateOnLayerChange = false;

	while (!g_engine->getApp()->getInterfaceMgr()->_layerStack.empty() && !isTop(index))
		popIfTopMode0(getTopLayerIndex());
}

int LayerMgr::indexOf(Layer *layer) {
	for (int index = 0; index <= kLayerCount; index++) {
		const void *slot = index < kLayerCount ? (const void *)_layers[index] : (const void *)_captionMgr;
		if (slot == (const void *)layer)
			return index;
	}

	return -1;
}

int LayerMgr::getTopLayerIndex() {
	return indexOf(InterfaceMgr::getTopOrPendingLayer());
}

bool LayerMgr::hasLayer(int index) {
	if (index < 0 || index >= kLayerCount) {
		warning("LayerMgr::hasLayer(): layer index %d out of range", index);
		return false;
	}

	return _layers[index] != nullptr;
}

bool LayerMgr::isTop(int index) {
	Layer *layer = *getLayerSlot(index, false);
	if (layer)
		return layer->isTop();

	return false;
}

bool LayerMgr::isOpen(int index) {
	Layer *layer = *getLayerSlot(index, false);
	if (layer)
		return layer->isOpen();

	return false;
}

void LayerMgr::destroySidneyMgr() {
	if (hasLayer(16)) {
		delete _layers[16];
		_layers[16] = nullptr;
	}
}

void LayerMgr::destroyTitleLayer() {
	if (hasLayer(18)) {
		g_engine->getApp()->getInterfaceMgr()->removeLayerFromStack(_layers[18]);
		delete _layers[18];
		_layers[18] = nullptr;
	}
}

CaptionMgr *LayerMgr::getCaptionMgr() {
	if (!_captionMgr)
		_captionMgr = new CaptionMgr();

	return _captionMgr;
}

bool LayerMgr::hasCaptionMgr() {
	return _captionMgr != nullptr;
}

Layer **LayerMgr::getLayerSlot(int index, bool create) {
	if (index < 0 || index >= kLayerCount) {
		warning("LayerMgr::getLayerSlot(): layer index %d out of range", index);
		_invalidSlot = nullptr;
		return &_invalidSlot;
	}

	Layer **slot = &_layers[index];
	if (*slot || !create)
		return slot;

	switch (index) {
	case 0:
		*slot = new BinocsLayer();
		break;
	case 1:
		*slot = new CloseUpLayer();
		break;
	case 2:
		*slot = new ConfigControlsLayer();
		break;
	case 3:
		*slot = new ConfirmQuitLayer();
		break;
	case 4:
		*slot = new DrivingLayer();
		break;
	case 5:
		*slot = new FingerprintLayer();
		break;
	case 6:
		*slot = new GameHelpLayer();
		break;
	case 7:
	case 15: {
		GameLayer *gameLayer = new GameLayer();

		*slot = gameLayer;

		if (Gk3Engine::isDeveloperMode()) {
			if (index == 15)
				gameLayer->setLayerName("SceneLayer");
			else
				gameLayer->setLayerName("InsetLayer");
		}

		getLayerSlot(15, true);
		return slot;
	}
	case 8:
		*slot = new InventoryLayer();
		break;
	case 9:
		*slot = new LoadGameLayer();
		break;
	case 10:
		*slot = new LSRLayer();
		break;
	case 11:
		*slot = new ModalMessageLayer();
		break;
	case 12:
		*slot = new MovieLayer();
		break;
	case 13:
		*slot = new PauseLayer();
		break;
	case 14:
		*slot = new SaveGameLayer();
		break;
	case 16:
		*slot = new SidneyMgr();
		break;
	case 17:
		*slot = new TimeBlockLayer();
		break;
	case 18:
		*slot = new TitleLayer();
		break;
	case 19:
		*slot = new DeathLayer();
		break;
	case 20:
		*slot = new FinishedLayer();
		break;
	default:
		break;
	}

	return slot;
}

GameLayer *Gk3Engine::getSceneLayer() const {
	return static_cast<GameLayer *>(*_app->getLayerMgr()->getLayerSlot(15, true));
}

GameLayer *Gk3Engine::getInsetLayer() const {
	return static_cast<GameLayer *>(*_app->getLayerMgr()->getLayerSlot(7, true));
}

} // End of namespace Gk3
