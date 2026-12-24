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
#include "gk3/anim/anim_sequences.h"
#include "gk3/base/geometry_types.h"
#include "gk3/graphics/font.h"
#include "gk3/host/mouse.h"
#include "gk3/interface/app.h"
#include "gk3/interface/control.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/cycler_control.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/list_controls.h"
#include "gk3/interface/plates.h"
#include "gk3/interface/text_controls.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

const Rect Control::defaultHotSpotRect(0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF);

Control::Control() : _cursor(nullptr), _toolTip(nullptr), _visible(false), _autoInvalidate(true), _rect(defaultHotSpotRect) {
	ClassInfo::registerObject("Control", this);
}

Control::Control(const Rect *rect) : _cursor(nullptr), _toolTip(nullptr), _visible(false), _autoInvalidate(true), _rect(*rect) {
	ClassInfo::registerObject("Control", this);
}

Control::Control(const Control &other) : EventHandler(), _cursor(other._cursor), _toolTip(nullptr), _visible(other._visible), _autoInvalidate(other._autoInvalidate), _rect(other._rect) {
	ClassInfo::registerObject("Control", this);

	if (other._toolTip)
		_toolTip = new ToolTipSpec(*other._toolTip);
}

Control::Control(int dynamicCtor) : EventHandler(dynamicCtor), _cursor(nullptr), _toolTip(nullptr), _visible(false), _autoInvalidate(true), _rect(defaultHotSpotRect) {
	ClassInfo::registerObject("Control", this);
}

Control::~Control() {
	ClassInfo::unregisterObject("Control", this);
	delete _toolTip;

	if (Gk3Engine::hasInterfaceMgr()) {
		InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

		interfaceMgr->releaseMouseCaptureIf(this);
		interfaceMgr->releaseKeyCaptureIf(this);
	}

	if (_autoInvalidate)
		invalidate();
}

ClassInfo *Control::initClassInfo() {
	static const char *const parents[] = {"EventHandler"};

	return new ClassInfo("Control", 2, 44, 500, reinterpret_cast<CreateInstanceFunction>(&Control::createInstance), reinterpret_cast<PersistCallbackFunction>(&Control::serializeFieldsCallback), nullptr, 1, parents);
}

void *Control::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Control", kInstanceKindHeap);
}

void Control::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

Control *Control::createInstance() {
	return new Control(0);
}

void Control::serializeFieldsCallback(Control *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Control::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	persist->persistInstanceReference("mCursor", (void **)&_cursor, ClassInfo::findByName("CursorSpec"));
	persist->persistInstanceReference("mToolTip", (void **)&_toolTip, ClassInfo::findByName("ToolTipSpec"));
	Persist::persistBool(persist, "mVisible", &_visible, &defaultFalse);
	Persist::serializeRect(persist, "mRect", &_rect.left, &Rect::zero.left);
	Persist::persistBool(persist, "mAutoInvalidate", &_autoInvalidate, &defaultFalse);
}

void Control::acquireResources() {
}

void Control::releaseResources() {
}

Control *Control::getControlAt(const Point *point) {
	if (containsPoint(point))
		return this;

	return nullptr;
}

bool Control::containsPoint(const Point *point) {
	if (_visible) {
		if (_rect.left <= point->x && _rect.top <= point->y && point->x < _rect.right && point->y < _rect.bottom)
			return true;
	}

	return false;
}

void Control::invalidate() {
	if (_visible && _rect.left < _rect.right && _rect.top < _rect.bottom)
		g_engine->addDirtyRect(&_rect);
}

void Control::refresh() {
	if (_autoInvalidate)
		invalidate();
}

void Control::draw(int surface, const RectList *clip) {
}

void Control::moveTo(const Point *position) {
	setPosition(position);
}

void Control::setRect(const Rect *rect) {
	if (_rect.left == rect->left && _rect.top == rect->top && _rect.right == rect->right && _rect.bottom == rect->bottom)
		return;

	bool wasVisible = _visible;
	bool unionDirty = false;
	Rect dirty;

	if (wasVisible && _autoInvalidate) {
		if (dirty.intersect(&_rect, rect)) {
			dirty.unite(&_rect, rect);

			if ((dirty.right - dirty.left) * (dirty.bottom - dirty.top) < (_rect.right - _rect.left) * (rect->right - rect->left) + (rect->bottom - rect->top) * (_rect.bottom - _rect.top))
				unionDirty = true;
		}

		if (!unionDirty)
			invalidate();
	}

	Rect oldRect = _rect;

	_rect = *rect;
	onRectChanged(&oldRect, rect);

	if (wasVisible && _autoInvalidate) {
		if (unionDirty) {
			if (_visible && dirty.left < dirty.right && dirty.top < dirty.bottom)
				g_engine->addDirtyRect(&dirty);
		} else {
			invalidate();
		}
	}
}

void Control::setPosition(const Point *position) {
	Rect rect(position->x, position->y, position->x + (_rect.right - _rect.left), position->y + (_rect.bottom - _rect.top));

	setRect(&rect);
}

