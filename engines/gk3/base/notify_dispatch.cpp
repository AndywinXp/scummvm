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

#include "common/array.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/base/broadcast_target.h"
#include "gk3/base/broadcast_target_list.h"
#include "gk3/base/callback.h"
#include "gk3/base/callback_mgr.h"
#include "gk3/base/dev_observer.h"
#include "gk3/base/event_handler.h"
#include "gk3/base/event_handler_list.h"
#include "gk3/base/g_notify_target.h"
#include "gk3/base/g_notify_target_list.h"
#include "gk3/base/multilink.h"
#include "gk3/base/notify.h"
#include "gk3/base/observer.h"
#include "gk3/base/point.h"
#include "gk3/base/rect.h"
#include "gk3/base/subject.h"
#include "gk3/events/interface_event.h"
#include "gk3/events/cursor_time_event.h"
#include "gk3/events/setting_changed_event.h"
#include "gk3/events/setting_request_event.h"
#include "gk3/events/game_progress_event.h"
#include "gk3/events/layer_event.h"
#include "gk3/events/screen_size_changed_event.h"
#include "gk3/events/value_tag_event.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

Notify::Notify() {
	_target = 0;
	_code = 0;
	_autoSend = true;
}

Notify::Notify(int dynamicCtor) {
	_target = 0;
	_code = 0;
	_autoSend = true;
}

Notify::Notify(Notify *source) {
	int target = source->_target;
	int code = source->_code;

	source->_target = 0;
	source->_code = 0;
	_target = target;
	_code = code;
	_autoSend = true;
}

Notify::Notify(const Notify *source) {
	if (source) {
		_target = source->_target;
		_code = source->_code;
	} else {
		_target = 0;
		_code = 0;
	}

	_autoSend = true;
}

Notify::Notify(const GNotifyTarget *target, int code) {
	_target = target->getHandle();
	_code = code;
	_autoSend = true;
}

Notify::Notify(int target, int code) {
	_target = target;
	_code = code;
	_autoSend = true;
}

bool Notify::isValid() const {
	return _target && GNotifyTargetList::getInstance()->isValidHandle(_target);
}

bool Notify::isValid(const Notify *notify) {
	return notify && notify->isValid();
}

void Notify::deliver() const {
	GNotifyTargetList::getInstance()->deliver(_target, _code);
}

void Notify::postAndClear() {
	if (isValid())
		g_engine->postNotify(this);

	_target = 0;
	_code = 0;
}

void Notify::postAndAssign(const Notify *source) {
	if (isValid())
		g_engine->postNotify(this);

	if (source) {
		_target = source->_target;
		_code = source->_code;
	} else {
		_target = 0;
		_code = 0;
	}
}

Notify *Notify::moveTo(Notify *destination) {
	int target = _target;
	int code = _code;

	_target = 0;
	_code = 0;
	destination->_target = target;
	destination->_code = code;
	return destination;
}

Notify *Notify::assignFrom(const Notify *source) {
	if (source) {
		_target = source->_target;
		_code = source->_code;
	} else {
		_target = 0;
		_code = 0;
	}

	return this;
}

void Notify::send(const Notify *notify) {
	if (isValid(notify)) {
		if (notify->_target)
			notify->deliver();
	}
}

bool Notify::persistWithoutAutoSend(Persist *persist, const char *name) {
	persist->beginObject(name);

	bool result = persistTargetAndCode(persist);

	persist->endObject();
	return result;
}

bool Notify::persistTargetAndCode(Persist *persist) {
	const int defaultZeroHandle = 0;
	const int32 defaultZeroInt = 0;
	bool targetResult = persist->persistHandleText("m_Target", &_target, &defaultZeroHandle);
	bool codeResult;

	if (persist->isTextFormat()) {
		codeResult = persist->persistTextValue("m_Code", &_code, &defaultZeroInt);
	} else {
		codeResult = persist->persistBinary("m_Code", &_code, 4);

		if (!codeResult)
			_code = defaultZeroInt;
	}

	if (!codeResult)
		return false;

	return targetResult;
}

