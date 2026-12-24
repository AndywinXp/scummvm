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
#include "gk3/base/string_tokenizer.h"
#include "gk3/config/config.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

AnimSequence::AnimSequence(ConfigFile *config) : _locked(false) {
	ClassInfo::registerObject("AnimSequence", this);

	_frameRate = config->getInt("Frame Rate", 15);
	config->getBlitFx(&_blitFx, "");
}

AnimSequence::AnimSequence(int frameRate) : _frameRate(frameRate), _locked(false) {
	ClassInfo::registerObject("AnimSequence", this);
}

AnimSequence::AnimSequence(uint32 dynamicCtor) : _frameRate(0), _locked(false) {
	ClassInfo::registerObject("AnimSequence", this);
}

AnimSequence::AnimSequence(const AnimSequence &other) : _frameRate(other._frameRate), _blitFx(other._blitFx), _locked(false) {
	ClassInfo::registerObject("AnimSequence", this);
}

AnimSequence::~AnimSequence() {
	ClassInfo::unregisterObject("AnimSequence", this);
}

ClassInfo *AnimSequence::initClassInfo() {
	return new ClassInfo("AnimSequence", 1, 32, 500, nullptr, reinterpret_cast<PersistCallbackFunction>(&AnimSequence::serializeFieldsCallback), nullptr, 0, nullptr);
}

void AnimSequence::serializeFieldsCallback(AnimSequence *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AnimSequence::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const BlitFx defaultBlitFx;
	const bool defaultFalse = false;

	Persist::persistValue(persist, "mFrameRate", &_frameRate, &defaultZero);
	Persist::persistBlitFx(persist, "mBlitFx", &_blitFx, &defaultBlitFx);
	Persist::persistBool(persist, "mLocked", &_locked, &defaultFalse);
}

void AnimSequence::lock() {
	_locked = true;
}

void AnimSequence::unlock() {
	_locked = false;
}

void AnimSequence::inheritLock(const AnimSequence *other) {
	if (other->_locked)
		lock();
}

void AnimSequence::forceLoad() {
	if (!_locked) {
		if (_blitFx.alphaChannel) {
			g_engine->lockBitmap8Pixels(_blitFx.alphaChannel, nullptr);
			g_engine->unlockBitmap8Pixels(_blitFx.alphaChannel);
		}

		lock();
		unlock();
	}
}

AnimSequence *AnimSequence::createFromData(ConfigFile *config) {
	Common::String type = config->getString("Sequence Type", "");
	if (Gk3Engine::stringsEqualIgnoreCase(type.c_str(), "Series"))
		return new SeriesSequence(config);

	return new StripSequence(config);
}

SeriesSequence::SeriesSequence(const SeriesSequence &other) : AnimSequence(other), _sprites(other._sprites) {
	ClassInfo::registerObject("SeriesSequence", this);

	if (other._locked)
		lock();
}

SeriesSequence::SeriesSequence(ConfigFile *config) : AnimSequence(config) {
	ClassInfo::registerObject("SeriesSequence", this);

	Common::String list = config->getString("Sprite List", "");
	if (list.empty())
		list = config->getBasename();

	StringTokenizer tokenizer(",", list.c_str(), false);
	Common::String token;

	while (tokenizer.getToken(&token, true))
		_sprites.push_back(g_engine->getSprite(token.c_str(), 0, 0));
}

SeriesSequence::SeriesSequence(uint32 dynamicCtor) : AnimSequence(dynamicCtor) {
	ClassInfo::registerObject("SeriesSequence", this);
}

SeriesSequence::~SeriesSequence() {
	if (_locked)
		unlock();

	ClassInfo::unregisterObject("SeriesSequence", this);
}

ClassInfo *SeriesSequence::initClassInfo() {
	static const char *const parents[] = {"AnimSequence"};

	return new ClassInfo("SeriesSequence", 1, 48, 500, reinterpret_cast<CreateInstanceFunction>(&SeriesSequence::createInstance), reinterpret_cast<PersistCallbackFunction>(&SeriesSequence::serializeFieldsCallback), nullptr, 1, parents);
}

void *SeriesSequence::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SeriesSequence", kInstanceKindHeap);
}

void SeriesSequence::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SeriesSequence *SeriesSequence::createInstance() {
	return new SeriesSequence(0u);
}

