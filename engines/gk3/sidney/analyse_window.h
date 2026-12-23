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

#ifndef GK3_SIDNEY_ANALYSE_WINDOW_H
#define GK3_SIDNEY_ANALYSE_WINDOW_H

#include "gk3/base/g_notify_target.h"
#include "gk3/base/timer.h"
#include "gk3/interface/movie_control.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/sidney/zoom_window.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Persist;
class SidneyMapScreen;
class SidneyMgr;

class AnalyseWindow : public ParentControl, public GNotifyTarget {
public:
	AnalyseWindow();
	explicit AnalyseWindow(int dynamicCtor);
	~AnalyseWindow() override;

	void hide() override;
	void onNotifyTarget(int code) override;

	void initZoomWindow();
	void startGeometryAnalysis(int analysisType);
	void onTeniersMovieAEnded();
	void playTeniersMovieB();
	void onTeniersMovieBEnded();
	void showTeniersStageC();
	void playTeniersMovieD();
	void finishGeometryAnalysis(int analysisType);
	void startZoomAnalysis(int analysisType);
	void finishZoomAnalysis();
	void startParchment2Zoom();
	void finishParchment2Zoom();
	void setSubjectSprite(const char *name);
	void hideOverlay();
	void hideIfVisible();
	void setMapScreen(SidneyMapScreen *mapScreen);
	void setSidneyText(ConfigFile *sidneyText);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AnalyseWindow *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static AnalyseWindow *createInstance();
	static ClassInfo *initClassInfo();

private:
	SidneyMapScreen *_mapScreen;
	SidneyMgr *_sidneyMgr;
	ConfigFile *_sidneyFile;
	SpriteControl _subjectSprite;
	MovieControl _movie;
	SpriteControl _overlaySprite;
	ZoomWindow _zoomWindow;
	Timer _timer;
	uint32 _analysisType;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_ANALYSE_WINDOW_H