bool Notify::persist(Persist *persist, const char *name) {
	const bool defaultBoolFalse = false;
	bool codeResult = true;

	persist->beginObject(name);

	bool result = persistTargetAndCode(persist);

	if (persist->isTextFormat()) {
		codeResult = persist->persistBoolText("mAutoSend", &_autoSend, &defaultBoolFalse);
	} else if (!persist->persistBinary("mAutoSend", &_autoSend, 1)) {
		codeResult = false;
		_autoSend = defaultBoolFalse;
	}

	if (!codeResult)
		result = false;

	persist->endObject();
	return result;
}

GNotifyTarget::GNotifyTarget() {
	ClassInfo::registerObject("GNotifyTarget", this);

	uint16 &counter = g_engine->getNotifyTargetSerialCounter();

	_serial = counter++;
	if (!counter)
		counter = 1;

	_handle = GNotifyTargetList::getInstance()->registerTarget(this);
}

GNotifyTarget::GNotifyTarget(int dynamicCtor) {
	ClassInfo::registerObject("GNotifyTarget", this);

	uint16 &counter = g_engine->getNotifyTargetSerialCounter();

	_serial = counter++;
	if (!counter)
		counter = 1;

	_handle = 0;
}

GNotifyTarget::~GNotifyTarget() {
	GNotifyTargetList::getInstance()->unregisterTarget(this);
	ClassInfo::unregisterObject("GNotifyTarget", this);
	_serial = 0;
}

ClassInfo *GNotifyTarget::initClassInfo() {
	return new ClassInfo("GNotifyTarget", 1, 12, 500, nullptr, reinterpret_cast<PersistCallbackFunction>(&GNotifyTarget::serializeFieldsCallback), nullptr, 0, nullptr);
}

void GNotifyTarget::serializeFieldsCallback(void *object, Persist *persist, int version) {
	static_cast<GNotifyTarget *>(object)->serializeFields(persist, version);
}

void GNotifyTarget::serializeFields(Persist *persist, int version) {
	const int defaultZeroHandle = 0;

	persist->persistHandleText("m_Handle", &_handle, &defaultZeroHandle);
}

GNotifyTargetList::GNotifyTargetList() {
}

void GNotifyTargetList::serializeFieldsCallback(void *object, Persist *persist, int version) {
	static_cast<GNotifyTargetList *>(object)->serializeFields(persist, version);
}

void GNotifyTargetList::serializeFields(Persist *persist, int version) {
	persist->persistVector("list", &_slots, false);

	if (!persist->isSaving()) {
		_freeSlots.clear();

		for (uint32 i = 0; i < _slots.size(); i++) {
			if (!_slots[i])
				_freeSlots.push_back(i);
		}
	}
}

GNotifyTargetList::~GNotifyTargetList() {
	_freeSlots.clear();
	_slots.clear();
}

ClassInfo *GNotifyTargetList::initClassInfo() {
	return new ClassInfo("GNotifyTargetList", 2, 68, 10, nullptr, reinterpret_cast<PersistCallbackFunction>(&GNotifyTargetList::serializeFieldsCallback), nullptr, 0, nullptr);
}

void GNotifyTargetList::registerGlobalInstance() {
	ClassInfo::findByName("GNotifyTargetList")->registerHeapInstance(g_engine->getNotifyTargetList(), kInstanceKindCore);
}

void GNotifyTargetList::unregisterGlobalInstance() {
	ClassInfo::unregisterObject("GNotifyTargetList", g_engine->getNotifyTargetList());
}

GNotifyTargetList *GNotifyTargetList::getInstance() {
	return g_engine->getNotifyTargetList();
}

int GNotifyTargetList::registerTarget(GNotifyTarget *target) {
	uint32 slot;

	if (_freeSlots.empty()) {
		slot = _slots.size();
		_slots.push_back(target);
	} else {
		slot = _freeSlots.back();
		_slots[slot] = target;
		_freeSlots.pop_back();
	}

	return (int)(((uint32)target->getSerial() << 16) | (slot & 0xFFFF));
}

void GNotifyTargetList::unregisterTarget(GNotifyTarget *target) {
	uint32 slot = (uint16)target->getHandle();
	if (slot >= _slots.size()) {
		warning("GNotifyTargetList::unregisterTarget(): slot %u is out of range", slot);
		return;
	}

	_slots[slot] = nullptr;
	_freeSlots.push_back(slot);
}