void SeriesSequence::serializeFieldsCallback(SeriesSequence *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SeriesSequence::serializeFields(Persist *persist, int version) {
	persist->persistSpriteHandleVector("mSprites", &_sprites, true);
}

void SeriesSequence::lock() {
	_locked = true;

	for (uint32 i = 0; i < _sprites.size(); i++)
		g_engine->addSpriteRef(_sprites[i]);
}

void SeriesSequence::unlock() {
	_locked = false;

	for (uint32 i = 0; i < _sprites.size(); i++)
		g_engine->releaseSpriteRef(_sprites[i]);
}

int32 SeriesSequence::getFrameCount() {
	return (int32)_sprites.size();
}

Point *SeriesSequence::getCelSize(Point *out, int32 frame) {
	if (frame < 0 || (uint32)frame >= _sprites.size()) {
		warning("SeriesSequence::getCelSize(): frame %d is out of range", frame);
		out->x = 0;
		out->y = 0;
		return out;
	}

	*out = *g_engine->getSpriteSize(_sprites[frame]);
	return out;
}

AnimSequence *SeriesSequence::clone() {
	return new SeriesSequence(*this);
}

void SeriesSequence::draw(int surface, const Point *origin, const RectList *clip, int32 frame, const BlitFx *fx) {
	BlitFx effect = _blitFx;

	if (fx) {
		effect = *fx;
		effect.alphaChannel = _blitFx.alphaChannel;
	}

	if (frame < 0 || (uint32)frame >= _sprites.size()) {
		warning("SeriesSequence::draw(): frame %d is out of range", frame);
		return;
	}

	g_engine->blitSpriteClipped(surface, _sprites[frame], origin, nullptr, clip, &effect);
}

bool SeriesSequence::hitTest(const Point *point, int32 frame) {
	if (frame < 0 || (uint32)frame >= _sprites.size()) {
		warning("SeriesSequence::hitTest(): frame %d is out of range", frame);
		return false;
	}

	return g_engine->isSpritePixelOpaque(_sprites[frame], point);
}

StripSequence::StripSequence(const char *name, int32 frameCount, int32 frameRate) : AnimSequence((int)frameRate), _strip(0), _celSize(0, 0), _frameCount(frameCount), _horizontal(false) {
	ClassInfo::registerObject("StripSequence", this);

	setSpriteByName(name, true);
}

StripSequence::StripSequence(const StripSequence &other) : AnimSequence(other), _strip(other._strip), _celSize(other._celSize), _frameCount(other._frameCount), _horizontal(other._horizontal) {
	ClassInfo::registerObject("StripSequence", this);

	if (other._locked)
		lock();
}

StripSequence::StripSequence(ConfigFile *config) : AnimSequence(config), _strip(0), _celSize(0, 0), _horizontal(false) {
	ClassInfo::registerObject("StripSequence", this);

	_frameCount = config->getInt("Frame Count", 1);

	Common::String spriteName = config->getString("Sprite Name", "");
	if (spriteName.empty())
		spriteName = config->getBasename();

	Common::String orientation = config->getString("Orientation", "");
	if (Gk3Engine::stringsEqualIgnoreCase(orientation.c_str(), "Horizontal")) {
		_horizontal = true;
		setSpriteByName(spriteName.c_str(), false);
	} else if (Gk3Engine::stringsEqualIgnoreCase(orientation.c_str(), "Vertical")) {
		_horizontal = false;
		setSpriteByName(spriteName.c_str(), false);
	} else {
		setSpriteByName(spriteName.c_str(), true);
	}
}

StripSequence::StripSequence(uint32 dynamicCtor) : AnimSequence(dynamicCtor), _strip(0), _celSize(0, 0), _frameCount(0), _horizontal(false) {
	ClassInfo::registerObject("StripSequence", this);
}

StripSequence::~StripSequence() {
	if (_locked)
		unlock();

	ClassInfo::unregisterObject("StripSequence", this);
}

ClassInfo *StripSequence::initClassInfo() {
	static const char *const parents[] = {"AnimSequence"};

	return new ClassInfo("StripSequence", 1, 52, 500, reinterpret_cast<CreateInstanceFunction>(&StripSequence::createInstance), reinterpret_cast<PersistCallbackFunction>(&StripSequence::serializeFieldsCallback), nullptr, 1, parents);
}

void *StripSequence::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "StripSequence", kInstanceKindHeap);
}

void StripSequence::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

StripSequence *StripSequence::createInstance() {
	return new StripSequence(0u);
}

