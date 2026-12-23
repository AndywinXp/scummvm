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

#include "gk3/metaengine.h"
#include "gk3/detection.h"
#include "gk3/gk3.h"

GUI::OptionsContainerWidget *Gk3MetaEngine::buildEngineOptionsWidget(GUI::GuiObject *boss, const Common::String &name, const Common::String &target) const {
	return Gk3::createLauncherOptionsWidget(boss, name, target);
}

const char *Gk3MetaEngine::getName() const {
	return "gk3";
}

Common::Error Gk3MetaEngine::createInstance(OSystem *syst, Engine **engine, const ADGameDescription *desc) const {
	*engine = new Gk3::Gk3Engine(syst, desc);
	return Common::kNoError;
}

#if PLUGIN_ENABLED_DYNAMIC(GK3)
REGISTER_PLUGIN_DYNAMIC(GK3, PLUGIN_TYPE_ENGINE, Gk3MetaEngine);
#else
REGISTER_PLUGIN_STATIC(GK3, PLUGIN_TYPE_ENGINE, Gk3MetaEngine);
#endif