bool GNotifyTargetList::isValidHandle(int handle) const {
	uint32 slot = (uint16)handle;
	if (slot >= _slots.size()) {
		warning("GNotifyTargetList::isValidHandle(): slot %u is out of range", slot);
		return false;
	}

	GNotifyTarget *target = _slots[slot];
	return target && target->getHandle() == handle;
}

void GNotifyTargetList::deliver(int handle, int code) {
	uint32 slot = (uint16)handle;
	if (slot >= _slots.size()) {
		warning("GNotifyTargetList::deliver(): slot %u is out of range", slot);
		return;
	}

	GNotifyTarget *target = _slots[slot];
	if (target)
		target->onNotifyTarget(code);
}

Callback::Callback() {
	ClassInfo::registerObject("Callback", this);
}

Callback::~Callback() {
	ClassInfo::unregisterObject("Callback", this);
}

ClassInfo *Callback::initClassInfo() {
	return new ClassInfo("Callback", 2, 4, 500, nullptr, reinterpret_cast<PersistCallbackFunction>(&Callback::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *Callback::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Callback", kInstanceKindHeap);
}

bool Callback::isReady() {
	return true;
}

void Callback::serializeFieldsCallback(Callback *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Callback::serializeFields(Persist *persist, int version) {
}

CallbackMgr::CallbackMgr() : GNotifyTarget() {
	ClassInfo::registerObject("CallbackMgr", this);

	_nextCode = 1;
}

CallbackMgr::CallbackMgr(int dynamicCtor) : GNotifyTarget(dynamicCtor) {
	ClassInfo::registerObject("CallbackMgr", this);

	_nextCode = 1;
}

CallbackMgr::~CallbackMgr() {
	Common::Array<Common::Pair<int, int> > &queue = g_engine->getNotifyQueue();

	for (uint32 i = 0; i < queue.size(); i++) {
		if (queue[i].first == getHandle()) {
			int code = queue[i].second;

			if (_callbacks.contains(code)) {
				delete _callbacks[code];
				_callbacks.erase(code);
			}

			queue[i].first = 0;
			queue[i].second = 0;
		}
	}

	for (Common::HashMap<int, Callback *>::iterator it = _callbacks.begin(); it != _callbacks.end(); ++it)
		delete it->_value;

	ClassInfo::unregisterObject("CallbackMgr", this);
}

void *CallbackMgr::createInstance() {
	return new CallbackMgr(0);
}

ClassInfo *CallbackMgr::initClassInfo() {
	static const char *const parents[] = {"GNotifyTarget"};

	return new ClassInfo("CallbackMgr", 1, 12, 200, reinterpret_cast<CreateInstanceFunction>(&CallbackMgr::createInstance), nullptr, nullptr, 1, parents);
}

void *CallbackMgr::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "CallbackMgr", kInstanceKindHeap);
}

int CallbackMgr::addCallback(Callback *callback) {
	int code = _nextCode++;

	_callbacks[code] = callback;
	return code;
}

void CallbackMgr::onNotifyTarget(int code) {
	if (!_callbacks.contains(code)) {
		warning("CallbackMgr::onNotifyTarget(): unknown callback code %d", code);
		return;
	}

	Callback *callback = _callbacks[code];

	if (callback->isReady()) {
		_callbacks.erase(code);
		callback->execute();
		delete callback;
	} else {
		Notify notify(getHandle(), code);

		g_engine->postNotify(&notify);
	}
}

BroadcastTarget::BroadcastTarget() {
	ClassInfo::registerObject("BroadcastTarget", this);

	_isActive = false;
}

BroadcastTarget::BroadcastTarget(int dynamicCtor) {
	ClassInfo::registerObject("BroadcastTarget", this);

	_isActive = false;
}

BroadcastTarget::~BroadcastTarget() {
	ClassInfo::unregisterObject("BroadcastTarget", this);
}

ClassInfo *BroadcastTarget::initClassInfo() {
	return new ClassInfo("BroadcastTarget", 1, 8, 500, nullptr, reinterpret_cast<PersistCallbackFunction>(&BroadcastTarget::serializeFieldsCallback), nullptr, 0, nullptr);
}

void BroadcastTarget::serializeFieldsCallback(BroadcastTarget *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void BroadcastTarget::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	Persist::persistBool(persist, "mIsActive", &_isActive, &defaultFalse);
}

void BroadcastTarget::enable() {
	if (!_isActive) {
		RefPtr<InterfaceEvent> event = CursorTimeEvent::create(0x400, g_engine->getTime());

		dispatchEvent(event);
	}
}

void BroadcastTarget::disable() {
	if (_isActive) {
		RefPtr<InterfaceEvent> event = CursorTimeEvent::create(0x401, g_engine->getTime());

		dispatchEvent(event);
	}
}

void BroadcastTarget::dispatchEvent(const RefPtr<InterfaceEvent> &event) {
	InterfaceEvent *action = event.get();

	if (!action) {
		warning("BroadcastTarget::dispatchEvent(): null event");
		return;
	}

	switch (action->getCategory()) {
	case 0:
		onEvent(action->getId());
		break;
	case 1: {
		ValueTagEvent *valueTagEvent = static_cast<ValueTagEvent *>(action);

		onEventType1(valueTagEvent->getId(), valueTagEvent->getValue(), valueTagEvent->getTag());
		break;
	}
	case 2: {
		CursorTimeEvent *timeEvent = static_cast<CursorTimeEvent *>(action);

		switch (timeEvent->getId()) {
		case 0x400:
			onEnable(timeEvent->getTime());
			break;
		case 0x401:
			onDisable(timeEvent->getTime());
			break;
		case 0x404:
			update(timeEvent->getTime());
			break;
		default:
			break;
		}

		break;
	}
	case 3: {
		SettingChangedEvent *typedEvent = static_cast<SettingChangedEvent *>(action);

		onEventType3(typedEvent->getKind(), typedEvent->getValuePointer());
		break;
	}
	case 4: {
		SettingRequestEvent *typedEvent = static_cast<SettingRequestEvent *>(action);

		onEventType4(typedEvent->getKind(), typedEvent->getValuePointer());
		break;
	}
	case 5: {
		LayerEvent *layerEvent = static_cast<LayerEvent *>(action);

		switch (layerEvent->getId()) {
		case 0x407:
			onLayerOpening(layerEvent->getLayer(), layerEvent->getOtherLayer());
			break;
		case 0x408:
			onLayerActivated(layerEvent->getLayer(), layerEvent->getOtherLayer());
			break;
		case 0x409:
			onLayerDeactivated(layerEvent->getLayer(), layerEvent->getOtherLayer());
			break;
		case 0x40A:
			onLayerClosed(layerEvent->getLayer(), layerEvent->getOtherLayer());
			break;
		default:
			break;
		}

		break;
	}
	case 6:
		onGameProgressEvent(static_cast<GameProgressEvent *>(action)->getValue());
		break;
	case 7: {
		ScreenSizeChangedEvent *sizeEvent = static_cast<ScreenSizeChangedEvent *>(action);

		onScreenSizeChanged(sizeEvent->getSize(), sizeEvent->getDesignRect(), sizeEvent->getScreenRect());
		break;
	}
	default:
		break;
	}
}

void BroadcastTarget::onEvent(int id) {
}

void BroadcastTarget::onEventType1(int id, int value, int tag) {
}

void BroadcastTarget::onEnable(int value) {
	_isActive = true;
}

void BroadcastTarget::onDisable(int value) {
	_isActive = false;
}

void BroadcastTarget::update(uint32 now) {
}

void BroadcastTarget::onEventType3(int kind, void *data) {
}

void BroadcastTarget::onEventType4(int kind, void *data) {
}

void BroadcastTarget::onLayerOpening(Layer *layer, Layer *other) {
}

void BroadcastTarget::onLayerActivated(Layer *layer, Layer *other) {
}

void BroadcastTarget::onLayerDeactivated(Layer *layer, Layer *other) {
}

void BroadcastTarget::onLayerClosed(Layer *layer, Layer *other) {
}

void BroadcastTarget::onGameProgressEvent(int value) {
}

void BroadcastTarget::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
}

