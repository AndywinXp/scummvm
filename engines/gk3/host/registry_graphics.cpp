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

#include "common/config-manager.h"

#include "gk3/gk3.h"
#include "gk3/graphics/display_config.h"
#include "gk3/engine/g_render_options.h"
#include "gk3/host/registry.h"

namespace Gk3 {

static const char *const kSectionEngine = "Engine";

static const int32 kMinMemoryLimitBytes = 16 * 1024 * 1024;
static const uint32 kSurfaceQualityMediumMemory = 0x3000000;
static const int kRendererTypeGuid = 6;

Common::String Registry::getRendererSection(const char *section) const {
	Common::String result(section);
	result += "\\";

	if (g_engine->isSoftwareRenderer())
		result += "Software";
	else
		result += "Hardware";

	return result;
}

DisplayConfig Registry::getDisplayConfig() const {
	DisplayConfig config = g_engine->getDisplayConfig();

	Common::String name = getString(kSectionEngine, "Rasterizer", "");
	Gk3Engine::parseRasterizerName(name.c_str(), &config.rendererType);

	int width = getInt(kSectionEngine, "Screen Width", 0);
	int height = getInt(kSectionEngine, "Screen Height", 0);
	Point size = Gk3Engine::resolveStartupResolution(width != 0, width, height != 0, height);
	config.width = size.x;
	config.height = size.y;
	config.fullScreen = ConfMan.getBool("fullscreen");

	if (config.rendererType == kRendererTypeGuid)
		config.rendererType = 0;

	return config;
}

void Registry::setDisplayConfig(int type, int width, int height, bool fullScreen) {
	setString(kSectionEngine, "Rasterizer", Gk3Engine::getRasterizerTypeName(type));
	setInt(kSectionEngine, "Screen Width", width);
	setInt(kSectionEngine, "Screen Height", height);
	ConfMan.setBool("fullscreen", fullScreen);
}

int32 Registry::getMaxMemoryUsage() const {
	uint32 physicalKilobytes = Gk3Engine::getTotalPhysicalMemory() >> 10;
	int value = getInt(kSectionEngine, "Max Memory Usage", (int)physicalKilobytes);
	int32 bytes = (int32)((uint32)value << 10);
	if (bytes < kMinMemoryLimitBytes)
		return kMinMemoryLimitBytes;

	return bytes;
}

bool Registry::getIncrementalRendering() const {
	return getBool(getRendererSection(kSectionEngine).c_str(), "Incremental Rendering", Gk3Engine::getDefaultIncrementalRendering());
}

void Registry::setIncrementalRendering(bool value) {
	setBool(getRendererSection(kSectionEngine).c_str(), "Incremental Rendering", value);
}

bool Registry::getMipMapping() const {
	return getBool(getRendererSection(kSectionEngine).c_str(), "Mip Mapping", true);
}

void Registry::setMipMapping(bool value) {
	setBool(getRendererSection(kSectionEngine).c_str(), "Mip Mapping", value);
}

bool Registry::getInterpolation() const {
	return getBool(getRendererSection(kSectionEngine).c_str(), "Interpolation", true);
}

void Registry::setInterpolation(bool value) {
	setBool(getRendererSection(kSectionEngine).c_str(), "Interpolation", value);
}

bool Registry::getTrilinearFiltering() const {
	return getBool(getRendererSection(kSectionEngine).c_str(), "Trilinear Filtering", (g_engine->getRenderOptions()->getFlags() & 1) != 0);
}

void Registry::setTrilinearFiltering(bool value) {
	setBool(getRendererSection(kSectionEngine).c_str(), "Trilinear Filtering", value);
}

int Registry::getMaxAnisotropyLevel() const {
	return getInt(getRendererSection(kSectionEngine).c_str(), "Max Anisotropy Level", 0);
}

float Registry::getGamma() const {
	float gamma = g_engine->getRenderOptions()->getDefaultGamma();
	Common::String text = getString(getRendererSection(kSectionEngine).c_str(), "Gamma", "");
	if (!text.empty())
		Gk3Engine::fromString(text.c_str(), &gamma);

	return gamma;
}

void Registry::setGamma(float value) {
	setString(getRendererSection(kSectionEngine).c_str(), "Gamma", Gk3Engine::toString(value));
}

int Registry::getLod() const {
	return getInt(getRendererSection(kSectionEngine).c_str(), "Lod", 50);
}

void Registry::setLod(int value) {
	setInt(getRendererSection(kSectionEngine).c_str(), "Lod", value);
}

int Registry::getSurfaceQuality() const {
	int quality = Gk3Engine::getTotalPhysicalMemory() >= kSurfaceQualityMediumMemory ? 1 : 0;
	Common::String text = getString(getRendererSection(kSectionEngine).c_str(), "Surface Quality", "");
	if (text.equalsIgnoreCase("Low"))
		quality = 0;
	else if (text.equalsIgnoreCase("Medium"))
		quality = 1;
	else if (text.equalsIgnoreCase("High"))
		quality = 2;

	return quality;
}

void Registry::setSurfaceQuality(int value) {
	Common::String text;

	switch (value) {
	case 0:
		text = "Low";
		break;
	case 1:
		text = "Medium";
		break;
	case 2:
		text = "High";
		break;
	default:
		break;
	}

	setString(getRendererSection(kSectionEngine).c_str(), "Surface Quality", text);
}

int Registry::getSceneShadeMode() const {
	Common::String text = getString(getRendererSection(kSectionEngine).c_str(), "Scene Shade Mode", "");
	int mode = 4;
	Gk3Engine::parseSceneShadeMode(text.c_str(), &mode);
	return mode;
}

void Registry::setSceneShadeMode(int value) {
	setString(getRendererSection(kSectionEngine).c_str(), "Scene Shade Mode", Gk3Engine::sceneShadeModeToString(value));
}

int Registry::getModelShadeMode() const {
	Common::String text = getString(getRendererSection(kSectionEngine).c_str(), "Model Shade Mode", "");
	int mode = 5;
	Gk3Engine::parseModelShadeMode(text.c_str(), &mode);
	return mode;
}

void Registry::setModelShadeMode(int value) {
	setString(getRendererSection(kSectionEngine).c_str(), "Model Shade Mode", Gk3Engine::modelShadeModeToString(value));
}

} // End of namespace Gk3
