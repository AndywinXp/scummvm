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
#include "gk3/anim/strip_sequence.h"
#include "gk3/base/rect.h"
#include "gk3/config/config_file.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

StripSequence::StripSequence(const char *name, int32 frameCount, int32 frameRate) : AnimSequence((int)frameRate), _strip(0), _celSize(0, 0), _frameCount(frameCount), _horizontal(false) {
	setSpriteByName(name, true);
}

StripSequence::StripSequence(const StripSequence &other) : AnimSequence(other), _strip(other._strip), _celSize(other._celSize), _frameCount(other._frameCount), _horizontal(other._horizontal) {
	if (other._locked)
		lock();
}

StripSequence::StripSequence(ConfigFile *config) : AnimSequence(config), _strip(0), _celSize(0, 0), _horizontal(false) {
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
}

StripSequence::~StripSequence() {
	if (_locked)
		unlock();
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

} // End of namespace Gk3
