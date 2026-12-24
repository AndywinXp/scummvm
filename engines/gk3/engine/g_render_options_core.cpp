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

#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/engine/g_render_options.h"
#include "gk3/graphics/g_scene_sw.h"
#include "gk3/graphics/soft_light_tables.h"
#include "gk3/graphics/hw_renderer/hw_device.h"
#include "gk3/graphics/hw_renderer/hw_device_info.h"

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
	if (g_engine->isChineseBuild()) {
		HwDeviceInfo *chineseDeviceInfo = g_engine->getHwDeviceInfo();

		return chineseDeviceInfo ? chineseDeviceInfo->caps.defaultGamma : 1.0f;
	}

	if (_defaultGamma < 0.0f) {
		HwDeviceInfo *deviceInfo = g_engine->getHwDeviceInfo();

		if (deviceInfo) {
			_defaultGamma = deviceInfo->caps.defaultGamma;
			return _defaultGamma;
		}

		HwDeviceCaps caps;

		if (!g_engine->hasGammaControl()) {
			_defaultGamma = 1.0f;
		} else {
			HwDeviceInfo::applyHardwareOverrides(&caps, false);
			_defaultGamma = caps.defaultGamma;

			if (ABS(caps.defaultGamma) < 0.000001f)
				_defaultGamma = 1.0f;
		}
	}

	return _defaultGamma;
}

void GRenderOptions::applySoftwareGamma() {
	if (g_engine->isSoftwareRenderer()) {
		g_engine->getSoftLightTables()->buildTables(_gamma);
		GSceneSW::flushSurfaceCache();
		g_engine->onSceneChanged(0);
	}
}

void GRenderOptions::setGamma(float gamma, bool force) {
	if (ABS(_gamma - gamma) >= 0.000001f || force) {
		_gamma = gamma;

		if (g_engine->hasGammaControl())
			g_engine->applyGammaRamp(gamma);
		else if (g_engine->isSoftwareRenderer())
			applySoftwareGamma();
	}
}

void GRenderOptions::setSurfaceQuality(int quality) {
	_surfaceQuality = quality;

	if (g_engine->isHardwareRenderer()) {
		if (g_engine->getHwDevice())
			g_engine->getHwDevice()->evictTextures();

		g_engine->onSceneChanged(0);
		g_engine->reloadTextures();
	} else {
		g_engine->onSceneChanged(0);
		GSceneSW::flushSurfaceCache();
	}
}

void GRenderOptions::setSceneShadeMode(int mode) {
	_sceneShadeMode = mode;
	g_engine->onSceneChanged(0);

	if (g_engine->isSoftwareRenderer())
		GSceneSW::flushSurfaceCache();
}

void GRenderOptions::setModelShadeMode(int mode) {
	_modelShadeMode = mode;
	g_engine->onSceneChanged(0);
}

} // End of namespace Gk3
