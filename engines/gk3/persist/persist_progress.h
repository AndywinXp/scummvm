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

#ifndef GK3_PERSIST_PERSIST_PROGRESS_H
#define GK3_PERSIST_PERSIST_PROGRESS_H

#include "common/scummsys.h"

namespace Gk3 {

class Persist;

class PersistProgress {
public:
	PersistProgress(Persist *persist, int32 stage, const float *steps);
	virtual ~PersistProgress();

	virtual void step() = 0;

	Persist *getPersist() const { return _persist; }
	int32 getStage() const { return _stage; }
	const float *getSteps() const { return _steps; }
	float getScale() const { return _scale; }
	float getBase() const { return _base; }
	int32 getOffset() const { return _offset; }
	int32 getCounter() const { return _counter; }

	void setSteps(const float *steps) { _steps = steps; }
	void setScale(float scale) { _scale = scale; }
	void setBase(float base) { _base = base; }
	void setOffset(int32 offset) { _offset = offset; }
	void setCounter(int32 counter) { _counter = counter; }

protected:
	Persist *_persist;
	int32 _stage;
	const float *_steps;
	float _scale;
	float _base;
	int32 _offset;
	int32 _counter;
};

class PersistSaveProgress : public PersistProgress {
public:
	PersistSaveProgress(Persist *persist, int32 stage, const float *steps);
	~PersistSaveProgress() override;

	void step() override;
	void beginStage(int32 count);
};

class PersistLoadProgress : public PersistProgress {
public:
	PersistLoadProgress(Persist *persist, int32 stage, const float *steps);
	~PersistLoadProgress() override;

	void step() override;
	void beginStage(int32 count);
};

} // End of namespace Gk3

#endif // GK3_PERSIST_PERSIST_PROGRESS_H
