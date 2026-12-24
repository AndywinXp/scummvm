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

#include "gk3/gk3.h"
#include "gk3/anim/anim_sequences.h"
#include "gk3/base/string_tokenizer.h"
#include "gk3/config/config.h"
#include "gk3/events/events.h"
#include "gk3/host/mouse.h"
#include "gk3/interface/app.h"
#include "gk3/interface/auto_wait_suspender.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

Cursor::Cursor() : GMousePainter(), GNotifyTarget(), _maxSize(0, 0), _interval(0), _autoWaitDelay(0), _autoWaiting(false), _waitCount(0), _fadeCursorDelay(0), _showCursorDelay(0), _hideCursorDelay(0), _enableFading(false), _lastPosition(Point::kInvalidCoordinate, Point::kInvalidCoordinate) {
	ClassInfo::registerObject("GMousePainter", this);
	ClassInfo::registerObject("Cursor", this);

	StaticConfig *config = g_engine->getApp()->getStaticConfig();

	config->setSection("Cursor");
	_autoWaitDelay = config->getInt("Auto Wait Delay", 0x2EE);
	_fadeCursorDelay = config->getInt("Fade Cursor Delay", 0x7530);
	_showCursorDelay = config->getInt("Show Cursor Time", 0xFA);
	_hideCursorDelay = config->getInt("Hide Cursor Time", 0x3E8);

	if (_autoWaitDelay > 0) {
		_autoWaitTimer.setUseTime(2);
		_autoWaitTimer.enable();
		_autoWaitTimer.setPeriod(_autoWaitDelay);
		_autoWaitTimer.getLocalNotify()->setTarget(getHandle());
		_autoWaitTimer.getLocalNotify()->setCode(0);
		_autoWaitTimer.start();
	}

	_fadeTimer.setUseTime(2);
	_fadeTimer.enable();
	_fadeTimer.setPeriod(_fadeCursorDelay);
	_fadeTimer.getLocalNotify()->setTarget(getHandle());
	_fadeTimer.getLocalNotify()->setCode(1);
	_fader.setUseSystemTime(true);
	_fader.setControl(&_fakeControl);

	CursorMgr *cursorMgr = g_engine->getApp()->getCursorMgr();

	_waitSpec = *cursorMgr->getSpec(CursorMgr::sWaitSpecName, 1);
	_waitSpec._sequence->lock();
	setNormalSpec(cursorMgr->getSpec(nullptr, 1));

	const int32 defaultSize[2] = { 40, 40 };
	int32 size[2];

	config->getSize(size, "Max Cursor Size", defaultSize);
	_maxSize.x = size[0];
	_maxSize.y = size[1];

	int32 frameRate = config->getInt("Minimum Frame Rate", 0x1E);
	if (frameRate)
		frameRate = 1000 / frameRate;

	_interval = frameRate;
	GMouse::instance().init(&_maxSize, _interval);
}

Cursor::Cursor(int dynamicCtor) : GMousePainter(dynamicCtor), GNotifyTarget(dynamicCtor), _maxSize(0, 0), _interval(0), _sequencer(dynamicCtor), _normalSpec(dynamicCtor), _waitSpec(dynamicCtor), _autoWaitDelay(0), _autoWaiting(false), _autoWaitTimer(dynamicCtor), _waitCount(0), _fadeCursorDelay(0), _showCursorDelay(0), _hideCursorDelay(0), _enableFading(false), _fadeTimer(dynamicCtor), _fader(dynamicCtor), _fakeControl(dynamicCtor), _lastPosition(Point::kInvalidCoordinate, Point::kInvalidCoordinate) {
	ClassInfo::registerObject("GMousePainter", this);
	ClassInfo::registerObject("Cursor", this);
}

Cursor::~Cursor() {
	ClassInfo::unregisterObject("Cursor", this);
	ClassInfo::unregisterObject("GMousePainter", this);
	GMouse::instance().shutdown();
}

