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
#include "gk3/game/generics.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/movie_layer.h"

namespace Gk3 {

int Generics::playMovie(int preload, const Notify *wait, const char *movieName, bool fullScreen, bool autoClose) {
	if (preload) {
		Common::String name = movieName;
		if (name.rfind('.') == Common::String::npos)
			name += ".bik";

		return preloadFile(name.c_str(), "");
	}

	if (Gk3Engine::isDeveloperMode())
		warning("PlayMovie: trying to play %s", movieName);

	Gk3Engine::getMovieLayer()->play(movieName, wait, fullScreen, autoClose, true);
	return 0;
}

int Generics::setVerbModal(int modal) {
	g_engine->getApp()->getStageMgr()->setVerbModal(modal != 0);
	return 0;
}

int Generics::startVerbCancel() {
	g_engine->getApp()->getStageMgr()->setPreventVerbCancel(false);
	return 0;
}

int Generics::stopVerbCancel() {
	g_engine->getApp()->getStageMgr()->setPreventVerbCancel(true);
	return 0;
}

} // End of namespace Gk3