void Control::setVisible(bool visible) {
	InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

	if (visible) {
		_visible = visible;
		refresh();
	} else {
		refresh();
		_visible = false;
		interfaceMgr->releaseMouseCaptureIf(this);
		interfaceMgr->releaseKeyCaptureIf(this);
	}

	interfaceMgr->invalidateCursorAndToolTip(this);
}

void Control::hide() {
	setVisible(false);
}

CursorSpec *Control::getCursorAt(const Point *point) {
	if (containsPoint(point))
		return _cursor;

	return nullptr;
}

ToolTipSpec *Control::getToolTipAt(const Point *point) {
	if (containsPoint(point))
		return _toolTip;

	return nullptr;
}

void Control::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	if (_visible) {
		InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

		interfaceMgr->_lastToolTip = nullptr;
		interfaceMgr->_cursorDirty = true;
		interfaceMgr->_toolTipDirty = true;
	}
}

void Control::setSize(const Point *size) {
	Rect rect(_rect.left, _rect.top, _rect.left + size->x, _rect.top + size->y);

	setRect(&rect);
}

void Control::centerIn(const Rect *container) {
	int32 containerTop = container->top;
	int32 offsetY = (container->bottom - containerTop) / 2 - (_rect.bottom - _rect.top) / 2;
	Point position(container->left + (container->right - container->left) / 2 - (_rect.right - _rect.left) / 2, containerTop + offsetY);

	moveTo(&position);
}

void Control::moveBy(int32 deltaX, int32 deltaY) {
	Point position(_rect.left + deltaX, deltaY + _rect.top);

	moveTo(&position);
}

bool Control::intersectsClip(const RectList *clip) {
	return clip->intersects(&_rect);
}

void Control::setCursor(CursorSpec *cursor) {
	if (_cursor != cursor) {
		_cursor = cursor;

		if (_visible)
			g_engine->getApp()->getInterfaceMgr()->_cursorDirty = true;
	}
}

ToolTipSpec *Control::getToolTipSpec() {
	if (!_toolTip)
		_toolTip = new ToolTipSpec();

	return _toolTip;
}

void Control::invalidateToolTip() {
	if (_visible) {
		InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

		interfaceMgr->_lastToolTip = nullptr;
		interfaceMgr->_toolTipDirty = true;
	}
}

void Control::clearToolTip() {
	delete _toolTip;
	_toolTip = nullptr;
	invalidateToolTip();
}

void Control::setToolTipText(const char *text) {
	if (Gk3Engine::stringsDiffer(getToolTipSpec()->_text.c_str(), text, Gk3Engine::kNoStringLimit)) {
		getToolTipSpec()->_text = text;
		invalidateToolTip();
	}
}

void Control::setToolTipExtraText(const char *text) {
	if (Gk3Engine::stringsDiffer(getToolTipSpec()->_extraText.c_str(), text, Gk3Engine::kNoStringLimit)) {
		getToolTipSpec()->_extraText = text;
		invalidateToolTip();
	}
}

void Control::setCursorByName(const char *name) {
	setCursor(g_engine->getApp()->getCursorMgr()->getSpec(name, 0));
}

void Control::setToolTipFromConfig(const char *key) {
	Common::String text = g_engine->getMappedString("ToolTips", key, true);

	setToolTipText(text.c_str());
}

ControlList::~ControlList() {
}

FakeControl::FakeControl() : Control() {
	ClassInfo::registerObject("FakeControl", this);

	Rect rect(0, 0, 1, 1);

	Control::setRect(&rect);
	BroadcastTarget::enable();

	if (GMouse::instance().getShowCount() > 0) {
		Control::setVisible(true);
		GMouse::instance().showCursor(true);
	}
}

FakeControl::FakeControl(int dynamicCtor) : Control(dynamicCtor) {
	ClassInfo::registerObject("FakeControl", this);
}

FakeControl::~FakeControl() {
	ClassInfo::unregisterObject("FakeControl", this);
}

ClassInfo *FakeControl::initClassInfo() {
	static const char *const parents[] = {"Control"};

	return new ClassInfo("FakeControl", 1, 44, 500, reinterpret_cast<CreateInstanceFunction>(&FakeControl::createInstance), nullptr, nullptr, 1, parents);
}

void *FakeControl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "FakeControl", kInstanceKindHeap);
}

void FakeControl::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

FakeControl *FakeControl::createInstance() {
	return new FakeControl(0);
}

void FakeControl::setVisible(bool visible) {
	Control::setVisible(visible);
	GMouse::instance().showCursor(visible);
}

void FakeControl::invalidate() {
}

ColorControl::ColorControl(uint32 color, float darkness) : Control(), _color(color), _darkness(darkness) {
	ClassInfo::registerObject("ColorControl", this);
}

ColorControl::ColorControl(const Rect *rect, uint32 color, float darkness) : Control(rect), _color(color), _darkness(darkness) {
	ClassInfo::registerObject("ColorControl", this);
}

ColorControl::ColorControl(int dynamicCtor) : Control(dynamicCtor), _color(0), _darkness(0.0f) {
	ClassInfo::registerObject("ColorControl", this);
}

ColorControl::~ColorControl() {
	ClassInfo::unregisterObject("ColorControl", this);
}

