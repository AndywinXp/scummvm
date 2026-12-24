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

#ifndef GK3_INTERFACE_MOVIE_LAYER_H
#define GK3_INTERFACE_MOVIE_LAYER_H

#include "common/array.h"

#include "gk3/base/notify_targets.h"
#include "gk3/interface/layers.h"

namespace Gk3 {

class ClassInfo;
class ColorControl;
class GMovie;
class HideCursor;
class StateLock;

class MovieLayer : public Layer, public GNotifyTarget {
public:
	MovieLayer();
	explicit MovieLayer(int dynamicCtor);
	~MovieLayer() override;

	void dispatchEvent(const RefPtr<InterfaceEvent> &event) override;
	void onLayerOpening(Layer *layer, Layer *other) override;
	void onLayerActivated(Layer *layer, Layer *other) override;
	void onLayerDeactivated(Layer *layer, Layer *other) override;
	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;
	void onEnable(int now) override;
	void onDisable(int now) override;
	void update(uint32 now) override;
	void draw(int surface, const RectList *clip) override;
	int onChar(int key, int modifiers) override;
	void onNotifyTarget(int code) override;

	void play(const char *name, const Notify *notify, bool fullScreen, bool closeWhenDone, bool warnIfMissing);
	void closeMovie();
	void pauseMovie();
	void resumeMovie();
	bool isPaused();
	void getPlaybackTimes(int32 *playedMs, int32 *totalMs);
	void addBackgroundBar(const Rect *rect);
	void layoutMovie();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(MovieLayer *object, Persist *persist, int version);
	static MovieLayer *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	GMovie *_movie;
	bool _fullScreen;
	Notify _externalNotify;
	StateLock *_movieLock;
	HideCursor *_hideCursor;
	bool _closeWhenDone;
	bool _addedControls;
	int _subtitles;
	Common::Array<ColorControl *> _backgrounds;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_MOVIE_LAYER_H
