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

#ifndef GK3_ENGINE_G_RENDER_OPTIONS_H
#define GK3_ENGINE_G_RENDER_OPTIONS_H

#include "common/scummsys.h"

namespace Gk3 {

class GRenderOptions {
public:
	GRenderOptions();

	void applySoftwareGamma();
	void setGamma(float gamma, bool force);
	void setSurfaceQuality(int quality);
	void setSceneShadeMode(int mode);
	void setModelShadeMode(int mode);
	float getDefaultGamma();

	int getSurfaceQuality() const { return _surfaceQuality; }
	int getSceneShadeMode() const { return _sceneShadeMode; }
	int getModelShadeMode() const { return _modelShadeMode; }
	float getMaxLighting2x() const { return _maxLighting2x; }
	void setMaxLighting2x(float value) { _maxLighting2x = value; }
	float getGamma() const { return _gamma; }
	float getLodScale() const { return _lodScale; }
	void setLodScale(float value) { _lodScale = value; }
	int getMaxAnisotropyLevel() const { return _maxAnisotropyLevel; }
	void setMaxAnisotropyLevel(int value) { _maxAnisotropyLevel = value; }
	uint32 getFlags() const { return _flags; }
	void setFlags(uint32 flags) { _flags = flags; }

private:
	int _surfaceQuality;
	int _sceneShadeMode;
	int _modelShadeMode;
	float _maxLighting2x;
	float _gamma;
	float _defaultGamma;
	float _lodScale;
	int _maxAnisotropyLevel;
	uint32 _flags;
};

} // End of namespace Gk3

#endif // GK3_ENGINE_G_RENDER_OPTIONS_H
