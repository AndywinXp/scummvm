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

#ifndef GK3_GAME_GLIDE_CONTROLLER_H
#define GK3_GAME_GLIDE_CONTROLLER_H

#include "common/scummsys.h"

#include "gk3/base/notify.h"
#include "gk3/game/camera_angle.h"
#include "gk3/game/camera_controller.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class GlideController : public CameraController {
public:
	GlideController(const CameraAngle *angle, const Notify *notify, float steps);
	explicit GlideController(int dynamicCtor);
	~GlideController() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GlideController *object, Persist *persist, int version);
	static GlideController *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

	void invalidate() override;
	void onEnable(int value) override;
	void onDisable(int value) override;
	void update(uint32 now) override;
	int onKeyDown(int key, int modifiers) override;
	void onGameProgressEvent(int value) override;

	static void advanceComponent(float *current, float target, float *rate, bool reciprocal);
	static void computeRate(float from, float to, float *out, float steps, bool reciprocal);
	static double stepsNeeded(float from, float to, float maxRate);

	void checkArrival();
	void advance(uint32 now);
	void completeNow();
	void computeRates();
	virtual void finish();

private:
	static void wrapAngles(CameraAngle *angle);

protected:
	CameraAngle _startAngle;
	CameraAngle _targetAngle;
	CameraAngle _currentAngle;
	CameraAngle _rateAngle;
	CameraAngle _previousAngle;
	Notify _notify;
	bool _done;
	float _steps;
	float _maxDistanceError;
};

} // End of namespace Gk3

#endif // GK3_GAME_GLIDE_CONTROLLER_H