ClassInfo *ColorControl::initClassInfo() {
	static const char *const parents[] = {"Control"};

	return new ClassInfo("ColorControl", 2, 52, 500, reinterpret_cast<CreateInstanceFunction>(&ColorControl::createInstance), reinterpret_cast<PersistCallbackFunction>(&ColorControl::serializeFieldsCallback), nullptr, 1, parents);
}

void *ColorControl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ColorControl", kInstanceKindHeap);
}

void ColorControl::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ColorControl *ColorControl::createInstance() {
	return new ColorControl(0);
}

void ColorControl::serializeFieldsCallback(ColorControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ColorControl::serializeFields(Persist *persist, int version) {
	const uint32 defaultColor = 0;
	const float defaultDarkness = 0.0f;

	Persist::persistHexValue(persist, "mColor", &_color, &defaultColor);
	Persist::persistValue(persist, "mOpacity", &_darkness, &defaultDarkness);
}

void ColorControl::draw(int surface, const RectList *clip) {
	if (_visible) {
		RectList clipped;
		if (clip->clip(&_rect, &clipped)) {
			for (uint32 i = 0; i < clipped.getCount(); i++)
				g_engine->fillSpriteRectFactor(surface, _color, &clipped.getRect(i), _darkness);
		}

		clipped.clear();
	}
}

uint32 ColorControl::getColor() {
	return _color;
}

float ColorControl::getDarkness() {
	return _darkness;
}

AnimatedControl::AnimatedControl(int dynamicCtor) : Control(dynamicCtor), _sequence(nullptr), _useBlitFx(false), _currentFrame(0), _nextUpdate(0) {
	ClassInfo::registerObject("AnimatedControl", this);
}

AnimatedControl::~AnimatedControl() {
	ClassInfo::unregisterObject("AnimatedControl", this);
	delete _sequence;
}

ClassInfo *AnimatedControl::initClassInfo() {
	static const char *const parents[] = {"Control"};

	return new ClassInfo("AnimatedControl", 1, 80, 500, reinterpret_cast<CreateInstanceFunction>(&AnimatedControl::createInstance), reinterpret_cast<PersistCallbackFunction>(&AnimatedControl::serializeFieldsCallback), nullptr, 1, parents);
}

void *AnimatedControl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "AnimatedControl", kInstanceKindHeap);
}

void AnimatedControl::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

AnimatedControl *AnimatedControl::createInstance() {
	return new AnimatedControl(0);
}

void AnimatedControl::serializeFieldsCallback(AnimatedControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AnimatedControl::serializeFields(Persist *persist, int version) {
	const BlitFx defaultBlitFx;
	const bool defaultFalse = false;
	const int32 defaultZero = 0;
	const uint32 defaultZeroUnsigned = 0;

	persist->persistInstanceReference("mSequence", (void **)&_sequence, ClassInfo::findByName("AnimSequence"));
	Persist::persistBlitFx(persist, "mBlitFx", &_blitFx, &defaultBlitFx);
	Persist::persistBool(persist, "mUseBlitFx", &_useBlitFx, &defaultFalse);
	Persist::persistValue(persist, "mCurrentFrame", &_currentFrame, &defaultZero);
	Persist::persistValue(persist, "mNextUpdate", &_nextUpdate, &defaultZeroUnsigned);
}

void AnimatedControl::setSequenceAt(const Point *position, AnimSequence *sequence) {
	_currentFrame = 0;
	_nextUpdate = 0;

	AnimSequence *copy = sequence->clone();
	if (_sequence != copy)
		delete _sequence;

	_sequence = copy;

	Rect rect(position->x, position->y, position->x + 1, position->y + 1);

	setRect(&rect);
	applyFrameSize();
}

bool AnimatedControl::isPixelOpaque(const Point *point) {
	if (!_visible)
		return false;

	if (!_sequence) {
		warning("AnimatedControl::isPixelOpaque(): there is no sequence");
		return false;
	}

	Point local(point->x - _rect.left, point->y - _rect.top);
	return _sequence->hitTest(&local, _currentFrame);
}

void AnimatedControl::draw(int surface, const RectList *clip) {
	if (_visible && _sequence) {
		if (intersectsClip(clip)) {
			Point origin(_rect.left, _rect.top);
			const BlitFx *fx = nullptr;

			if (_useBlitFx)
				fx = &_blitFx;

			_sequence->draw(surface, &origin, clip, _currentFrame, fx);
		}
	}
}

void AnimatedControl::update(uint32 now) {
	if (_visible && _sequence && _nextUpdate <= now) {
		if (_sequence->getFrameRate() == 0) {
			warning("AnimatedControl::update(): the frame rate is zero");
			return;
		}

		uint32 next = _nextUpdate + 1000 / _sequence->getFrameRate();
		if (next < now)
			next = now;

		_nextUpdate = next;

		if (_sequence->getFrameCount() > 1) {
			_currentFrame++;
			if (_currentFrame >= _sequence->getFrameCount())
				_currentFrame = 0;

			applyFrameSize();
		}
	}
}

void AnimatedControl::applyFrameSize() {
	Point size;

	_sequence->getCelSize(&size, _currentFrame);
	setSize(&size);
	invalidate();
}

CyclerControl::CyclerControl() : Control(), _sequence(nullptr), _notify(), _currentFrame(0), _nextUpdate(0), _cycle(0), _cycling(false), _looping(false), _forwardCycle(true) {
	ClassInfo::registerObject("CyclerControl", this);
	_notify.setTarget(0);
	_notify.setCode(0);
}

CyclerControl::CyclerControl(const Point *position, AnimSequence *sequence, int mode) : Control(), _sequence(nullptr), _notify(), _currentFrame(0), _nextUpdate(0), _cycle(0), _cycling(false), _looping(false), _forwardCycle(true) {
	ClassInfo::registerObject("CyclerControl", this);
	_notify.setTarget(0);
	_notify.setCode(0);
	setup(position, sequence, mode);
}

CyclerControl::CyclerControl(int dynamicCtor) : Control(dynamicCtor), _sequence(nullptr), _notify(), _currentFrame(0), _nextUpdate(0), _cycle(0), _cycling(false), _looping(false), _forwardCycle(false) {
	ClassInfo::registerObject("CyclerControl", this);
	_notify.setTarget(0);
	_notify.setCode(0);
}

CyclerControl::~CyclerControl() {
	ClassInfo::unregisterObject("CyclerControl", this);
	delete _sequence;
}

ClassInfo *CyclerControl::initClassInfo() {
	static const char *const parents[] = {"Control"};

	return new ClassInfo("CyclerControl", 1, 72, 500, reinterpret_cast<CreateInstanceFunction>(&CyclerControl::createInstance), reinterpret_cast<PersistCallbackFunction>(&CyclerControl::serializeFieldsCallback), nullptr, 1, parents);
}

void *CyclerControl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "CyclerControl", kInstanceKindHeap);
}

