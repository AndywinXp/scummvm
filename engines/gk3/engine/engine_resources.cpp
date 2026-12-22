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
#include "gk3/engine/g_render_options.h"
#include "gk3/graphics/g_bitmap8.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_texture.h"

namespace Gk3 {

void Gk3Engine::createResourceTables() {
	_spriteTable = new GResourceTable(20);
	_textureTable = new GResourceTable(20);
	_bitmap8Table = new GResourceTable(20);
	_modelTable = new GResourceTable(20);
	_animTable = new GResourceTable(20);
	_effectTable = new GResourceTable(20);
	_sceneTable = new GResourceTable(20);
}

void Gk3Engine::freeResourceTables() {
	_effectTable->deleteAll();
	_animTable->deleteAll();
	_modelTable->deleteAll();
	_sceneTable->deleteAll();
	_spriteTable->deleteAll();
	_bitmap8Table->deleteAll();
	_textureTable->deleteAll();

	delete _effectTable;
	delete _animTable;
	delete _modelTable;
	delete _sceneTable;
	delete _spriteTable;
	delete _bitmap8Table;
	delete _textureTable;

	_effectTable = nullptr;
	_animTable = nullptr;
	_modelTable = nullptr;
	_sceneTable = nullptr;
	_spriteTable = nullptr;
	_bitmap8Table = nullptr;
	_textureTable = nullptr;
}

uint32 Gk3Engine::getFrameCounter() const {
	return _frameCounter;
}

void Gk3Engine::advanceFrameCounter() {
	_lastIdleFrameCounter = _frameCounter++;
}

uint32 Gk3Engine::getEngineFlags() const {
	return _engineFlags;
}

void Gk3Engine::setEngineFlags(uint32 flags) {
	_engineFlags = flags;
}

uint32 Gk3Engine::getRenderOptionFlags() const {
	if (!_renderOptions) {
		warning("Gk3Engine::getRenderOptionFlags(): the render options do not exist yet");
		return 0;
	}

	return _renderOptions->getFlags();
}

bool Gk3Engine::isSoftwareRenderer() const {
	return _softwareRenderer;
}

bool Gk3Engine::isHardwareRenderer() const {
	return _hardwareRenderer;
}

void Gk3Engine::setRendererKind(bool software, bool hardware) {
	_softwareRenderer = software;
	_hardwareRenderer = hardware;
}

int32 Gk3Engine::getRandomValue() {
	return _randomSource.getRandomNumber(32767);
}

GResourceTable *Gk3Engine::getSpriteTable() const {
	return _spriteTable;
}

GResourceTable *Gk3Engine::getTextureTable() const {
	return _textureTable;
}

GResourceTable *Gk3Engine::getBitmap8Table() const {
	return _bitmap8Table;
}

int Gk3Engine::makeResourceHandle(const GResource *resource, int32 index) {
	return ((uint32)resource->getSerial() << 16) | (uint16)index;
}

void *Gk3Engine::getHandleObject(GResourceTable *table, int handle, const char *function) {
	int32 index = handle & 0xFFFF;
	if (index >= table->getCount()) {
		warning("Gk3Engine::%s(): handle %d is outside the table of %d entries", function, handle, table->getCount());
		return nullptr;
	}

	void *object = *table->elementAt(index);
	if (!object)
		warning("Gk3Engine::%s(): handle %d refers to an empty slot", function, handle);

	return object;
}

GSprite *Gk3Engine::getSpriteObject(int handle) {
	return (GSprite *)getHandleObject(_spriteTable, handle, "getSpriteObject");
}

GTexture *Gk3Engine::getTexture(int handle) {
	return (GTexture *)getHandleObject(_textureTable, handle, "getTexture");
}

GBitmap8 *Gk3Engine::getBitmap8Object(int handle) {
	return (GBitmap8 *)getHandleObject(_bitmap8Table, handle, "getBitmap8Object");
}

} // End of namespace Gk3