void *Cursor::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Cursor", kInstanceKindHeap);
}

void Cursor::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *Cursor::initClassInfo() {
	static const char *const parents[] = {"GMousePainter", "GNotifyTarget"};

	return new ClassInfo("Cursor", 1, 444, 1000, reinterpret_cast<CreateInstanceFunction>(&Cursor::createInstance), reinterpret_cast<PersistCallbackFunction>(&Cursor::serializeFieldsCallback), nullptr, 2, parents);
}

Cursor *Cursor::createInstance() {
	return new Cursor(0);
}

void Cursor::serializeFieldsCallback(Cursor *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Cursor::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const int32 defaultPoint[2] = { 0, 0 };
	const bool defaultFalse = false;

	Persist::persistPointOrBytes(persist, "mMaxSize", &_maxSize.x, defaultPoint);

	if (g_engine->isChineseBuild())
		Persist::persistValue(persist, "mInterval", &_interval);
	else
		Persist::persistValue(persist, "mInterval", &_interval, &defaultZero);

	persist->comment("member: type=%s, owner type=%s", "AnimSequencer", "Cursor");
	persist->comment("member: type=%s, owner type=%s", "CursorSpec", "Cursor");
	persist->comment("member: type=%s, owner type=%s", "CursorSpec", "Cursor");
	Persist::persistValue(persist, "mAutoWaitDelay", &_autoWaitDelay, &defaultZero);
	Persist::persistBool(persist, "mAutoWaiting", &_autoWaiting, &defaultFalse);
	persist->comment("member: type=%s, owner type=%s", "LocalTimer", "Cursor");
	Persist::persistValue(persist, "mWaitCount", &_waitCount, &defaultZero);
	Persist::persistValue(persist, "mFadeCursorDelay", &_fadeCursorDelay);
	Persist::persistValue(persist, "mShowCursorDelay", &_showCursorDelay);
	Persist::persistValue(persist, "mHideCursorDelay", &_hideCursorDelay);
	Persist::persistBool(persist, "mEnableFading", &_enableFading);
	persist->comment("member: type=%s, owner type=%s", "LocalTimer", "Cursor");
	persist->comment("member: type=%s, owner type=%s", "AlphaFader", "Cursor");
	persist->comment("member: type=%s, owner type=%s", "FakeControl", "Cursor");
	Persist::persistPointWithDefault(persist, "mLastPosition", &_lastPosition.x);

	if (!persist->isSaving())
		GMouse::instance().init(&_maxSize, _interval);

	if (!g_engine->isChineseBuild()) {
		int32 showCount = GMouse::instance().getShowCount();

		Persist::persistValue(persist, "mouseShowCount", &showCount, &defaultZero);
		GMouse::instance().setShowCount(showCount);
	}
}

void Cursor::setFadingEnabled(bool enable) {
	if (_enableFading != enable) {
		_enableFading = enable;

		if (!enable) {
			_fadeTimer.stop();
			_fader.show(true);
		}
	}
}

void Cursor::restartFadeTimer() {
	if (_enableFading) {
		_fader.show(false);
		_fadeTimer.restart();
	}
}

void Cursor::restartAutoWait() {
	if (_autoWaitDelay > 0) {
		if (_autoWaiting) {
			popWait();
			_autoWaiting = false;
		}

		_autoWaitTimer.restart();
	}
}

void Cursor::setNormalSpec(CursorSpec *spec) {
	if (_normalSpec._sequence)
		_normalSpec._sequence->unlock();

	_normalSpec = *spec;
	_normalSpec._sequence->lock();

	if (_waitCount < 1)
		applySpec(&_normalSpec);
}

Rect Cursor::getCurrentBounds() {
	Point position;

	g_engine->getMousePosition(&position);
	return getRect(&position);
}

void Cursor::pushWait() {
	if (++_waitCount == 1)
		applySpec(&_waitSpec);
}

