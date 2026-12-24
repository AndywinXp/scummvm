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

#ifndef GK3_INTERFACE_TIME_BLOCK_LAYER_H
#define GK3_INTERFACE_TIME_BLOCK_LAYER_H

#include "gk3/base/notify_targets.h"
#include "gk3/base/timers.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/cycler_control.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/layers.h"

namespace Gk3 {

class Callback;
class ClassInfo;
class Persist;

class TimeBlockLayer : public Layer, public GNotifyTarget {
public:
	TimeBlockLayer();
	explicit TimeBlockLayer(int dynamicCtor);
	~TimeBlockLayer() override;

	void onEnable(int time) override;
	void onDisable(int time) override;
	void onLayerActivated(Layer *layer, Layer *other) override;
	void onLayerDeactivated(Layer *layer, Layer *other) override;
	void onEvent(int id) override;
	void draw(int surface, const RectList *clip) override;
	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;
	void onNotifyTarget(int message) override;

	void startTransition(Callback *callback, int enterTime, int exitTime, bool showButtons);
	void finishCallback(bool run);
	void playTimeBlockMovie(int which);
	void setShowTimeblock(bool show);
	void loadTimeBlockSprites();
	int getExitTime() const { return _exitTime; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(TimeBlockLayer *object, Persist *persist, int version);
	static TimeBlockLayer *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Button _buttonSave;
	Button _buttonContinue;
	Timer _timer;
	CyclerControl _cycler;
	ColorControl _colorLeft;
	ColorControl _colorRight;
	ColorControl _colorTop;
	ColorControl _colorBottom;
	Callback *_callback;
	bool _showTimeblock;
	bool _buttons;
	int _enterTime;
	int _exitTime;
	int _timeBlockSound;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_TIME_BLOCK_LAYER_H
