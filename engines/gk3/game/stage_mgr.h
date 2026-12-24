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

#ifndef GK3_GAME_STAGE_MGR_H
#define GK3_GAME_STAGE_MGR_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/game/character_data_mgr.h"
#include "gk3/game/floor_map.h"
#include "gk3/game/footstep_map.h"
#include "gk3/game/std_deque.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class CharacterData;
class ClassInfo;
class FaceData;
class Notify;
class Persist;
class SceneLoad;
class Stage;
class StageCallbackData;
class StageTimer;

class StageMgr : public GNotifyTarget {
public:
	StageMgr();
	explicit StageMgr(int dynamicCtor);
	~StageMgr() override;

	void onNotifyTarget(int code) override;

	void resetState();
	void computeMaxSceneDataDepth();
	void loadStaticData();
	int startNewGame(const Notify *notify);
	int setLocation(int location, int timeblock, bool force, const Notify *notify);
	void refreshEgo();
	static int setDiscForTimeblock(int timeblock);
	int changeLocationFromCallback(const StageCallbackData *data);
	void clearTimeblockState();
	static void stopSoundsByType(int mask, int fadeMs);
	static bool stopIfSoundTypeMatches(int soundId, int channel);
	static int getEgoForTimeblock(int timeblock);
	bool startTimer(int noun, int verb, int period);
	RefPtr<CharacterData> findCharacter(const char *name);
	RefPtr<FaceData> findFace(const char *name);

	Stage *getStage() const { return _stage.stage; }
	int getCurrentLocation() const { return _currentLocation; }
	int getCurrentTime() const { return _currentTime; }
	int getLastLocation() const { return _lastLocation; }
	int getLastTime() const { return _lastTime; }
	int getEgo() const { return _ego; }
	bool isInitialized() const { return _initialized; }
	bool getPreventVerbCancel() const { return _preventVerbCancel; }
	void setPreventVerbCancel(bool value) { _preventVerbCancel = value; }
	bool getVerbModal() const { return _verbModal; }
	void setVerbModal(bool value) { _verbModal = value; }
	FloorMap *getFloorMap() { return &_floorMap; }
	FootstepMap *getFootsteps() { return &_footsteps; }
	FootstepMap *getFootscuffs() { return &_footscuffs; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(StageMgr *object, Persist *persist, int version);
	static StageMgr *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	friend class App;

	class OwnedStage {
	public:
		OwnedStage() : stage(nullptr) {}
		~OwnedStage();

		Stage *stage;

	private:
		OwnedStage(const OwnedStage &other);
		OwnedStage &operator=(const OwnedStage &other);
	};

	void endSceneLoad(int location, uint32 frame);
	void beginSceneLoad(int location, uint32 frame);
	void purgeOldestSceneLoad();
	int changeLocation(int location, int timeblock, bool force, const Notify *notify, bool functor);
	void leaveScene();
	void enterScene();
	void deleteAllStageTimers();
	bool persistTimers(Persist *persist, const char *name, int32 kind);
	static void snapshotScreenForTransition();
	static void sendInterfaceEvent(int eventId);

	OwnedStage _stage;
	int _currentLocation;
	int _currentTime;
	int _lastLocation;
	int _lastTime;
	int _ego;
	bool _initialized;
	Common::Array<StageTimer *> _timers;
	bool _preventVerbCancel;
	bool _verbModal;
	int32 _sceneDataMaxDepth;
	StdDeque<SceneLoad *> _sceneDataLoadTimes;
	CharacterDataMgr _characterData;
	FloorMap _floorMap;
	FootstepMap _footsteps;
	FootstepMap _footscuffs;
};

} // End of namespace Gk3

#endif // GK3_GAME_STAGE_MGR_H
