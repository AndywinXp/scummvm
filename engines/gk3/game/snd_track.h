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

#include "common/list.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/notify.h"
#include "gk3/game/c_script.h"

namespace Gk3 {

class ClassInfo;
class GConfigFile;
class SndTrackNode;
class SndTrackSound;
class SndTrackWait;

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

} // End of namespace Gk3

#endif // GK3_GAME_SND_TRACK_H