void CyclerControl::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

CyclerControl *CyclerControl::createInstance() {
	return new CyclerControl(0);
}

void CyclerControl::serializeFieldsCallback(CyclerControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CyclerControl::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const uint32 defaultZeroUnsigned = 0;
	const int defaultCycleMode = 0;
	const bool defaultFalse = false;

	persist->persistInstanceReference("mSequence", (void **)&_sequence, ClassInfo::findByName("AnimSequence"));
	_notify.persistWithoutAutoSend(persist, "mNotify");
	Persist::persistValue(persist, "mCurrentFrame", &_currentFrame, &defaultZero);
	Persist::persistValue(persist, "mNextUpdate", &_nextUpdate, &defaultZeroUnsigned);
	persist->persistCycleModeText("mCycle", &_cycle, &defaultCycleMode);
	Persist::persistBool(persist, "mbCycling", &_cycling, &defaultFalse);
	Persist::persistBool(persist, "mbLooping", &_looping, &defaultFalse);
	Persist::persistBool(persist, "mForwardCycle", &_forwardCycle, &defaultFalse);
}

void CyclerControl::setPosition(const Point *position) {
	setOrigin(position);
	updateSize();
}

void CyclerControl::setup(const Point *position, AnimSequence *sequence, int mode) {
	setOrigin(position);
	setSequence(sequence);
	setCycleMode(mode);
	updateSize();
}

bool CyclerControl::isPixelOpaque(const Point *point) {
	if (!_visible)
		return false;

	if (!_sequence) {
		warning("CyclerControl::isPixelOpaque(): there is no sequence");
		return false;
	}

	Point local(point->x - _rect.left, point->y - _rect.top);
	return _sequence->hitTest(&local, _currentFrame);
}

void CyclerControl::acquireResources() {
	if (_sequence)
		_sequence->forceLoad();
}

void CyclerControl::start(const Notify *notify) {
	if (_sequence) {
		int32 count = _sequence->getFrameCount();
		if (count > 1) {
			if (notify) {
				_notify.setTarget(notify->getTarget());
				_notify.setCode(notify->getCode());
			} else {
				_notify.setTarget(0);
				_notify.setCode(0);
			}

			_cycling = true;
			_looping = false;
		} else if (Gk3Engine::isDeveloperMode()) {
			warning("CyclerControl::start(): Trying to play %d frame cycler.", count);
		}
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("CyclerControl::start(): No sequence specified to Start().");
	}
}

void CyclerControl::loop() {
	if (_sequence) {
		_notify.setTarget(0);
		_notify.setCode(0);

		int32 count = _sequence->getFrameCount();
		if (count > 1) {
			_cycling = true;
			_looping = true;
		} else if (Gk3Engine::isDeveloperMode()) {
			warning("CyclerControl::loop(): Trying to loop a %d frame cycler.", count);
		}
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("CyclerControl::loop(): No sequence specified to Loop().");
	}
}

void CyclerControl::stop(bool keepNotify) {
	if (_cycling) {
		updateSize();
		_cycling = false;
		_looping = false;

		if (!keepNotify) {
			_notify.setTarget(0);
			_notify.setCode(0);
		}

		g_engine->postNotify(&_notify);
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("CyclerControl::stop(): No sequence specified to Stop().");
	}
}

