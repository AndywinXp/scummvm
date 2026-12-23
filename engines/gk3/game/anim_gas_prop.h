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

#ifndef GK3_GAME_ANIM_GAS_PROP_H
#define GK3_GAME_ANIM_GAS_PROP_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/base/notify.h"
#include "gk3/game/anim_prop.h"

namespace Gk3 {

class AutoScript;
class ClassInfo;
class ModelSpec;
class Persist;

class AnimGasProp : public AnimProp, public GNotifyTarget {
public:
	AnimGasProp(const ModelSpec *spec, int scene);
	explicit AnimGasProp(int dynamicCtor);
	~AnimGasProp() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AnimGasProp *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static AnimGasProp *createInstance();
	static ClassInfo *initClassInfo();

	void callToAttention(const Notify *notify) override;
	void play() override;
	void onNotifyTarget(int code) override;

	void setPropGas(const char *name, const Notify *notify, bool start);
	void clearPropGas(const Notify *notify);
	void stop(const Notify *notify, bool immediate);

	AutoScript *getPropScript() const { return _propScript; }

private:
	bool checkNotifyPending(Notify *notify);

	AutoScript *_propScript;
	Common::String _setFilename;
	Notify _extNotify;
	int32 _notifyCount;
};

} // End of namespace Gk3

#endif // GK3_GAME_ANIM_GAS_PROP_H
