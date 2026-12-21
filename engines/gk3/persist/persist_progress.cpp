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

#include "gk3/persist/persist.h"
#include "gk3/persist/persist_progress.h"

namespace Gk3 {

PersistProgress::PersistProgress(Persist *persist, int32 stage, const float *steps) : _persist(persist), _stage(stage), _steps(steps), _scale(0.0f), _base(0.0f), _offset(0), _counter(0) {
}

PersistProgress::~PersistProgress() {
}

PersistSaveProgress::PersistSaveProgress(Persist *persist, int32 stage, const float *steps) : PersistProgress(persist, stage, steps) {
	_persist->reportSaveProgress(_stage, 0.0f);
}

PersistSaveProgress::~PersistSaveProgress() {
	_persist->reportSaveProgress(_stage, 1.0f);
}

void PersistSaveProgress::step() {
	int32 position = _counter + _offset;

	_counter++;

	float fraction = (double)position * _scale + _base;

	_persist->reportSaveProgress(_stage, fraction);
}

void PersistSaveProgress::beginStage(int32 count) {
	_persist->reportSaveProgress(_stage, _steps[0]);

	if (count > 0)
		_scale = ((double)_steps[1] - _steps[0]) / (double)count;
	else
		_scale = 0.0f;

	_base = _steps[0];
	_steps++;
}

PersistLoadProgress::PersistLoadProgress(Persist *persist, int32 stage, const float *steps) : PersistProgress(persist, stage, steps) {
	_persist->reportLoadProgress(_stage, 0.0f);
}

PersistLoadProgress::~PersistLoadProgress() {
	_persist->reportLoadProgress(_stage, 1.0f);
}

void PersistLoadProgress::step() {
	int32 position = _counter + _offset;

	_counter++;

	float fraction = (double)position * _scale + _base;

	_persist->reportLoadProgress(_stage, fraction);
}

void PersistLoadProgress::beginStage(int32 count) {
	_persist->reportLoadProgress(_stage, _steps[0]);

	if (count > 0)
		_scale = ((double)_steps[1] - _steps[0]) / (double)count;
	else
		_scale = 0.0f;

	_base = _steps[0];
	_steps++;
}

} // End of namespace Gk3
