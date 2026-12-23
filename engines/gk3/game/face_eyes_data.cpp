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
#include "gk3/config/config_file.h"
#include "gk3/game/face_data.h"
#include "gk3/game/face_eyes_data.h"

namespace Gk3 {

FaceEyesData::FaceEyesData() {
	reset();
}

void FaceEyesData::reset() {
	leftEyeName.clear();
	rightEyeName.clear();
	leftEyeOffset = Point(0, 0);
	rightEyeOffset = Point(0, 0);
	leftEyeBias = Vec2::zero;
	rightEyeBias = Vec2::zero;
	maxLookDistance = Vec2::zero;
	jitterFrequency = Point(0, 0);
	maxJitterDistance = Point(0, 0);
	eyeFieldOfView = Vec2::zero;
	eyeShortFieldOfView = Vec2::zero;
	eyeSeparation = 0.0f;
	headRadius = 0.0f;
	headCenterOffset = Vec3::zero;
}

void FaceEyesData::load(ConfigFile *config, const RefPtr<FaceData> &defaults, const char *name) {
	const FaceEyesData *base = nullptr;

	if (defaults.get())
		base = &defaults->eyes;

	if (base)
		leftEyeName = config->getString("Left Eye Name", base->leftEyeName.c_str());
	else
		leftEyeName = config->getString("Left Eye Name", "");

	if (base)
		rightEyeName = config->getString("Right Eye Name", base->rightEyeName.c_str());
	else
		rightEyeName = config->getString("Right Eye Name", "");

	Point zeroPoint(0, 0);

	config->getPoint(&leftEyeOffset.x, "Left Eye Offset", &zeroPoint.x);
	config->getPoint(&rightEyeOffset.x, "Right Eye Offset", &zeroPoint.x);
	config->getPointF(&leftEyeBias.x, "Left Eye Bias", &Vec2::zero.x);
	config->getPointF(&rightEyeBias.x, "Right Eye Bias", &Vec2::zero.x);

	Vec2 defaultMaxLookDistance;

	defaultMaxLookDistance.x = 2.0f;
	defaultMaxLookDistance.y = 2.0f;

	if (base)
		config->getPointF(&maxLookDistance.x, "Max Look Distance", &base->maxLookDistance.x);
	else
		config->getPointF(&maxLookDistance.x, "Max Look Distance", &defaultMaxLookDistance.x);

	Point defaultMaxJitterDistance(2, 2);

	if (base)
		config->getPoint(&maxJitterDistance.x, "Max Jitter Distance", &base->maxJitterDistance.x);
	else
		config->getPoint(&maxJitterDistance.x, "Max Jitter Distance", &defaultMaxJitterDistance.x);

	Vec2 fieldOfView;

	if (base) {
		fieldOfView.y = (float)(base->eyeFieldOfView.y * 57.295776);
		fieldOfView.x = (float)(base->eyeFieldOfView.x * 57.295776);
	} else {
		fieldOfView.x = 120.0f;
		fieldOfView.y = 90.0f;
	}

	Vec2 loaded;

	config->getPointF(&loaded.x, "Eye Field Of View", &fieldOfView.x);
	eyeFieldOfView.y = (float)(loaded.y * 0.017453292);
	eyeFieldOfView.x = (float)(loaded.x * 0.017453292);

	Vec2 shortFieldOfView;
	double degreesY = eyeFieldOfView.y * 57.295776;
	double degreesX = eyeFieldOfView.x * 57.295776;

	shortFieldOfView.x = (float)((float)degreesX * 0.75);
	shortFieldOfView.y = (float)((float)degreesY * 0.75);
	config->getPointF(&loaded.x, "Eye Short Field Of View", &shortFieldOfView.x);
	eyeShortFieldOfView.y = (float)(loaded.y * 0.017453292);
	eyeShortFieldOfView.x = (float)(loaded.x * 0.017453292);

	if (base)
		eyeSeparation = config->getFloat("Eye Separation", base->eyeSeparation);
	else
		eyeSeparation = config->getFloat("Eye Separation", 2.5f);

	if (base)
		headRadius = config->getFloat("Head Radius", base->headRadius);
	else
		headRadius = config->getFloat("Head Radius", 4.0f);

	if (base)
		config->getVector3(&headCenterOffset.x, "Head Center Offset", &base->headCenterOffset.x);
	else
		config->getVector3(&headCenterOffset.x, "Head Center Offset", &Vec3::zero.x);

	Point defaultJitterFrequency(1000, 4000);

	if (base)
		config->getPoint(&jitterFrequency.x, "Jitter Frequency", &base->jitterFrequency.x);
	else
		config->getPoint(&jitterFrequency.x, "Jitter Frequency", &defaultJitterFrequency.x);
}

int32 FaceEyesData::getRandomJitterDelay() const {
	int32 y = jitterFrequency.y;
	int32 x = jitterFrequency.x;
	return x + (int32)((double)g_engine->getRandomValue() * 0.000030518509 * (double)(y - x + 1));
}

} // End of namespace Gk3