void StripSequence::serializeFieldsCallback(StripSequence *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void StripSequence::serializeFields(Persist *persist, int version) {
	const int defaultSpriteHandle = 0;
	const int32 defaultPoint[2] = { 0, 0 };
	const int32 defaultZero = 0;
	const bool defaultFalse = false;

	persist->persistSpriteHandle("mStrip", &_strip, &defaultSpriteHandle);
	Persist::persistPointOrBytes(persist, "mCelSize", &_celSize.x, defaultPoint);
	Persist::persistValue(persist, "mFrameCount", &_frameCount, &defaultZero);
	Persist::persistBool(persist, "mHoriz", &_horizontal, &defaultFalse);
}

void StripSequence::lock() {
	_locked = true;
	g_engine->addSpriteRef(_strip);
}

void StripSequence::unlock() {
	_locked = false;
	g_engine->releaseSpriteRef(_strip);
}

int32 StripSequence::getFrameCount() {
	return _frameCount;
}

Point *StripSequence::getCelSize(Point *out, int32 frame) {
	*out = _celSize;
	return out;
}

AnimSequence *StripSequence::clone() {
	return new StripSequence(*this);
}

void StripSequence::draw(int surface, const Point *origin, const RectList *clip, int32 frame, const BlitFx *fx) {
	Point offset;

	getCelOffset(&offset, frame);

	Rect source(offset.x, offset.y, offset.x + _celSize.x, offset.y + _celSize.y);
	BlitFx effect = _blitFx;

	if (fx) {
		effect = *fx;
		effect.alphaChannel = _blitFx.alphaChannel;
	}

	g_engine->blitSpriteClipped(surface, _strip, origin, &source, clip, &effect);
}

bool StripSequence::hitTest(const Point *point, int32 frame) {
	if (point->x >= 0 && point->y >= 0 && point->x < _celSize.x && point->y < _celSize.y) {
		Point offset;

		getCelOffset(&offset, frame);

		Point pixel(offset.x + point->x, point->y + offset.y);
		return g_engine->isSpritePixelOpaque(_strip, &pixel);
	}

	return false;
}

void StripSequence::setSpriteByName(const char *name, bool detectOrientation) {
	_strip = g_engine->getSprite(name, 0, 0);
	_celSize = *g_engine->getSpriteSize(_strip);

	if (detectOrientation)
		_horizontal = _celSize.x > _celSize.y;

	if (_frameCount == 0) {
		warning("StripSequence::setSpriteByName(): the frame count is zero");
		return;
	}

	if (_horizontal)
		_celSize.x = _celSize.x / _frameCount;
	else
		_celSize.y = _celSize.y / _frameCount;
}

Point *StripSequence::getCelOffset(Point *out, int32 frame) {
	if (_horizontal) {
		out->x = frame * _celSize.x;
		out->y = 0;
	} else {
		out->x = 0;
		out->y = frame * _celSize.y;
	}

	return out;
}

AnimSequencer::AnimSequencer() : BroadcastTarget(), _sequence(nullptr), _currentFrame(0), _nextUpdate(0) {
	ClassInfo::registerObject("AnimSequencer", this);
}

AnimSequencer::AnimSequencer(int dynamicCtor) : BroadcastTarget(dynamicCtor), _sequence(nullptr), _currentFrame(0), _nextUpdate(0) {
	ClassInfo::registerObject("AnimSequencer", this);
}

AnimSequencer::~AnimSequencer() {
	delete _sequence;

	ClassInfo::unregisterObject("AnimSequencer", this);
}

ClassInfo *AnimSequencer::initClassInfo() {
	static const char *const parents[] = {"BroadcastTarget"};

	return new ClassInfo("AnimSequencer", 1, 24, 500, nullptr, reinterpret_cast<PersistCallbackFunction>(&AnimSequencer::serializeFieldsCallback), nullptr, 1, parents);
}

void AnimSequencer::serializeFieldsCallback(AnimSequencer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AnimSequencer::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const uint32 defaultZeroUnsigned = 0;

	persist->persistInstanceReference("mSequence", (void **)&_sequence, ClassInfo::findByName("AnimSequence"));
	Persist::persistValue(persist, "mCurrentFrame", &_currentFrame, &defaultZero);
	Persist::persistValue(persist, "mNextUpdate", &_nextUpdate, &defaultZeroUnsigned);
}

void AnimSequencer::update(uint32 now) {
	if (_sequence && _nextUpdate <= now) {
		if (_sequence->getFrameRate() == 0) {
			warning("AnimSequencer::update(): the frame rate is zero");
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
		}
	}
}

void AnimSequencer::setSequence(AnimSequence *sequence) {
	if (_sequence != sequence)
		delete _sequence;

	_sequence = sequence;
	_currentFrame = 0;
	_nextUpdate = 0;
}

} // End of namespace Gk3