void CyclerControl::setFrame(int32 frame) {
	if (_sequence) {
		int32 lastFrame = _sequence->getFrameCount() - 1;

		if (frame < 0 || frame > lastFrame) {
			if (Gk3Engine::isDeveloperMode())
				warning("CyclerControl::setFrame(): Frame %d out out of bounds (0-%d).", frame, lastFrame);
		} else {
			_currentFrame = frame;
			updateSize();
		}
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("CyclerControl::setFrame(): No sequence specified to SetFrame().");
	}
}

void CyclerControl::setOrigin(const Point *position) {
	Rect rect(position->x, position->y, position->x + 1, position->y + 1);

	setRect(&rect);
}

void CyclerControl::setSequence(AnimSequence *sequence) {
	_currentFrame = 0;
	_nextUpdate = 0;

	if (!sequence) {
		warning("CyclerControl::setSequence(): the sequence is null");
		return;
	}

	AnimSequence *copy = sequence->clone();

	delete _sequence;
	_sequence = copy;
}

void CyclerControl::setCycleMode(int mode) {
	_cycle = mode;
	_forwardCycle = mode != 1;

	if (mode == 1 && _sequence)
		_currentFrame = _sequence->getFrameCount() - 1;
	else
		_currentFrame = 0;
}

void CyclerControl::draw(int surface, const RectList *clip) {
	if (_visible && _sequence) {
		if (intersectsClip(clip)) {
			Point position(_rect.left, _rect.top);

			_sequence->draw(surface, &position, clip, _currentFrame, nullptr);
		}
	}
}

void CyclerControl::update(uint32 now) {
	if (!_sequence)
		return;

	int32 frames = _sequence->getFrameCount();
	if (frames > 1 && _cycling && _visible && _nextUpdate <= now) {
		int32 steps = 0;

		if (g_engine->isChineseBuild()) {
			int32 frameRate = _sequence->getFrameRate();
			if (frameRate == 0) {
				warning("CyclerControl::update(): the frame rate is zero");
				return;
			}

			uint32 next = _nextUpdate + 1000 / frameRate;

			if (next < now)
				next = now;

			_nextUpdate = next;
			steps = 1;
		} else {
			if (!_currentFrame)
				_nextUpdate = now;

			if (_nextUpdate <= now) {
				int32 frameRate = _sequence->getFrameRate();
				if (frameRate == 0) {
					warning("CyclerControl::update(): the frame rate is zero");
					return;
				}

				do {
					steps++;
					_nextUpdate += 1000 / frameRate;
				} while (_nextUpdate <= now);
			}
		}

		for (int32 step = 0; step < steps; step++) {
			if (_forwardCycle) {
				if (++_currentFrame > frames - 1) {
					if (_cycle == 2) {
						_forwardCycle = false;
						_currentFrame = frames - 2;
					} else if (!_looping) {
						_currentFrame = frames - 1;
						_cycling = false;
						g_engine->postNotify(&_notify);
						break;
					} else {
						_currentFrame = 0;
					}
				}
			} else if (--_currentFrame < 0) {
				if (_cycle == 2) {
					_currentFrame = 1;
					_forwardCycle = true;
				} else {
					_currentFrame = frames - 1;
				}

				if (!_looping) {
					_cycling = false;
					g_engine->postNotify(&_notify);
					break;
				}
			}
		}

		updateSize();
	}
}

void CyclerControl::updateSize() {
	if (_sequence) {
		Point size;

		_sequence->getCelSize(&size, _currentFrame);
		setSize(&size);

		if (_visible)
			invalidate();
	}
}

FadingTextControl::FadingTextControl() : TextControl(), _fadeTime(0), _timeLeft(0), _lastUpdate(0), _backColor(0), _backOpacity(0.0f) {
	ClassInfo::registerObject("FadingTextControl", this);
}

FadingTextControl::FadingTextControl(int dynamicCtor) : TextControl(dynamicCtor), _fadeTime(0), _timeLeft(0), _lastUpdate(0), _backColor(0), _backOpacity(0.0f) {
	ClassInfo::registerObject("FadingTextControl", this);
}

FadingTextControl::~FadingTextControl() {
	ClassInfo::unregisterObject("FadingTextControl", this);
}

ClassInfo *FadingTextControl::initClassInfo() {
	static const char *const parents[] = {"TextControl"};

	return new ClassInfo("FadingTextControl", 1, 140, 500, reinterpret_cast<CreateInstanceFunction>(&FadingTextControl::createInstance), reinterpret_cast<PersistCallbackFunction>(&FadingTextControl::serializeFieldsCallback), nullptr, 1, parents);
}

void *FadingTextControl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "FadingTextControl", kInstanceKindHeap);
}

void FadingTextControl::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

FadingTextControl *FadingTextControl::createInstance() {
	return new FadingTextControl(0);
}

