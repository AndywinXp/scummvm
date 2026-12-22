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

#include "gk3/engine/g_render_options.h"

namespace Gk3 {

GRenderOptions::GRenderOptions() {
	_surfaceQuality = 1;
	_sceneShadeMode = 4;
	_modelShadeMode = 5;
	_gamma = 1.0f;
	_defaultGamma = -1.0f;
	_lodScale = 1.0f;
	_maxAnisotropyLevel = 0;
	_maxLighting2x = 1.0f;
	_flags = 0;
	_flags |= 2;
}

float GRenderOptions::getDefaultGamma() {
	if (_defaultGamma < 0.0f)
		_defaultGamma = 1.0f;

	return _defaultGamma;
}

} // End of namespace Gk3