void Cursor::popWait() {
	if (_waitCount-- == 1)
		applySpec(&_normalSpec);
}

Rect Cursor::getRect(const Point *position) {
	Point size;

	_sequencer.getSequence()->getCelSize(&size, _sequencer.getCurrentFrame());

	int32 left = position->x - _hotSpot.x;
	int32 top = position->y - _hotSpot.y;
	return Rect(left, top, left + size.x, top + size.y);
}

void Cursor::draw(int surface, const Point *position) {
	Point origin(position->x - _hotSpot.x, position->y - _hotSpot.y);

	_sequencer.getSequence()->draw(surface, &origin, 0, _sequencer.getCurrentFrame(), &_blitFx);
}

void Cursor::invalidateInterface(int visible) {
	if (Gk3Engine::hasInterfaceMgr()) {
		InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

		interfaceMgr->_lastToolTip = nullptr;
		interfaceMgr->_toolTipDirty = true;
	}
}

void Cursor::paintHook4() {
	GMousePainter::paintHook4();
	update();
}

void Cursor::paintHook5() {
	GMousePainter::paintHook5();
	update();
}

void Cursor::onNotifyTarget(int code) {
	if (code) {
		if (code == 1) {
			if ((g_engine->getButtonAndModifierState(1) & 7) != 0)
				restartFadeTimer();
			else
				_fader.hide(false);
		}
	} else if (!_autoWaiting) {
		_autoWaiting = true;
		pushWait();
	}
}

void Cursor::update() {
	if (GMouse::instance().getShowCount() > 0) {
		int32 now = (int32)g_engine->getSystemTime();
		RefPtr<InterfaceEvent> event = CursorTimeEvent::create(1028, now);

		_sequencer.dispatchEvent(event);
		_autoWaitTimer.dispatchEvent(event);

		if (_enableFading) {
			_fader.update(now);

			if (_fadeTimer.isRunning())
				_fadeTimer.dispatchEvent(event);
			else
				_fadeTimer.start();
		}

		const BlitFx *blitFx;

		if (_enableFading && (_fader.getState() == 1 || _fader.getState() == 2))
			blitFx = _fader.getBlitFx();
		else
			blitFx = _sequencer.getSequence()->getBlitFx();

		setBlitFx(blitFx);

		Point position;

		g_engine->getMousePosition(&position);

		if (_lastPosition.x != position.x || _lastPosition.y != position.y) {
			_lastPosition.x = position.x;
			_lastPosition.y = position.y;
			restartFadeTimer();
		}
	}
}

void Cursor::applySpec(CursorSpec *spec) {
	setHotSpot(&spec->_hotSpot);
	setFadingEnabled(spec->_allowFading);
	_sequencer.setSequence(spec->_sequence->clone());
	_fader.setParams(_sequencer.getSequence()->getBlitFx(), _hideCursorDelay, _showCursorDelay);
	restartFadeTimer();
}

void Cursor::enableAutoWait(bool enable) {
	if (_autoWaitDelay > 0) {
		if (enable) {
			_autoWaitTimer.restart();
		} else {
			clearAutoWaiting();
			_autoWaitTimer.stop();
		}
	}
}

void Cursor::clearAutoWaiting() {
	if (_autoWaiting) {
		popWait();
		_autoWaiting = false;
	}

	_autoWaitTimer.restart();
}

const char *const CursorMgr::sPointSpecName = "c_point";
const char *const CursorMgr::sWaitSpecName = "c_wait";

CursorSpecArray::CursorSpecArray() : PtrArray(20) {
}

CursorSpecArray::~CursorSpecArray() {
	if (getOwnsItems())
		deleteAll();
}

void CursorSpecArray::deleteItem(void *item) {
	delete static_cast<CursorSpec *>(item);
}

CursorMgr::CursorMgr() {
	ClassInfo::registerObject("CursorMgr", this);
	setAutoDeleteSpecs();
}