BroadcastTargetList::~BroadcastTargetList() {
}

EventHandler::EventHandler() : BroadcastTarget() {
	ClassInfo::registerObject("EventHandler", this);
}

EventHandler::EventHandler(int dynamicCtor) : BroadcastTarget(dynamicCtor) {
	ClassInfo::registerObject("EventHandler", this);
}

EventHandler::~EventHandler() {
	ClassInfo::unregisterObject("EventHandler", this);
}

ClassInfo *EventHandler::initClassInfo() {
	static const char *const parents[] = {"BroadcastTarget"};

	return new ClassInfo("EventHandler", 1, 12, 500, nullptr, nullptr, nullptr, 1, parents);
}

int EventHandler::onLeftDown(const Point *point) {
	return 0;
}

int EventHandler::onMiddleDown(const Point *point) {
	return 0;
}

int EventHandler::onRightDown(const Point *point) {
	return 0;
}

int EventHandler::onMouseMove(const Point *point) {
	return 0;
}

int EventHandler::onLeftUp(const Point *point) {
	return 0;
}

int EventHandler::onMiddleUp(const Point *point) {
	return 0;
}

int EventHandler::onRightUp(const Point *point) {
	return 0;
}

int EventHandler::pollKeys() {
	return 0;
}

int EventHandler::onKeyDown(int key, int modifiers) {
	return 0;
}

