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
#include "gk3/persist/save_load_progress.h"

namespace Gk3 {

const char SaveLoadProgress::kSavingText[] = "saving";
const char SaveLoadProgress::kLoadingText[] = "loading";
const char SaveLoadProgress::kWarningBoxFormat[] = "While %s file '%s', %d warnings were logged. System may be unstable.\n\nWarnings have been logged to the error file.";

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
	g_engine->errorBox(Common::String::format(kWarningBoxFormat, _isSave ? kSavingText : kLoadingText, fileName, _warningCount));
}

} // End of namespace Gk3
