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

#include "gk3/persist/save_load_reporter.h"

namespace Gk3 {

const float SaveLoadReporter::kSaveProgressStageBoundaries[7] = {
	0.0f, 0.05f, 0.2f, 0.25f, 0.95f, 1.0f, 1.0f
};

const float SaveLoadReporter::kLoadProgressStageBoundaries[9] = {
	0.0f, 0.05f, 0.1f, 0.15f, 0.2f, 0.3f, 0.95f, 1.0f, 1.0f
};

SaveLoadReporter::SaveLoadReporter() : _progress(0.0f) {
}

SaveLoadReporter::~SaveLoadReporter() {
}

void SaveLoadReporter::reportSaveStageProgress(int32 stage, float fraction) {
	if (stage < 0 || stage > 5) {
		warning("SaveLoadReporter::reportSaveStageProgress(): stage %d out of range", stage);
		return;
	}

	float progress = ((double)kSaveProgressStageBoundaries[stage + 1] - kSaveProgressStageBoundaries[stage]) * fraction + kSaveProgressStageBoundaries[stage];

	reportProgress(progress);
}

void SaveLoadReporter::reportLoadStageProgress(int32 stage, float fraction) {
	if (stage < 0 || stage > 7) {
		warning("SaveLoadReporter::reportLoadStageProgress(): stage %d out of range", stage);
		return;
	}

	float progress = ((double)kLoadProgressStageBoundaries[stage + 1] - kLoadProgressStageBoundaries[stage]) * fraction + kLoadProgressStageBoundaries[stage];

	reportProgress(progress);
}

void SaveLoadReporter::reportWarning(const char *message) {
	addWarning(message);
}

void SaveLoadReporter::reportProgress(float progress) {
	const float step = 0.025f;
	double quantized = (double)(int32)(int64)((double)progress / step + 0.5) * step;

	if (quantized > _progress) {
		_progress = quantized;
		setProgress(_progress);
	}
}

} // End of namespace Gk3