int EventHandler::onKeyUp(int key, int modifiers) {
	return 0;
}

int EventHandler::onChar(int key, int modifiers) {
	return 0;
}

int EventHandler::onLeftClick(const Point *point, int buttons) {
	return 0;
}

int EventHandler::onRightClick(const Point *point, int buttons) {
	return 0;
}

int EventHandler::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	return 0;
}

int EventHandler::onDragBegin(const Point *point, const Point *delta, int buttons) {
	return 0;
}

int EventHandler::onDrag(const Point *point, const Point *delta, int buttons) {
	return 0;
}

int EventHandler::onDragEnd(const Point *point, int buttons) {
	return 0;
}

EventHandlerList::~EventHandlerList() {
}

Multilink::Multilink() {
	ClassInfo::registerDevObject("Multilink", this);
}

Multilink::Multilink(int dynamicCtor) {
	ClassInfo::registerDevObject("Multilink", this);
}

Multilink::Multilink(const Multilink &other) : _links(other._links) {
	ClassInfo::registerDevObject("Multilink", this);
}

Multilink::~Multilink() {
	for (Common::List<Multilink *>::iterator it = _links.begin(); it != _links.end(); ++it)
		(*it)->onPeerDestroyed(this);

	_links.clear();

	ClassInfo::unregisterObject("Multilink", this);
}

Multilink *Multilink::createInstance() {
	return new Multilink(0);
}

