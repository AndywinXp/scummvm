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

#ifndef GK3_PERSIST_SAVE_LOAD_REPORTER_H
#define GK3_PERSIST_SAVE_LOAD_REPORTER_H

#include "common/scummsys.h"

namespace Gk3 {

class SaveLoadReporter {
public:
	SaveLoadReporter();
	virtual ~SaveLoadReporter();

	virtual void setProgress(float progress) = 0;
	virtual void addWarning(const char *message) = 0;

	void reportSaveStageProgress(int32 stage, float fraction);
	void reportLoadStageProgress(int32 stage, float fraction);
	void reportWarning(const char *message);
	void reportProgress(float progress);

protected:
	float _progress;

private:
	static const float kSaveProgressStageBoundaries[7];
	static const float kLoadProgressStageBoundaries[9];
};

} // End of namespace Gk3

#endif // GK3_PERSIST_SAVE_LOAD_REPORTER_H
