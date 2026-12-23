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
#include "gk3/engine/g_pause_cookie.h"
#include "gk3/engine/g_render_options.h"
#include "gk3/graphics/g_camera.h"
#include "gk3/graphics/g_mouse_painter.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_scene_sw.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/host/g_mouse.h"

namespace Gk3 {

void Gk3Engine::initGraphics() {
	_pauseCookie = new GPauseCookie(false);

	setupDisplay();

	_camera = new GCamera();

	recreateViewportSurfaces();
	createDisplaySprites();
	clearViewport(0, 1, 1);

	if (_hardwareRenderer)
		_displayFlags &= 0xFFFFFFF8;
	else
		_displayFlags |= 7;

	GMouse::instance();
}

void Gk3Engine::releaseGraphics() {
	delete _pauseCookie;
	_pauseCookie = nullptr;
	delete _renderOptions;
	_renderOptions = nullptr;

	if (_mouse)
		_mouse->shutdown();

	releaseDisplaySprites();
	GMousePainter::destroyDefaultPainter();
	stopAllMorphs(0);
	stopAllAnims(0xFFFF, 0);
	_inFatalError = 1;

	delete _camera;
	_camera = nullptr;

	if (!_hardwareRenderer)
		GSceneSW::freeBuffers();

	releaseRasterState();
	_effectTable->deleteAll();

	for (int32 i = 0; i < _animTable->getCount(); i++) {
		GResource *anim = (GResource *)*_animTable->elementAt(i);
		while (anim && anim->getLockCount() > 0)
			anim->unlock();
	}

	_animTable->deleteAll();
	_modelTable->deleteAll();
	_sceneTable->deleteAll();
	_spriteTable->deleteAll();
	_bitmap8Table->deleteAll();

	for (int32 i = 0; i < _textureTable->getCount(); i++) {
		GTexture *texture = (GTexture *)*_textureTable->elementAt(i);
		if (texture && texture->getSurfaceCount() <= 1) {
			delete texture;
			_textureTable->setAtGrow(i, nullptr);
		}
	}

	for (int32 i = 0; i < _textureTable->getCount(); i++) {
		GTexture *texture = (GTexture *)*_textureTable->elementAt(i);
		if (texture && texture->getSurfaceCount() > 1) {
			texture->touch();
			delete texture;
			_textureTable->setAtGrow(i, nullptr);
		}
	}

	_textureTable->removeAll();
	releaseDisplay();
}

} // End of namespace Gk3