ClassInfo *Multilink::initClassInfo() {
	return new ClassInfo("Multilink", 1, 16, 500, reinterpret_cast<CreateInstanceFunction>(&Multilink::createInstance), reinterpret_cast<PersistCallbackFunction>(&Multilink::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *Multilink::operator new(size_t size) {
	return ClassInfo::allocateDevObject(size, "Multilink", kInstanceKindHeap);
}

void Multilink::serializeFieldsCallback(void *object, Persist *persist, int version) {
	static_cast<Multilink *>(object)->serializeFields(persist, version);
}

void Multilink::serializeFields(Persist *persist, int version) {
	persist->persistList("mLinks", &_links, 1);
}

void Multilink::link(Multilink *other) {
	_links.push_back(other);
	other->_links.push_back(this);
}

void Multilink::unlinkPeer(Multilink *other) {
	removeLink(other);
	other->removeLink(this);
}

void Multilink::onPeerDestroyed(Multilink *other) {
	removeLink(other);
}

void Multilink::removeLink(Multilink *other) {
	for (Common::List<Multilink *>::iterator it = _links.begin(); it != _links.end(); ++it) {
		if (*it == other) {
			_links.erase(it);
			return;
		}
	}

	warning("Multilink::removeLink(): peer is not linked");
}

Observer::Observer() : Multilink() {
	ClassInfo::registerDevObject("Observer", this);
}

Observer::Observer(int dynamicCtor) : Multilink(dynamicCtor) {
	ClassInfo::registerDevObject("Observer", this);
}

Observer::~Observer() {
	ClassInfo::unregisterObject("Observer", this);
}

ClassInfo *Observer::initClassInfo() {
	static const char *const parents[] = {"Multilink"};

	return new ClassInfo("Observer", 1, 36, 500, nullptr, reinterpret_cast<PersistCallbackFunction>(&Observer::serializeFieldsCallback), nullptr, 1, parents);
}

DevObserver::DevObserver() {
	ClassInfo::registerObject("DevObserver", this);
}

DevObserver::~DevObserver() {
	ClassInfo::unregisterObject("DevObserver", this);
}

DevObserver *DevObserver::createInstance() {
	return new DevObserver();
}

void *DevObserver::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "DevObserver", kInstanceKindHeap);
}

ClassInfo *Observer::initDevObserverClassInfo() {
	return new ClassInfo("DevObserver", 1, 1, 500, reinterpret_cast<CreateInstanceFunction>(&DevObserver::createInstance), nullptr, nullptr, 0, nullptr);
}

void *Observer::operator new(size_t size) {
	return ClassInfo::allocateDevObject(size, "Observer", kInstanceKindHeap);
}

void Observer::serializeFieldsCallback(void *object, Persist *persist, int version) {
	static_cast<Observer *>(object)->serializeFields(persist, version);
}

void Observer::serializeFields(Persist *persist, int version) {
	persist->persistVector("mIgnoreChanges", &_ignoreChanges, false);
}

void Observer::addSubject(Subject *other) {
	Multilink::link(other);
}

void Observer::removeSubject(Subject *other) {
	removeLink(other);
	other->removeLink(this);
}

void Observer::onSubjectUpdate(Subject *subject) {
	for (uint32 i = 0; i < _ignoreChanges.size(); i++) {
		if (_ignoreChanges[i] == subject)
			return;
	}

	onSubjectChanged(subject);
}

void Observer::onSubjectDestroyed(Subject *subject) {
}

void Observer::onPeerDestroyed(Multilink *other) {
	onSubjectDestroyed(static_cast<Subject *>(other));
	removeLink(other);
}

Subject::Subject() : Multilink() {
	ClassInfo::registerObject(getRegisteredName(), this);
}

Subject::Subject(int dynamicCtor) : Multilink(dynamicCtor) {
	ClassInfo::registerObject(getRegisteredName(), this);
}

Subject::Subject(const Subject &other) : Multilink(other) {
	ClassInfo::registerObject(getRegisteredName(), this);
}

Subject::~Subject() {
	ClassInfo::unregisterObject(getRegisteredName(), this);
}

const char *Subject::getRegisteredName() {
	return Gk3Engine::isDeveloperMode() ? "Subject" : "DevSubject";
}

Subject *Subject::createInstance() {
	return new Subject(0);
}

ClassInfo *Subject::initClassInfo() {
	static const char *const parents[] = {"Multilink"};

	return new ClassInfo("Subject", 1, 20, 500, reinterpret_cast<CreateInstanceFunction>(&Subject::createInstance), nullptr, nullptr, 1, parents);
}

ClassInfo *Subject::initDevSubjectClassInfo() {
	return new ClassInfo("DevSubject", 1, 1, 500, reinterpret_cast<CreateInstanceFunction>(&Subject::createInstance), nullptr, nullptr, 0, nullptr);
}

void *Subject::operator new(size_t size) {
	return ClassInfo::allocateObject(size, getRegisteredName(), kInstanceKindHeap);
}

void Subject::addObserver(Observer *other) {
	Multilink::link(other);
}

void Subject::removeObserver(Observer *other) {
	removeLink(other);
	other->removeLink(this);
}

void Subject::notifyObservers() {
	for (Common::List<Multilink *>::iterator it = _links.begin(); it != _links.end(); ++it)
		static_cast<Observer *>(*it)->onSubjectUpdate(this);
}

void Subject::onPeerRemoved(Multilink *peer) {
}

void Subject::onPeerDestroyed(Multilink *other) {
	onPeerRemoved(other);
	removeLink(other);
}

} // End of namespace Gk3
