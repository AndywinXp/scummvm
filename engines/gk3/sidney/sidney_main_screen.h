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

#ifndef GK3_SIDNEY_SIDNEY_MAIN_SCREEN_H
#define GK3_SIDNEY_SIDNEY_MAIN_SCREEN_H

#include "gk3/base/g_notify_target.h"
#include "gk3/interface/button.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/sidney/auto_input_dialog.h"
#include "gk3/sidney/sidney_button.h"
#include "gk3/sidney/sidney_status_message.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Persist;
class SidneyListBox;
class SidneyMgr;
class Timer;

class SidneyMainScreen : public ParentControl, public GNotifyTarget {
public:
	SidneyMainScreen();
	explicit SidneyMainScreen(int dynamicCtor);
	~SidneyMainScreen() override;

	void onNotifyTarget(int code) override;
	void onLayerActivated(Layer *layer, Layer *other) override;
	void draw(int surface, const RectList *clip) override;

	void onScreenShown();
	void startAddData();
	void startScanner();
	void processScanResult();
	void addScannedItem();
	void showFileList();

	static void awardScanScore(int scanId);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyMainScreen *object, Persist *persist, int version);
	static SidneyMainScreen *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	SpriteControl _background;
	SidneyListBox *_fileList;
	Button _addDataButton;
	Button _analyzeButton;
	Button _emailButton;
	Button _makeIdButton;
	Button _searchButton;
	Button _suspectsButton;
	Button _translateButton;
	Button _filesButton;
	SidneyButton _exitButton;
	SidneyStatusMessage _statusMessage;
	AutoInputDialog _addDataDialog;
	Timer *_timer;
	bool _scanning;
	SidneyMgr *_sidneyMgr;
	ConfigFile *_sidneyText;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_MAIN_SCREEN_H