void FadingTextControl::serializeFieldsCallback(FadingTextControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void FadingTextControl::serializeFields(Persist *persist, int version) {
	const BlitFx defaultBlitFx;
	const uint32 defaultZeroUnsigned = 0;
	const float defaultZeroFloat = 0.0f;

	Persist::persistBlitFx(persist, "blitFx", &_blitFx, &defaultBlitFx);
	Persist::persistValue(persist, "fadeTime", &_fadeTime, &defaultZeroUnsigned);
	Persist::persistValue(persist, "timeLeft", &_timeLeft, &defaultZeroUnsigned);
	Persist::persistValue(persist, "lastUpdate", &_lastUpdate, &defaultZeroUnsigned);
	_notify.persistWithoutAutoSend(persist, "mNotify");
	Persist::persistHexValue(persist, "mBackColor", &_backColor, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mBackOpacity", &_backOpacity, &defaultZeroFloat);
}

void FadingTextControl::startFade(uint32 fadeTime, const Notify *notify) {
	_fadeTime = fadeTime;
	_timeLeft = fadeTime;

	if (notify) {
		_notify.setTarget(notify->getTarget());
		_notify.setCode(notify->getCode());
	} else {
		_notify.setTarget(0);
		_notify.setCode(0);
	}

	_blitFx.function = 1;
	_blitFx.srcOpacity = 1.0f;
	_blitFx.dstOpacity = 0.0f;
}

void FadingTextControl::stopFade() {
	float sourceOpacity = _blitFx.srcOpacity;

	_timeLeft = 0;
	_lastUpdate = 0;
	_fadeTime = 0;
	_blitFx.function = 0;

	if (sourceOpacity > 0.0f)
		_backOpacity = _backOpacity / _blitFx.srcOpacity;

	_blitFx.srcOpacity = 1.0f;
	_blitFx.dstOpacity = 1.0f;
}

void FadingTextControl::update(uint32 now) {
	if (!_fadeTime)
		return;

	if (!_lastUpdate) {
		_lastUpdate = now;
		return;
	}

	uint32 elapsed = now - _lastUpdate;
	if (elapsed < _timeLeft) {
		if (_blitFx.srcOpacity > 0.0f)
			_backOpacity = _backOpacity / _blitFx.srcOpacity;

		uint32 remaining = _timeLeft - elapsed;
		double fraction;

		_timeLeft = remaining;
		fraction = (double)remaining / (double)(int32)_fadeTime;
		_blitFx.srcOpacity = fraction;
		_blitFx.dstOpacity = 1.0 - fraction;
		_backOpacity = fraction * _backOpacity;
	} else {
		_timeLeft = 0;
		_backOpacity = 0.0f;
		_lastUpdate = 0;
		_fadeTime = 0;
		_blitFx.srcOpacity = 0.0f;
		_blitFx.dstOpacity = 1.0f;
		g_engine->postNotify(&_notify);
	}

	_lastUpdate = now;
	refresh();
}

void FadingTextControl::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	const char *text = _text.c_str();
	int32 fitLength = getFittingLength(text, -1);
	if (fitLength <= 0)
		return;

	Rect rect = _rect;
	Point position(rect.left + _borderWidth, rect.top);
	RectList clipped;
	if (clip->clip(&rect, &clipped)) {
		for (uint32 i = 0; i < clipped.getCount(); i++) {
			g_engine->fillSpriteRectFactor(surface, _backColor, &clipped.getRect(i), _backOpacity);
			if (g_engine->isChineseBuild()) {
				g_engine->setTextShadow(true);
				_font->drawString(surface, &position, 4, text, fitLength, nullptr, &_blitFx);
				g_engine->setTextShadow(false);
			} else {
				_font->drawString(surface, &position, 4, text, fitLength, &clipped.getRect(i), &_blitFx);
			}
		}
	}

	clipped.clear();
}

BackgroundControl::BackgroundControl(const Rect *rect) : Control(rect), _image(0), _offset(0, 0), _borderColor(0), _tileX(0), _tileY(0), _extraRight(0), _extraBottom(0), _calcImage(0), _calcOffset(0, 0), _calcTileX(0), _calcTileY(0), _tiledRect(0, 0, 0, 0), _tileSize(0, 0), _leftBorder(0, 0, 0, 0), _topBorder(0, 0, 0, 0), _rightBorder(0, 0, 0, 0), _bottomBorder(0, 0, 0, 0) {
	ClassInfo::registerObject("BackgroundControl", this);
	recalcTiling();
}

BackgroundControl::BackgroundControl(const BackgroundControl &other) : Control(other), _image(other._image), _offset(other._offset), _borderColor(other._borderColor), _tileX(other._tileX), _tileY(other._tileY), _extraRight(other._extraRight), _extraBottom(other._extraBottom), _calcImage(other._calcImage), _calcOffset(other._calcOffset), _calcTileX(other._calcTileX), _calcTileY(other._calcTileY), _tiledRect(other._tiledRect), _tileSize(other._tileSize), _leftBorder(other._leftBorder), _topBorder(other._topBorder), _rightBorder(other._rightBorder), _bottomBorder(other._bottomBorder) {
	ClassInfo::registerObject("BackgroundControl", this);
}

BackgroundControl::BackgroundControl(int dynamicCtor) : Control(dynamicCtor), _image(0), _offset(0, 0), _borderColor(0), _tileX(0), _tileY(0), _extraRight(0), _extraBottom(0), _calcImage(0), _calcOffset(0, 0), _calcTileX(0), _calcTileY(0), _tiledRect(0, 0, 0, 0), _tileSize(0, 0), _leftBorder(0, 0, 0, 0), _topBorder(0, 0, 0, 0), _rightBorder(0, 0, 0, 0), _bottomBorder(0, 0, 0, 0) {
	ClassInfo::registerObject("BackgroundControl", this);
}

BackgroundControl::~BackgroundControl() {
	ClassInfo::unregisterObject("BackgroundControl", this);
}

ClassInfo *BackgroundControl::initClassInfo() {
	static const char *const parents[] = {"Control"};

	return new ClassInfo("BackgroundControl", 1, 184, 500, reinterpret_cast<CreateInstanceFunction>(&BackgroundControl::createInstance), reinterpret_cast<PersistCallbackFunction>(&BackgroundControl::serializeFieldsCallback), nullptr, 1, parents);
}

void *BackgroundControl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "BackgroundControl", kInstanceKindHeap);
}