CursorMgr::CursorMgr(int dynamicCtor) {
	ClassInfo::registerObject("CursorMgr", this);
	setAutoDeleteSpecs();
}

CursorMgr::~CursorMgr() {
	ClassInfo::unregisterObject("CursorMgr", this);

	if (_cursorSpecs.getOwnsItems())
		_cursorSpecs.deleteAll();
}

void *CursorMgr::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "CursorMgr", kInstanceKindHeap);
}

void CursorMgr::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *CursorMgr::initClassInfo() {
	return new ClassInfo("CursorMgr", 1, 28, 200, reinterpret_cast<CreateInstanceFunction>(&CursorMgr::createInstance), reinterpret_cast<PersistCallbackFunction>(&CursorMgr::serializeFieldsCallback), nullptr, 0, nullptr);
}

CursorMgr *CursorMgr::createInstance() {
	return new CursorMgr(0);
}

void CursorMgr::serializeFieldsCallback(CursorMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CursorMgr::serializeFields(Persist *persist, int version) {
	persist->persistPtrArray("mCursorSpecs", &_cursorSpecs, false);
}

void CursorMgr::setAutoDeleteSpecs() {
	_cursorSpecs.setOwnsItems(true);
}

CursorSpec *CursorMgr::getSpec(const char *name, int addRef) {
	if (!name || !*name)
		name = sPointSpecName;

	CursorSpec *spec = nullptr;

	for (int32 i = 0; i < _cursorSpecs.getCount(); i++) {
		CursorSpec *item = static_cast<CursorSpec *>(*_cursorSpecs.elementAt(i));
		if (Gk3Engine::stringsEqualIgnoreCase(item->_name.c_str(), name)) {
			spec = item;
			break;
		}
	}

	if (!spec) {
		spec = new CursorSpec(name);
		_cursorSpecs.add(spec);
	}

	if (addRef)
		spec->_sequence->forceLoad();

	return spec;
}

CursorSpec::CursorSpec() : _sequence(nullptr), _hotSpot(0, 0), _allowFading(false) {
	ClassInfo::registerObject("CursorSpec", this);
}

CursorSpec::CursorSpec(const char *name) : _name(name), _sequence(nullptr), _hotSpot(0, 0), _allowFading(false) {
	ClassInfo::registerObject("CursorSpec", this);

	Common::String fileName = _name + ".cur";
	ConfigFile config(fileName.c_str(), _name.c_str());
	if (config.load(true)) {
		delete _sequence;
		_sequence = AnimSequence::createFromData(&config);

		Common::String hotSpot = config.getString("Hotspot", "");
		if (!hotSpot.empty()) {
			if (Gk3Engine::stringsEqualIgnoreCase(hotSpot.c_str(), "Center")) {
				Point size;

				_sequence->getCelSize(&size, 0);
				_hotSpot.x = size.x / 2;
				_hotSpot.y = size.y / 2;
			} else {
				StringTokenizer tokenizer(",", hotSpot.c_str(), false);
				bool ok;
				int32 value;

				tokenizer.getInt(&value, &ok);
				_hotSpot.x = value;
				tokenizer.getInt(&value, &ok);
				_hotSpot.y = value;
			}
		}

		StaticConfig *staticConfig = g_engine->getApp()->getStaticConfig();
		uint32 *cookie = g_engine->getCursorSpecAllowFadingCookie();

		staticConfig->setSectionIfStale(*cookie, "Cursor");

		bool globalFading = staticConfig->getBool(cookie, "Global Fading", false);

		_allowFading = config.getBool("Allow Fading", globalFading);
	} else {
		delete _sequence;
		_sequence = new StripSequence(name, 1, 15);
	}
}

CursorSpec::CursorSpec(int dynamicCtor) : _sequence(nullptr), _hotSpot(0, 0), _allowFading(false) {
	ClassInfo::registerObject("CursorSpec", this);
}

CursorSpec::~CursorSpec() {
	ClassInfo::unregisterObject("CursorSpec", this);
	delete _sequence;
}

void *CursorSpec::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "CursorSpec", kInstanceKindHeap);
}

