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

#ifndef GK3_GAME_ACTION_NODES_H
#define GK3_GAME_ACTION_NODES_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/math_types.h"
#include "gk3/game/control_nodes.h"
#include "gk3/game/script_record.h"
#include "gk3/game/std_deque.h"
#include "gk3/graphics/surface_processors.h"

namespace Gk3 {

class ActionEntry;
class ActionParams;
class CaseNode;
class ClassInfo;
class CountedProgressScreen;
class GConfigFile;
class GSurface;
class PathLink;
class Persist;
class VerbNode;

class AnimNode : public ScrNode {
public:
	AnimNode(const char *animName, int randFreq, bool allowMove, int reg);
	explicit AnimNode(uint32 dynamicCtor);
	~AnimNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AnimNode *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static AnimNode *createInstance();
	static ClassInfo *initClassInfo();

protected:
	friend class AutoScript;

	int _anim;
	int _randFreq;
	bool _allowMove;
	int _reg;
};

class ChooseWalkNode : public ScrNode {
public:
	explicit ChooseWalkNode(const Common::Array<Common::String> &positions);
	explicit ChooseWalkNode(uint32 dynamicCtor);
	~ChooseWalkNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ChooseWalkNode *object, Persist *persist, int version);
	static ChooseWalkNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

	const Common::String *pickPosition();

protected:
	friend class AutoScript;

	int randomInRange(int low, int high);

	Common::Array<Common::String> _positions;
	int _lastIndex;
};

class ClearMoodNode : public ScrNode {
public:
	ClearMoodNode();
	explicit ClearMoodNode(uint32 dynamicCtor);
	~ClearMoodNode() override;

	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClearMoodNode *createInstance();
	static ClassInfo *initClassInfo();
};

class GlanceNode : public ScrNode {
public:
	GlanceNode(int x, int y, int duration);
	GlanceNode(const Point *left, const Point *right, int duration);
	explicit GlanceNode(uint32 dynamicCtor);
	~GlanceNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GlanceNode *object, Persist *persist, int version);
	static GlanceNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	friend class AutoScript;

	int _x;
	int _y;
	int _duration;
	Point _left;
	Point _right;
};

class LocationNode : public ScrNode {
public:
	explicit LocationNode(int location);
	explicit LocationNode(uint32 dynamicCtor);
	~LocationNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(LocationNode *object, Persist *persist, int version);
	static LocationNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	friend class AutoScript;

	int _location;
};

class LookAtNode : public ScrNode {
public:
	LookAtNode(const char *noun, const char *lookSpec, float duration);
	explicit LookAtNode(uint32 dynamicCtor);
	~LookAtNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(LookAtNode *object, Persist *persist, int version);
	static LookAtNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	friend class AutoScript;

	Common::String _lookSpec;
	Common::String _noun;
	float _duration;
};

class NewIdleNode : public ScrNode {
public:
	explicit NewIdleNode(const char *script);
	explicit NewIdleNode(uint32 dynamicCtor);
	~NewIdleNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(NewIdleNode *object, Persist *persist, int version);
	static NewIdleNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	friend class AutoScript;

	Common::String _script;
};

class NounNode {
public:
	NounNode(int keyNoun, int sourceNoun, int verbId, int caseNumber, const ActionParams *actionParams);
	explicit NounNode(int dynamicCtor);
	~NounNode();

	void addAction(int sourceNoun, int verbId, int caseNumber, const ActionParams *actionParams);
	void resetCursor();
	int nextVerb();
	int getNextVerbWithAction();
	bool getNextAction(ActionEntry *entry);
	bool findAction(int verbId, ActionEntry *entry);
	bool findActionByCase(int verbId, int caseNumber, ActionEntry *entry);
	int32 collectScripts(ScriptRecordMap *scripts);
	void verifyScripts(CountedProgressScreen *progress, ScriptRecordMap *scripts);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(NounNode *object, Persist *persist, int version);
	static NounNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

	int noun;
	VerbNode *verbList;
	NounNode *next;
	int latestVerb;
};

class PathNode {
public:
	PathNode();
	explicit PathNode(int dynamicCtor);
	~PathNode();

	void setName(const Common::String &name) { _locationName = name; }
	const Common::String &getName() const { return _locationName; }
	void setLocation(int32 x, int32 y);
	const Point &getLocation() const { return _location; }
	void addLink(PathLink *link) { _linkList.push_back(link); }
	const StdDeque<PathLink *> &getLinks() const { return _linkList; }
	PathLink *findLink(const Common::String &name) const;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(PathNode *object, Persist *persist, int version);
	static PathNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Common::String _locationName;
	Point _location;
	StdDeque<PathLink *> _linkList;
};