void BackgroundControl::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

BackgroundControl *BackgroundControl::createInstance() {
	return new BackgroundControl(0);
}

void BackgroundControl::serializeFieldsCallback(BackgroundControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void BackgroundControl::serializeFields(Persist *persist, int version) {
	const int defaultSpriteHandle = 0;
	const int32 defaultZeroInt = 0;
	const int32 defaultPoint[2] = { 0, 0 };

	persist->persistSpriteHandle("mImage", &_image, &defaultSpriteHandle);
	Persist::persistPointWithDefault(persist, "mOffset", &_offset.x);
	Persist::persistValue(persist, "mBorderColor", &_borderColor);
	Persist::persistValue(persist, "mTileX", &_tileX);
	Persist::persistValue(persist, "mTileY", &_tileY);
	Persist::persistValue(persist, "mExtraRight", &_extraRight);
	Persist::persistValue(persist, "mExtraBottom", &_extraBottom);
	persist->persistSpriteHandle("mCalcImage", &_calcImage, &defaultSpriteHandle);
	Persist::persistPointWithDefault(persist, "mCalcOffset", &_calcOffset.x);
	Persist::persistValue(persist, "mCalcTileX", &_calcTileX, &defaultZeroInt);
	Persist::persistValue(persist, "mCalcTileY", &_calcTileY, &defaultZeroInt);
	Persist::serializeRect(persist, "mTiledRect", &_tiledRect.left, &Rect::zero.left);
	Persist::persistPointOrBytes(persist, "mTileSize", &_tileSize.x, defaultPoint);
	Persist::serializeRect(persist, "mLeftBorder", &_leftBorder.left, &Rect::zero.left);
	Persist::serializeRect(persist, "mTopBorder", &_topBorder.left, &Rect::zero.left);
	Persist::serializeRect(persist, "mRightBorder", &_rightBorder.left, &Rect::zero.left);
	Persist::serializeRect(persist, "mBottomBorder", &_bottomBorder.left, &Rect::zero.left);
}

void BackgroundControl::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	recalcTiling();
}

void BackgroundControl::releaseResources() {
	if (_image)
		g_engine->unloadSpriteIfUnused(_image);
}

void BackgroundControl::setBackground(int image, const Point *offset, uint32 borderColor, int32 tileX, int32 tileY) {
	_image = image;
	_offset = *offset;
	_borderColor = borderColor;
	_tileX = tileX;
	_tileY = tileY;
	recalcTiling();
}

void BackgroundControl::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	int32 left = _rect.left;
	int32 top = _rect.top;
	Rect bounds = _rect;
	RectList clipped;
	if (clip->clip(&bounds, &clipped)) {
		for (uint32 i = 0; i < clipped.getCount(); i++) {
			const Rect &current = clipped.getRect(i);
			Rect border = _leftBorder;
			Rect part;

			border.offset(left, top);

			if (part.intersect(&current, &border))
				g_engine->fillRects(_borderColor, &part, 1);

			border = _topBorder;
			border.offset(left, top);

			if (part.intersect(&current, &border))
				g_engine->fillRects(_borderColor, &part, 1);

			border = _rightBorder;
			border.offset(left, top);

			if (part.intersect(&current, &border))
				g_engine->fillRects(_borderColor, &part, 1);

			border = _bottomBorder;
			border.offset(left, top);

			if (part.intersect(&current, &border))
				g_engine->fillRects(_borderColor, &part, 1);

			if (_calcImage) {
				Rect tiled = _tiledRect;

				tiled.offset(left, top);

				if (part.intersect(&current, &tiled)) {
					int32 shiftX = left + _calcOffset.x;
					int32 shiftY = top + _calcOffset.y;
					Rect area = part;

					area.offset(-shiftX, -shiftY);
					drawTiledArea(surface, left, top, &area);
				}
			}
		}
	}

	clipped.clear();
}

