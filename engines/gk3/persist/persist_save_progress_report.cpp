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

#include "common/debug.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/interface/progress_screen.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_progress.h"
#include "gk3/persist/save_load_progress.h"
#include "gk3/persist/save_load_reporter.h"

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

SaveLoadProgress::SaveLoadProgress(bool isSave) : _isSave(isSave), _warningCount(0) {
	_progressScreen = new ProgressScreen();

	int background = g_engine->getSprite(isSave ? "progress_save_screen" : "progress_load_screen", 0, 0);
	int slider = g_engine->getSprite("progress_slider", 0, 0);
	Rect sliderRect(40, 99, 553, 149);

	_progressScreen->setBackground(background);
	_progressScreen->setSlider(slider, &sliderRect);
	_progressScreen->show();
}

SaveLoadProgress::~SaveLoadProgress() {
	_progressScreen->hide();
	delete _progressScreen;
}

void SaveLoadProgress::setProgress(float progress) {
	_progressScreen->setProgress(progress);
}

void SaveLoadProgress::addWarning(const char *message) {
	_warningCount++;
	_log += message;
	_log += "\n";
}

void SaveLoadProgress::reportWarnings(const char *fileName, bool binary) {
	const char *modeText = binary ? "binary" : "text";

	if (_warningCount <= 0) {
		debug("File '%s' %s in %s mode with no warnings", fileName, _isSave ? "saved" : "loaded", modeText);
		return;
	}

	warning("While %s file '%s' in %s mode %d warnings were logged:\n\n%s\n", _isSave ? "saving" : "loading", fileName, modeText, _warningCount, _log.c_str());
	Common::String verb = Gk3Engine::toUtf8(Gk3Engine::getExeString(_isSave ? 0x13CF : 0x13D0));
	Common::String format = Gk3Engine::toUtf8(Gk3Engine::getExeString(0x13D1));

	Common::String text;
	int slot = 0;

	for (uint i = 0; i < format.size(); i++) {
		if (format[i] != '%' || i + 1 >= format.size()) {
			text += format[i];
			continue;
		}

		i++;

		if (format[i] == '%') {
			text += '%';
		} else if (format[i] == 's') {
			if (slot == 0)
				text += verb;
			else if (slot == 1)
				text += fileName;
			else
				warning("SaveLoadProgress::reportWarnings(): argument %d of the warning box is not a string", slot + 1);

			slot++;
		} else if (format[i] == 'd') {
			if (slot == 0)
				text += Common::String::format("%d", (int32)(intptr)verb.c_str());
			else if (slot == 1)
				text += Common::String::format("%d", (int32)(intptr)fileName);
			else if (slot == 2)
				text += Common::String::format("%d", _warningCount);
			else
				warning("SaveLoadProgress::reportWarnings(): argument %d of the warning box does not exist", slot + 1);

			slot++;
		} else {
			text += '%';
			text += format[i];
		}
	}

	g_engine->errorBox(text);
}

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
