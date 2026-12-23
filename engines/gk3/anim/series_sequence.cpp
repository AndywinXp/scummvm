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
#include "gk3/anim/series_sequence.h"
#include "gk3/base/string_tokenizer.h"
#include "gk3/config/config_file.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

SeriesSequence::SeriesSequence(const SeriesSequence &other) : AnimSequence(other), _sprites(other._sprites) {
	if (other._locked)
		lock();
}

SeriesSequence::SeriesSequence(ConfigFile *config) : AnimSequence(config) {
	Common::String list = config->getString("Sprite List", "");
	if (list.empty())
		list = config->getBasename();

	StringTokenizer tokenizer(",", list.c_str(), false);
	Common::String token;

	while (tokenizer.getToken(&token, true))
		_sprites.push_back(g_engine->getSprite(token.c_str(), 0, 0));
}

SeriesSequence::SeriesSequence(uint32 dynamicCtor) : AnimSequence(dynamicCtor) {
}

SeriesSequence::~SeriesSequence() {
	if (_locked)
		unlock();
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

} // End of namespace Gk3