class ResetIPOSNode : public ScrNode {
public:
	explicit ResetIPOSNode(const char *position);
	explicit ResetIPOSNode(uint32 dynamicCtor);
	~ResetIPOSNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ResetIPOSNode *object, Persist *persist, int version);
	static ResetIPOSNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	friend class AutoScript;

	Common::String _position;
};

class SetMoodNode : public ScrNode {
public:
	explicit SetMoodNode(const char *mood);
	explicit SetMoodNode(uint32 dynamicCtor);
	~SetMoodNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SetMoodNode *object, Persist *persist, int version);
	static SetMoodNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	friend class AutoScript;

	Common::String _mood;
};

class SndTrackNode {
public:
	enum NodeType {
		kNodeSound = 1,
		kNodeWait = 2,
		kNodePrs = 3
	};

	explicit SndTrackNode(int type);
	virtual ~SndTrackNode();

	virtual void save(GConfigFile *file) = 0;
	virtual void preload(int channelType);

	int getType() const { return _type; }
	bool isDeleteWhenDone() const { return _deleteWhenDone; }
	void setDeleteWhenDone(bool deleteWhenDone) { _deleteWhenDone = deleteWhenDone; }

protected:
	int _type;
	bool _deleteWhenDone;
};

class SpriteNode {
public:
	SpriteNode(int type, int flags);
	virtual ~SpriteNode();

	virtual bool setRect(const Rect *rect);
	virtual bool setSourceRect(const Rect *rect);
	virtual void moveTo(const Point *position);
	virtual void adjustHideCount(bool show);

	void addChild(SpriteNode *child);
	void setSpriteHandle(int handle);
	void setColorKey(const BlitFx *colorKey);
	void clearColorKey();
	void moveBy(int32 deltaX, int32 deltaY);
	void markDirty();
	bool needsRedraw();
	bool redraw(GSurface *surface, bool force);
	bool drawSelf(GSurface *surface);
	SpriteNode *getEffectiveParent();
	const Rect *getParentRect();
	bool anyDescendantNeedsRedraw();
	bool isDrawable();

	int getSpriteHandle() const { return _spriteHandle; }
	const Rect *getRect() const { return &_rect; }
	const Rect *getSourceRect() const { return &_sourceRect; }
	int getHideCount() const { return _hideCount; }

protected:
	int _type;
	uint32 _flags;
	int _spriteHandle;
	BlitFx _colorKey;
	bool _colorKeyEnabled;
	Rect _rect;
	Rect _sourceRect;
	bool _dirty;
	int _hideCount;
	SpriteNode *_parent;
	Common::Array<SpriteNode *> _children;
};

class StopLookAtNode : public ScrNode {
public:
	StopLookAtNode();
	explicit StopLookAtNode(uint32 dynamicCtor);
	~StopLookAtNode() override;

	static StopLookAtNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);
};

class TurnHeadNode : public ScrNode {
public:
	TurnHeadNode(int x, int y, int durationMs);
	explicit TurnHeadNode(uint32 dynamicCtor);
	~TurnHeadNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(TurnHeadNode *object, Persist *persist, int version);
	static TurnHeadNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	friend class AutoScript;

	int _x;
	int _y;
	int _durationMs;
};

class VerbNode {
public:
	VerbNode(int nounId, int verbId, int caseNumber, const ActionParams *actionParams);
	explicit VerbNode(int dynamicCtor);
	~VerbNode();

	bool hasActiveCase();
	void addCase(int nounId, int caseNumber, const ActionParams *actionParams);
	bool getActiveCase(ActionEntry *entry);
	bool getCase(int caseNumber, ActionEntry *entry);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(VerbNode *object, Persist *persist, int version);
	static VerbNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

	int noun;
	int verb;
	CaseNode *caseList;
	VerbNode *next;
};

class WalkToNode : public ScrNode {
public:
	explicit WalkToNode(const char *position);
	WalkToNode(float x, float y, float z);
	explicit WalkToNode(uint32 dynamicCtor);
	~WalkToNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(WalkToNode *object, Persist *persist, int version);
	static WalkToNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	friend class AutoScript;

	Common::String _position;
	Vec3 _point;
};

} // End of namespace Gk3

#endif // GK3_GAME_ACTION_NODES_H