void BackgroundControl::drawTiledArea(int surface, int32 left, int32 top, const Rect *area) {
	int32 tileWidth = _tileSize.x;
	int32 tileHeight = _tileSize.y;
	if (!tileWidth || !tileHeight) {
		warning("BackgroundControl::drawTiledArea(): the tile size is zero");
		return;
	}

	int32 firstTileX = area->left / tileWidth;
	int32 lastTileX = (area->right - 1) / tileWidth;
	int32 firstTileY = area->top / tileHeight;
	int32 lastTileY = (area->bottom - 1) / tileHeight;

	if (_calcTileX < lastTileX)
		lastTileX = _calcTileX;

	if (_calcTileY < lastTileY)
		lastTileY = _calcTileY;

	int32 offsetX = _calcOffset.x + left;
	int32 offsetY = _calcOffset.y + top;

	for (int32 tileY = firstTileY; tileY <= lastTileY; tileY++) {
		Rect tile(tileWidth * firstTileX, tileHeight * tileY, tileWidth + tileWidth * firstTileX, tileHeight + tileHeight * tileY);

		for (int32 tileX = firstTileX; tileX <= lastTileX; tileX++) {
			Point position;

			if (tileY == firstTileY || tileY == lastTileY || tileX == firstTileX || tileX == lastTileX) {
				Rect visible;

				visible.intersect(&tile, area);
				position = Point(visible.left + offsetX, visible.top + offsetY);

				Rect source(visible.left - tile.left, visible.top - tile.top, visible.right - tile.left, visible.bottom - tile.top);

				g_engine->blitSprite(surface, _calcImage, &position, &source, nullptr);
			} else {
				position = Point(tile.left + offsetX, tile.top + offsetY);
				g_engine->blitSprite(surface, _calcImage, &position, nullptr, nullptr);
			}

			tileWidth = _tileSize.x;
			tileHeight = _tileSize.y;
			tile.right += tileHeight;
			tile.left += tileWidth;
		}
	}
}

void BackgroundControl::recalcTiling() {
	int32 width = _rect.right - _rect.left;
	int32 height = _rect.bottom - _rect.top;

	_calcImage = _image;
	if (_calcImage) {
		const Point *size = g_engine->getSpriteSize(_image);

		_tileSize.x = size->x;
		_calcOffset.x = _offset.x;
		_tileSize.y = size->y;
		_calcTileX = _tileX;
		_calcOffset.y = _offset.y;
		_calcTileY = _tileY;

		if (calcAxisTiling(_tileSize.x, width, &_calcTileX, &_calcOffset.x, &_tiledRect.left, &_tiledRect.right)) {
			if (calcAxisTiling(_tileSize.y, height, &_calcTileY, &_calcOffset.y, &_tiledRect.top, &_tiledRect.bottom)) {
				if (_tiledRect.right - _tiledRect.left <= _extraRight || _tiledRect.bottom - _tiledRect.top <= _extraBottom) {
					_calcImage = 0;
				} else {
					Rect outer(0, 0, width, height);

					_tiledRect.bottom -= _extraBottom;
					_tiledRect.right -= _extraRight;
					outer.getBorderRects(&_tiledRect, &_leftBorder, &_topBorder, &_rightBorder, &_bottomBorder);
				}
			}
		}
	}

	if (!_calcImage) {
		_calcOffset = Point(0, 0);
		_calcTileX = 0;
		_calcTileY = 0;
		_tiledRect = Rect(0, 0, 0, 0);
		_tileSize = Point(0, 0);
		_leftBorder = Rect(0, 0, 0, 0);
		_topBorder = Rect(0, 0, 0, 0);
		_rightBorder = Rect(0, 0, 0, 0);
		_bottomBorder = Rect(0, 0, 0, 0);
		_leftBorder.right = width;
		_leftBorder.bottom = height;
	}
}

bool BackgroundControl::calcAxisTiling(int32 tileSize, int32 span, int32 *tileCount, int32 *offset, int32 *start, int32 *end) {
	if (!tileSize) {
		warning("BackgroundControl::calcAxisTiling(): the tile size is zero");
		_calcImage = 0;
		return false;
	}

	bool valid = true;

	if (*tileCount > 0) {
		while (*offset <= -tileSize) {
			*offset += tileSize;
			(*tileCount)--;
		}

		if (*offset < span && *tileCount >= 1) {
			int32 distance = span - *offset;
			int32 quotient = distance / tileSize;
			int32 needed = quotient;

			if (distance % tileSize)
				needed += quotient < 0 ? -1 : 1;

			if (*tileCount > needed)
				*tileCount = needed;
		} else {
			valid = false;
		}
	} else {
		while (*offset - tileSize >= span) {
			*offset -= tileSize;
			(*tileCount)++;
		}

		if (*offset > 0 && *tileCount <= -1) {
			int32 quotient = *offset / tileSize;
			int32 needed = quotient;

			if (*offset % tileSize)
				needed += quotient < 0 ? -1 : 1;

			if (-*tileCount <= needed)
				needed = -*tileCount;

			*tileCount = needed;
			*offset -= tileSize * needed;
		} else {
			valid = false;
		}
	}

	if (!valid)
		_calcImage = 0;

	if (!_calcImage)
		return false;

	int32 first = *offset;
	if (first < 0)
		first = 0;

	*start = first;

	int32 last = *tileCount * tileSize + *offset;
	if (last > span)
		last = span;

	*end = last;
	return true;
}

} // End of namespace Gk3
