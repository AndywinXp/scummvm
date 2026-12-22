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

#ifndef GK3_ANIM_G_ANIM_H
#define GK3_ANIM_G_ANIM_H

#include "common/scummsys.h"

#include "gk3/anim/g_anim_action.h"
#include "gk3/anim/g_anim_action_list.h"
#include "gk3/anim/g_anim_event_list.h"
#include "gk3/anim/g_anim_events_x.h"
#include "gk3/base/matrix4x3.h"
#include "gk3/base/notify.h"
#include "gk3/base/ptr_array.h"
#include "gk3/base/vec3.h"
#include "gk3/graphics/g_morph.h"
#include "gk3/graphics/g_resource.h"

namespace Gk3 {

class GModel;
class GModelAction;
class GStream;
class Persist;

enum AnimFlags {
	kAnimFlagPaused = 0x1,
	kAnimFlagLoop = 0x2,
	kAnimFlagPlaying = 0x4,
	kAnimFlagInterpolate = 0x8,
	kAnimFlagSkipAdvance = 0x10,
	kAnimFlagOwnerAdvances = 0x20,
	kAnimFlagEventsOffWhileParsing = 0x40,
	kAnimFlagNeverLocked = 0x80,
	kAnimFlagNoFile = 0x100
};

class GAnim : public GResource {
public:
	typedef bool (*EventCallback)(GAnimEventsX *event, void *argument);

	GAnim(const char *name, int factoryId);
	GAnim(GAnim *source, const char *name, int typeMask);
	GAnim(void *unused, const char *name, int factoryId);
	~GAnim() override;

	int load() override;
	int unload() override;
	int lock() override;
	int unlock() override;
	bool isLocked() override;
	void serializeFields(Persist *persist) override;
	void postLoad(Persist *persist) override;
	const char *getTypeName() override;

	virtual GAnim *clone(const char *name, int typeMask);
	virtual void play(int loop, const Notify *notify);
	virtual void stop(int skipMask, int keepNotify);
	virtual void pause();
	virtual void resume();
	virtual void addEvent(GAnimEventsX *event);
	virtual int32 addAction(int32 frame, const char *actionName, const Matrix4x3 *transform, bool absolute);
	virtual void addEventLoaded(GAnimEventsX *event);
	virtual void addNotify(int32 frame, const char *text);
	virtual void addModelTexture(int32 frame, int model, int mesh, int group, int texture);
	virtual void addModelVisibility(int32 frame, int model, int mesh, int group, bool visible);
	virtual void addMorphEvent(int32 frame, int animHandle, int32 targetFrame, int32 frameCount);
	virtual void addNotifyRecord(int32 frame, const Notify *notify);
	virtual void addSound(int32 frame, int channelType, const char *name, int volume, bool positional, const Vec3 *position, int model, float minDistance, float maxDistance);
	virtual void addSceneTexture(int32 frame, int scene, const char *modelName, int texture);
	virtual void addSceneVisibility(int32 frame, int scene, const char *modelName, bool visible);
	virtual int checkSection(const char *sectionName);
	virtual int parseSection(GStream *stream, int32 *lineNumber, const char *sectionName);
	virtual int parseSectionLine(int32 frame, const char *sectionName, const char *rest);

	static const char *initDefaultExtension();
	static bool getDefaultInterpolation() { return _interpolationEnabled; }
	static void setDefaultInterpolation(bool enabled) { _interpolationEnabled = enabled; }

	int32 getFrameRate();
	void setInterpolationEnabled(bool enabled);
	void getActionTransform(Matrix4x3 *outTransform, const char *actionName, int32 frame, int mesh);
	void getModelActionTransform(Matrix4x3 *outTransform, GModel *model, int32 frame, int mesh);
	bool forEachEvent(EventCallback callback, int typeMask, void *argument);
	void getActionTargets(PtrArray *modelNames, PtrArray *kinds);
	GAnimAction *findActionEvent(GModel *model);
	GModelAction *findAction(GModel *model);
	void initModel(GModel *model);
	void advance(int32 elapsed, int8 skipMask);
	void advanceFrames(int32 frames, int8 skipMask);
	void advanceToFrame(int32 frame, int8 skipMask);
	int32 attachMorph(GMorph *morph);
	void detachMorph(GMorph *morph);
	void loadFile(int unused);
	void parse(GStream *stream, const char *fileName);
	void updateToFrame(float frame, int skipMask);
	void fireEventsAtFrame(int skipMask);
	void updateActions(float frame, int8 skipActions);
	void updateAction(float frame, GAnimAction *action);
	void stopEvents();
	void preloadEvents();
	int openFile(int *fileHandle, char *nameBuffer);
	int32 createAction(int32 frame, const char *actionName, const Matrix4x3 *transform, bool absolute);
	void loadActionsOnly();

	int parseHeader(GStream *stream, int32 *lineNumber);
	int parseActions(GStream *stream, int32 *lineNumber);
	int parseModelVisibility(GStream *stream, int32 *lineNumber);
	int parseModelTextures(GStream *stream, int32 *lineNumber);
	int parseMorphs(GStream *stream, int32 *lineNumber);
	int parseSceneVisibility(GStream *stream, int32 *lineNumber);
	int parseSceneTextures(GStream *stream, int32 *lineNumber);
	int parseSounds(GStream *stream, int32 *lineNumber);
	int parseNotify(GStream *stream, int32 *lineNumber);

	uint32 getFlags() const { return _flags; }
	void setFlags(uint32 flags) { _flags = flags; }
	int32 getCurFrame() const { return _curFrame; }
	int32 getNumFrames() const { return _numFrames; }
	void setNumFrames(int32 numFrames) { _numFrames = numFrames; }
	uint32 getRawFrameRate() const { return _frameRate; }
	void setFrameRate(uint32 frameRate) { _frameRate = frameRate; }
	int getFactoryId() const { return _factoryId; }
	const char *getExtension() const { return _extension; }
	void setExtension(const char *extension) { _extension = extension; }
	int32 getActionCount() const { return _actions.getCount(); }
	GAnimAction *getAction(int32 index);
	int32 getEventCount() const { return _events.getCount(); }
	GAnimEventsX *getEvent(int32 index);

protected:
	uint32 _flags;
	int32 _curFrame;
	float _interp;
	int32 _numFrames;
	uint32 _frameRate;
	int32 _elapsedTime;
	Notify _notify;
	int _factoryId;
	const char *_extension;
	GAnimEventList _events;
	GAnimActionList _actions;
	GMorphList _morphs;

private:
	void initMembers();

	static bool _interpolationEnabled;
	static const char *_defaultExtension;
};

} // End of namespace Gk3

#endif // GK3_ANIM_G_ANIM_H