void CursorSpec::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *CursorSpec::initClassInfo() {
	return new ClassInfo("CursorSpec", 1, 32, 500, reinterpret_cast<CreateInstanceFunction>(&CursorSpec::createInstance), reinterpret_cast<PersistCallbackFunction>(&CursorSpec::serializeFieldsCallback), reinterpret_cast<PersistStaticsFunction>(&CursorSpec::serializeStatics), 0, nullptr);
}

CursorSpec &CursorSpec::operator=(const CursorSpec &other) {
	if (this != &other) {
		AnimSequence *clone = nullptr;

		if (other._sequence)
			clone = other._sequence->clone();

		delete _sequence;
		_sequence = clone;
		_hotSpot.x = other._hotSpot.x;
		_hotSpot.y = other._hotSpot.y;
		_allowFading = other._allowFading;
	}

	return *this;
}

CursorSpec *CursorSpec::createInstance() {
	return new CursorSpec(0);
}

void CursorSpec::serializeFieldsCallback(CursorSpec *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CursorSpec::serializeStatics(Persist *persist) {
	void *value = nullptr;

	Persist::persistTransientPtr(persist, "sAllowFading", &value);

	if (!persist->isSaving())
		*g_engine->getCursorSpecAllowFadingCookie() = 0;
}

void CursorSpec::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	Persist::persistString(persist, "mName", &_name);
	persist->persistInstanceReference("mSequence", (void **)&_sequence, ClassInfo::findByName("AnimSequence"));
	Persist::persistPointWithDefault(persist, "mHotSpot", &_hotSpot.x);
	Persist::persistBool(persist, "mAllowFading", &_allowFading, &defaultFalse);
}

ForceShowCursor::ForceShowCursor() {
	ClassInfo::registerObject("ForceShowCursor", this);
	_oldShowCount = GMouse::instance().getShowCount();
	GMouse::instance().setCursorVisible(true);
}

ForceShowCursor::ForceShowCursor(int dynamicCtor) : _oldShowCount(0) {
	ClassInfo::registerObject("ForceShowCursor", this);
}

ForceShowCursor::~ForceShowCursor() {
	ClassInfo::unregisterObject("ForceShowCursor", this);
	GMouse::instance().setShowCount(_oldShowCount);
}

void *ForceShowCursor::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ForceShowCursor", kInstanceKindHeap);
}

void ForceShowCursor::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *ForceShowCursor::initClassInfo() {
	return new ClassInfo("ForceShowCursor", 1, 4, 500, reinterpret_cast<CreateInstanceFunction>(&ForceShowCursor::createInstance), reinterpret_cast<PersistCallbackFunction>(&ForceShowCursor::serializeFieldsCallback), nullptr, 0, nullptr);
}

ForceShowCursor *ForceShowCursor::createInstance() {
	return new ForceShowCursor(0);
}

void ForceShowCursor::serializeFieldsCallback(ForceShowCursor *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ForceShowCursor::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mOldShowCount", &_oldShowCount, &defaultZero);
}

AutoWaitSuspender::AutoWaitSuspender() {
	int &suspendCount = g_engine->getAutoWaitSuspendCount();

	suspendCount++;
	if (suspendCount == 1)
		Gk3Engine::getInterfaceMgr()->getCursor()->enableAutoWait(false);
}

AutoWaitSuspender::~AutoWaitSuspender() {
	int &suspendCount = g_engine->getAutoWaitSuspendCount();

	suspendCount--;
	if (!suspendCount)
		Gk3Engine::getInterfaceMgr()->getCursor()->enableAutoWait(true);
}

} // End of namespace Gk3
