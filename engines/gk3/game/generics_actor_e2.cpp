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
#include "gk3/base/notify.h"
#include "gk3/game/anim_gas_prop.h"
#include "gk3/game/generics.h"

namespace Gk3 {

int Generics::clearPropGAS(const Notify *wait, const char *modelName) {
	AnimGasProp *prop = Gk3Engine::getGasPropByName(modelName);
	if (prop) {
		Notify notify(wait);

		prop->clearPropGas(&notify);
		return 0;
	}

	return 1;
}

int Generics::setPropGAS(int preload, const Notify *wait, const char *modelName, const char *gasName) {
	int result = 1;
	AnimGasProp *prop = Gk3Engine::getGasPropByName(modelName);
	if (prop) {
		if (preload) {
			if (*gasName)
				result = preloadFile((Common::String(gasName) + ".gas").c_str(), "");
		} else {
			Notify notify(wait);

			if (*gasName)
				prop->setPropGas((Common::String(gasName) + ".gas").c_str(), &notify, true);
			else
				prop->clearPropGas(&notify);

			return 0;
		}
	}

	return result;
}

int Generics::startPropFidget(const char *modelName) {
	AnimGasProp *prop = Gk3Engine::getGasPropByName(modelName);
	if (prop) {
		prop->play();
		return 0;
	}

	return 1;
}

int Generics::stopPropFidget(const Notify *wait, const char *modelName) {
	AnimGasProp *prop = Gk3Engine::getGasPropByName(modelName);
	if (prop) {
		Notify notify(wait);

		prop->stop(&notify, true);
		return 0;
	}

	return 1;
}

} // End of namespace Gk3
