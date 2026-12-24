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

#ifndef GK3_GAME_DRIVING_LAYER_H
#define GK3_GAME_DRIVING_LAYER_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/notify_targets.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/text_controls.h"

namespace Gk3 {

class ClassInfo;
class DrivingHotspot;
class Notify;
class PathFollower;
class PathNode;
class PathSegment;
class Persist;

class DrivingLayer : public Layer, public GNotifyTarget {
public:
	DrivingLayer();
	explicit DrivingLayer(int dynamicCtor);
	~DrivingLayer() override;

	void onNotifyTarget(int code) override;
	void onEvent(int id) override;
	void onLayerActivated(Layer *layer, Layer *other) override;
	void onLayerDeactivated(Layer *layer, Layer *other) override;
	void update(uint32 now) override;
	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;

	void scaleToScreen();
	void showHints();
	void setHotspotHint(int location, bool hint);
	void setupMap();
	void syncHotspotControls();
	void startFollowMode(int mode);
	void addSegment(PathSegment *segment);
	void addNode(PathNode *node);
	void addFollower(PathFollower *follower);
	void clearFollowers();
	void loadPathData();
	PathSegment *findSegment(const Common::String &name);
	PathNode *findNode(const Common::String &name);

	void setFollowModeToBe(int mode) { _followModeToBe = mode; }
	int getFollowMode() const { return _followMode; }
	void setFollowMode(int mode) { _followMode = mode; }
	DrivingHotspot *getDestination(int index) const { return _destinations[index]; }
	void setNoGo(bool noGo) { _noGo = noGo; }
	void setPlaceToGoToAfterDialogue(int location) { _placeToGoToAfterDialogue = location; }

	static void storeDestinationIndex(int location);
	static bool playDialogueScript(const char *dialogueId, Notify *notify, int count, int flag);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(DrivingLayer *object, Persist *persist, int version);
	static DrivingLayer *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	void arriveOnMap(bool guardLocation, int notifyCode);
	void resetDestinations();

	PathFollower *_egoFollower;
	ColorControl _colorControl;
	SpriteControl _spriteControl;
	int _followModeToBe;
	int _followMode;
	int _followClock;
	int _startFollowClock;
	int _lastDestination;
	bool _noGo;
	bool _commentedOnSedan;
	int _lastTime;
	int _hintUnBlink;
	StdDeque<PathNode *> _nodeList;
	StdDeque<PathSegment *> _segmentList;
	StdDeque<PathFollower *> _followerList;
	bool _timeblockChangeCheckInMap;
	bool _timeblockChangeCheckBeforeMap;
	DrivingHotspot *_destinations[16];
	TextControl _textControl;
	int _placeToGoToAfterDialogue;
};

} // End of namespace Gk3

#endif // GK3_GAME_DRIVING_LAYER_H
