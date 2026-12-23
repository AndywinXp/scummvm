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
#include "gk3/base/string_tokenizer.h"
#include "gk3/config/config_file.h"
#include "gk3/game/face_data.h"
#include "gk3/game/face_eyelids_data.h"

namespace Gk3 {

FaceEyelidsData::FaceEyelidsData() : eyelidsOffset(0, 0), totalBlinkWeight(0), blinkFrequency(0, 0) {
}

void FaceEyelidsData::reset() {
	eyelidsName.clear();
	eyelidsOffset = Point(0, 0);
	eyelidsBlitFx = BlitFx();
	blinkAnims.clear();
	totalBlinkWeight = 0;
	blinkFrequency = Point(0, 0);
}

void FaceEyelidsData::load(ConfigFile *config, const RefPtr<FaceData> &defaults, const char *name) {
	Common::String defaultName = Common::String(name) + "_EYELIDS";
	Point zeroPoint(0, 0);

	eyelidsName = config->getString("Eyelids Name", defaultName.c_str());
	config->getPoint(&eyelidsOffset.x, "Eyelids Offset", &zeroPoint.x);
	config->getBlitFx(&eyelidsBlitFx, "Eyelids ");

	Point defaultBlinkFrequency(5000, 12000);

	if (defaults.get())
		config->getPoint(&blinkFrequency.x, "Blink Frequency", &defaults->eyelids.blinkFrequency.x);
	else
		config->getPoint(&blinkFrequency.x, "Blink Frequency", &defaultBlinkFrequency.x);

	totalBlinkWeight = 0;

	Common::String anims = config->getString("Blink Anims", "");
	if (anims.size() != 0) {
		StringTokenizer tokenizer(",", anims.c_str(), false);
		Common::String animName;
		int32 weight;
		bool ok = false;
		while (tokenizer.getToken(&animName, true) && tokenizer.getInt(&weight, &ok) && ok) {
			totalBlinkWeight += weight;
			blinkAnims.push_back(Common::Pair<Common::String, int32>(animName, totalBlinkWeight));
		}
	}
}

Common::String FaceEyelidsData::pickBlinkAnim() const {
	Common::String result;
	int32 pick = (int32)((double)g_engine->getRandomValue() * 0.000030518509 * (double)(totalBlinkWeight + 1));

	for (uint i = 0; i < blinkAnims.size(); i++) {
		if (pick <= blinkAnims[i].second) {
			result = blinkAnims[i].first;
			break;
		}
	}

	return result;
}

int32 FaceEyelidsData::getRandomBlinkDelay() const {
	int32 y = blinkFrequency.y;
	int32 x = blinkFrequency.x;
	return x + (int32)((double)g_engine->getRandomValue() * 0.000030518509 * (double)(y - x + 1));
}

} // End of namespace Gk3
