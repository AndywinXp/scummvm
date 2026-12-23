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

#ifndef GK3_GAME_SIF_DATA_H
#define GK3_GAME_SIF_DATA_H

#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/config/string_less_no_case.h"
#include "gk3/game/actor_spec.h"
#include "gk3/game/camera_bounds.h"
#include "gk3/game/camera_spec.h"
#include "gk3/game/dialogue_cam_spec.h"
#include "gk3/game/inspect_cam_spec.h"
#include "gk3/game/listener_spec.h"
#include "gk3/game/position_spec.h"
#include "gk3/game/region_spec.h"
#include "gk3/game/std_deque.h"
#include "gk3/game/transition_spec.h"
#include "gk3/game/trigger_spec.h"
#include "gk3/graphics/boundary.h"
#include "gk3/graphics/global_light.h"
#include "gk3/graphics/model_group.h"
#include "gk3/graphics/model_spec.h"

namespace Gk3 {

class ActionData;
class ClassInfo;
class ConversationMgr;
class NounList;
class Persist;
class Scene;
class SceneData;
class Stage;

class SifData {
public:
	SifData(int location, int timeblock, NounList *nouns, ActionData *actions);
	explicit SifData(bool dynamicCtor);
	~SifData();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SifData *object, Persist *persist, int version);
	static SifData *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

	static bool parseActorSpec(char *line, ActorSpec *spec);
	static bool parseModelSpec(char *line, ModelSpec *spec);
	static bool parsePositionSpec(char *line, PositionSpec *spec);

private:
	friend class ConversationMgr;
	friend class Scene;
	friend class SceneData;
	friend class Stage;

	typedef bool (SifData::*LineParser)(char *line);

	struct SectionEntry {
		const char *name;
		LineParser parser;
	};

	static const SectionEntry kSections[16];

	bool loadFile(const char *fileName, bool reportMissing);
	void checkPositionCameras();
	bool evalHeaderFlags(const char *flags);
	bool evalHeaderSheep(const char *code);

	bool parseGeneralLine(char *line);
	bool parseActorLine(char *line);
	bool parseModelLine(char *line);
	bool parseGroupLine(char *line);
	bool parseInspectCameraLine(char *line);
	bool parseRoomCameraLine(char *line);
	bool parseCinematicCameraLine(char *line);
	bool parseDialogueCameraLine(char *line);
	bool parsePositionLine(char *line);
	bool parseRegionLine(char *line);
	bool parseTriggerLine(char *line);
	bool parseListenerLine(char *line);
	bool parseAmbientLine(char *line);
	bool parseActionFileLine(char *line);
	bool parseInsetFileLine(char *line);
	bool parseTransitionLine(char *line);

	static int32 splitLineTokens(char *line, bool *overflow);
	static bool isUnsetPosition(const Vec3 &position);

	NounList *_nouns;
	ActionData *_actions;
	Common::String _netPath;
	Common::String _sceneModel;
	float _frontClip;
	float _backClip;
	Common::String _floorName;
	Boundary _boundary;
	CameraBounds _camBounds;
	GlobalLight _globalLight;
	Common::String _skyNames[6];
	bool _useSkybox;
	float _defaultFov;
	int _sceneType;
	StdDeque<ActorSpec> _actors;
	ActorSpec _ego;
	StdDeque<ModelSpec> _models;
	StdDeque<InspectCamSpec> _inspectCams;
	StdDeque<CameraSpec> _roomCams;
	Common::String _defaultCam;
	StdDeque<CameraSpec> _cineCams;
	StdDeque<DialogueCamSpec> _dlgCams;
	StdDeque<PositionSpec> _positions;
	StdDeque<RegionSpec> _regions;
	StdDeque<TriggerSpec> _triggers;
	StdDeque<Common::String> _soundTracks;
	StdDeque<Common::String> _actionFiles;
	StdDeque<Common::String> _insetFiles;
	StdDeque<ListenerSpec> _listeners;
	StdDeque<TransitionSpec> _transitions;
	Common::StableMap<Common::String, ModelGroup, StringLessNoCase> _groups;
	StdDeque<Common::String> _cameraLabels;
};

} // End of namespace Gk3

#endif // GK3_GAME_SIF_DATA_H
