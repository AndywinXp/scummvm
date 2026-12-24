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

#ifndef GK3_GAME_SND_TRACK_H
#define GK3_GAME_SND_TRACK_H

#include "common/array.h"
#include "common/list.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/notify_targets.h"
#include "gk3/game/action_nodes.h"
#include "gk3/game/c_script.h"
#include "gk3/sound/sound.h"

namespace Gk3 {

class ClassInfo;
class GConfigFile;
class Notify;
class Persist;
class SndTrackNode;
class SndTrackSound;
class SndTrackWait;
class SoundTrackPauseCookie;

class SndTrack : public CScript {
public:
	enum SoundType {
		kSoundTypeSfx = 1,
		kSoundTypeAmbient = 2,
		kSoundTypeMusic = 4,
		kSoundTypeDialogue = 8
	};

	typedef Common::List<SndTrackNode *> NodeList;
	typedef NodeList::iterator NodeIterator;

	explicit SndTrack(const char *name);
	explicit SndTrack(int dynamicCtor);
	~SndTrack() override;

	using CScript::stop;

	void start() override;
	virtual void stop(const Notify *notify);
	virtual void stopSound(bool immediate);
	void onNotifyTarget(int code) override;
	int runStep(int step) override;

	void load(GConfigFile *config);
	void save(GConfigFile *config);
	void preloadFirstNode();
	int getCurrentNodeIndex();
	NodeIterator getNodeIterator(int nodeIndex);

	const Common::String &getTrackName() const { return _trackName; }
	int getSoundType() const { return _soundType; }
	bool isStopping() const { return _stopping; }

	static const char *soundTypeToString(int soundType);
	static bool stringToSoundType(const char *text, int *soundType);

	static SndTrack *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	static SndTrackSound *readSoundNode(GConfigFile *config);
	static SndTrackWait *readWaitNode(GConfigFile *config);

	void readSoundSection(GConfigFile *config);
	void readPrsSection(GConfigFile *config);
	void readWaitSection(GConfigFile *config);
	void readHeaderAndRestoreState(GConfigFile *config);
	void playNextNode();
	void updateFollowedSound();
	void finish();
	void fireNotify(const Notify *notify);
	SndTrackNode *advanceToNextNode();
	bool hasCurrentNode() const;

	Common::String _trackName;
	int _soundType;
	bool _stopping;
	SndTrackSound *_currentSound;
	NodeIterator _currentNode;
	Notify _doneNotify;
	NodeList _nodeList;
};

class SndTrackPrs : public SndTrackNode {
public:
	SndTrackPrs();
	~SndTrackPrs() override;

	void save(GConfigFile *file) override;

	SndTrackSound *pickRandomSound();
	int32 getSoundCount() const;
	int32 indexOfSound(const SndTrackSound *sound) const;
	SndTrackSound *getSound(int index) const;
	void addSound(SndTrackSound *sound) { _sounds.push_back(sound); }

private:
	Common::Array<SndTrackSound *> _sounds;
};

class SndTrackSound : public SndTrackNode {
public:
	SndTrackSound();
	SndTrackSound(const SoundSpec &spec, const char *name);
	~SndTrackSound() override;

	void save(GConfigFile *file) override;
	void preload(int channelType) override;
	virtual void saveAs(const char *section, GConfigFile *file);

	void setSpec(const SoundSpec &spec);
	bool passesRandomCheck();

	SoundSpec *getSpec() { return &_spec; }

private:
	SoundSpec _spec;
};

class SndTrackWait : public SndTrackNode {
public:
	SndTrackWait();
	~SndTrackWait() override;

	void save(GConfigFile *file) override;

	int getMinWaitMs() const { return _minWaitMs; }
	void setMinWaitMs(int minWaitMs) { _minWaitMs = minWaitMs; }
	int getMaxWaitMs() const { return _maxWaitMs; }
	void setMaxWaitMs(int maxWaitMs) { _maxWaitMs = maxWaitMs; }
	int getRepeat() const { return _repeat; }
	void setRepeat(int repeat) { _repeat = repeat; }
	int getRandom() const { return _random; }
	void setRandom(int random) { _random = random; }

private:
	int _minWaitMs;
	int _maxWaitMs;
	int _repeat;
	int _random;
};

class SoundTrackMgr : public BroadcastTarget {
public:
	SoundTrackMgr();
	explicit SoundTrackMgr(int dynamicCtor);
	~SoundTrackMgr() override;

	void onEvent(int id) override;

	void init();
	void stopTracksOfType(int typeMask, const Notify *notify);
	void stopAllTracks();
	void destroyAllTracks();
	void startAllTracks();
	void playTrack(const char *name, bool startNow);
	void stopTrack(const char *name, const Notify *notify);
	void fadeOutTrack(const char *name);
	void resumeTrack(const char *name);
	void destroyTrack(SndTrack *track);
	void pauseTracks(SoundTrackPauseCookie *cookie, int typeMask, bool stopNow);
	void resumeTracks(SoundTrackPauseCookie *cookie);
	SndTrack *findActiveTrack(const char *name);
	SndTrack *findPreloadedTrack(const char *name);
	void addTrack(SndTrack *track, bool startNow);
	SndTrack *getOrLoadTrack(const char *name);
	void preloadTrack(const char *name);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SoundTrackMgr *object, Persist *persist, int version);
	static SoundTrackMgr *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	static SndTrack *loadTrack(const char *name);
	static SndTrack *findTrackInList(const char *name, const Common::List<SndTrack *> &tracks);
	static bool listLacksTrack(const Common::List<SndTrack *> &tracks, const SndTrack *track);
	static Common::String appendStkExtension(const char *name);

	Common::List<SndTrack *> _activeTracks;
	Common::List<SndTrack *> _preloadedTracks;
	SoundTrackPauseCookie *_persistCookie;
};

} // End of namespace Gk3

#endif // GK3_GAME_SND_TRACK_H
