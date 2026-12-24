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

#ifndef GK3_ANIM_ANIM_SEQUENCES_H
#define GK3_ANIM_ANIM_SEQUENCES_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/graphics/surface_processors.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class GAnim;
class Persist;
class RectList;

class AnimSequence {
public:
	explicit AnimSequence(ConfigFile *config);
	explicit AnimSequence(int frameRate);
	explicit AnimSequence(uint32 dynamicCtor);
	AnimSequence(const AnimSequence &other);
	virtual ~AnimSequence();

	virtual void forceLoad();
	virtual void lock();
	virtual void unlock();
	virtual int32 getFrameCount() = 0;
	virtual Point *getCelSize(Point *out, int32 frame) = 0;
	virtual void draw(int surface, const Point *origin, const RectList *clip, int32 frame, const BlitFx *fx) = 0;
	virtual bool hitTest(const Point *point, int32 frame) = 0;
	virtual AnimSequence *clone() = 0;
	virtual void inheritLock(const AnimSequence *other);

	static AnimSequence *createFromData(ConfigFile *config);

	int32 getFrameRate() const { return _frameRate; }
	BlitFx *getBlitFx() { return &_blitFx; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AnimSequence *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();

protected:
	int32 _frameRate;
	BlitFx _blitFx;
	bool _locked;
};

class AnimSequencer : public BroadcastTarget {
public:
	AnimSequencer();
	explicit AnimSequencer(int dynamicCtor);
	~AnimSequencer() override;

	void update(uint32 now) override;

	void setSequence(AnimSequence *sequence);
	AnimSequence *getSequence() const { return _sequence; }
	int32 getCurrentFrame() const { return _currentFrame; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AnimSequencer *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();

private:
	AnimSequence *_sequence;
	int32 _currentFrame;
	uint32 _nextUpdate;
};

typedef GAnim *(*AnimCreator)(const char *name, int type, bool persistConstructor, void *extra);

struct AnimTypeEntry {
	int type = 0;
	AnimCreator create = nullptr;
	void *extra = nullptr;
};

class AnimTypeRegistry {
public:
	AnimTypeRegistry();

	GAnim *create(const char *name, int type, int persistConstructor);

	Common::Array<AnimTypeEntry> creators;
	bool hasDefaultType;
	int defaultType;
};

class SeriesSequence : public AnimSequence {
public:
	SeriesSequence(const SeriesSequence &other);
	explicit SeriesSequence(ConfigFile *config);
	explicit SeriesSequence(uint32 dynamicCtor);
	~SeriesSequence() override;

	void lock() override;
	void unlock() override;
	int32 getFrameCount() override;
	Point *getCelSize(Point *out, int32 frame) override;
	void draw(int surface, const Point *origin, const RectList *clip, int32 frame, const BlitFx *fx) override;
	bool hitTest(const Point *point, int32 frame) override;
	AnimSequence *clone() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SeriesSequence *object, Persist *persist, int version);
	static SeriesSequence *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Common::Array<int> _sprites;
};

class StripSequence : public AnimSequence {
public:
	StripSequence(const char *name, int32 frameCount, int32 frameRate);
	StripSequence(const StripSequence &other);
	explicit StripSequence(ConfigFile *config);
	explicit StripSequence(uint32 dynamicCtor);
	~StripSequence() override;

	void lock() override;
	void unlock() override;
	int32 getFrameCount() override;
	Point *getCelSize(Point *out, int32 frame) override;
	void draw(int surface, const Point *origin, const RectList *clip, int32 frame, const BlitFx *fx) override;
	bool hitTest(const Point *point, int32 frame) override;
	AnimSequence *clone() override;

	void setSpriteByName(const char *name, bool detectOrientation);
	Point *getCelOffset(Point *out, int32 frame);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(StripSequence *object, Persist *persist, int version);
	static StripSequence *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	int _strip;
	Point _celSize;
	int32 _frameCount;
	bool _horizontal;
};

} // End of namespace Gk3

#endif // GK3_ANIM_ANIM_SEQUENCES_H
