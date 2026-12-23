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

#ifndef GK3_DEV_BASIC_CONSTRAINER_H
#define GK3_DEV_BASIC_CONSTRAINER_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/dev/constrainer.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class BasicConstrainer : public Constrainer {
public:
	BasicConstrainer();
	explicit BasicConstrainer(int dynamicCtor);
	~BasicConstrainer() override;

	int addPinConstraint(int flags, float value);
	int addConstraint(int flags, float value);
	int addPinConstraintXYZ(int flags, float value);
	int addConstraintNoValue(int flags);
	bool constrain(float *position, float *rotation, float *scale) override;

	void setModel(int model) { _model = model; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(BasicConstrainer *object, Persist *persist, int version);
	static BasicConstrainer *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	static bool snapPointToFloor(float *point);

	int32 _maxTries;
	Common::Array<uint32> _constraints;
	Common::Array<float> _data;
	int _model;
};

} // End of namespace Gk3

#endif // GK3_DEV_BASIC_CONSTRAINER_H
