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

#include "common/translation.h"

#include "gk3/metaengine.h"
#include "gk3/detection.h"
#include "gk3/gk3.h"

static const ADExtraGuiOptionsMap optionsList[] = {
	{
		GAMEOPTION_SMOOTH_CAMERA,
		{
			_s("Smoother camera controls"),
			_s("Scale the keyboard camera movement by the elapsed time so that it is slower and smoother than the per-frame steps of the original."),
			"smooth_camera",
			true,
			0,
			0
		}
	},

	AD_EXTRA_GUI_OPTIONS_TERMINATOR
};

const ADExtraGuiOptionsMap *Gk3MetaEngine::getAdvancedExtraGuiOptions() const {
	return optionsList;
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
