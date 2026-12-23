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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/config/g_config_file.h"
#include "gk3/game/model_object.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/snd_track.h"
#include "gk3/game/snd_track_node.h"
#include "gk3/game/snd_track_prs.h"
#include "gk3/game/snd_track_sound.h"
#include "gk3/game/snd_track_wait.h"
#include "gk3/game/sound_track_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sound/g_sound_mgr.h"
#include "gk3/sound/sound_track_pause_cookie.h"

namespace Gk3 {

SndTrackNode::SndTrackNode(int type) : _type(type), _deleteWhenDone(false) {
}

SndTrackNode::~SndTrackNode() {
}

void SndTrackNode::preload(int channelType) {
}

SndTrackSound::SndTrackSound() : SndTrackNode(kNodeSound) {
}

SndTrackSound::SndTrackSound(const SoundSpec &spec, const char *name) : SndTrackNode(kNodeSound), _spec(name) {
	setSpec(spec);
}

SndTrackSound::~SndTrackSound() {
}

void SndTrackSound::preload(int channelType) {
	g_engine->getSoundMgr()->preloadSound(channelType, _spec.getName().c_str(), _spec.is3D() ? 1 : 0, false);
}

void SndTrackSound::setSpec(const SoundSpec &spec) {
	_spec = spec;
}

bool SndTrackSound::passesRandomCheck() {
	return _spec.getRandom() == 100 || g_engine->getRandomValue() % 100 <= _spec.getRandom();
}

void SndTrackSound::save(GConfigFile *file) {
	saveAs("Sound", file);
}

void SndTrackSound::saveAs(const char *section, GConfigFile *file) {
	SndTrackSound defaults;

	file->addSection(section);
	file->setString("Name", _spec.getName().c_str());

	if (defaults._deleteWhenDone != _deleteWhenDone)
		file->setInt("DeleteWhenDone", _deleteWhenDone);

	if (defaults._spec.getVolume() != _spec.getVolume())
		file->setFloat("Volume", _spec.getVolume());

	if (defaults._spec.getRepeat() != _spec.getRepeat())
		file->setInt("Repeat", _spec.getRepeat());

	if (defaults._spec.getRandom() != _spec.getRandom())
		file->setInt("Random", _spec.getRandom());

	if (defaults._spec.isLoop() != _spec.isLoop())
		file->setInt("Loop", _spec.isLoop());

	if (defaults._spec.getStopMethod() != _spec.getStopMethod())
		file->setInt("StopMethod", _spec.getStopMethod());

	if (defaults._spec.getFadeInMs() != _spec.getFadeInMs())
		file->setInt("FadeInMS", _spec.getFadeInMs());

	if (defaults._spec.getFadeOutMs() != _spec.getFadeOutMs())
		file->setInt("FadeOutMS", _spec.getFadeOutMs());

	if (defaults._spec.is3D() != _spec.is3D())
		file->setInt("3D", _spec.is3D());

	if (_spec.is3D()) {
		const Vec3 *defaultPosition = defaults._spec.getFixedPosition();
		const Vec3 *position = _spec.getFixedPosition();

		if (defaults._spec.getMinDist() != _spec.getMinDist())
			file->setFloat("MinDist", _spec.getMinDist());

		if (defaults._spec.getMaxDist() != _spec.getMaxDist())
			file->setFloat("MaxDist", _spec.getMaxDist());

		if (defaultPosition->x != position->x)
			file->setFloat("X", position->x);

		if (defaultPosition->y != position->y)
			file->setFloat("Y", position->y);

		if (defaultPosition->z != position->z)
			file->setFloat("Z", position->z);

		if (_spec.getFollowModel()) {
			char modelName[32];

			g_engine->getModelName(_spec.getFollowModel(), modelName, 32);
			file->setString("Follow", modelName);
		}
	}
}

SndTrackPrs::SndTrackPrs() : SndTrackNode(kNodePrs) {
}

SndTrackPrs::~SndTrackPrs() {
	for (uint32 i = 0; i < _sounds.size(); i++)
		delete _sounds[i];
}

void SndTrackPrs::save(GConfigFile *file) {
	if (_sounds.size() == 1) {
		_sounds[0]->saveAs("SOUND", file);
	} else {
		for (uint32 i = 0; i < _sounds.size(); i++)
			_sounds[i]->saveAs("PRS", file);
	}
}

SndTrackSound *SndTrackPrs::pickRandomSound() {
	if (getSoundCount() > 0) {
		int32 count = getSoundCount();
		SndTrackSound *sound = _sounds[g_engine->getRandomValue() % count];
		if (sound->passesRandomCheck())
			return sound;
	}

	return nullptr;
}

int32 SndTrackPrs::getSoundCount() const {
	return (int32)_sounds.size();
}

int32 SndTrackPrs::indexOfSound(const SndTrackSound *sound) const {
	int32 index = 0;
	while ((uint32)index < _sounds.size() && _sounds[index] != sound)
		index++;

	return index;
}

SndTrackSound *SndTrackPrs::getSound(int index) const {
	if (index < 0 || (uint32)index >= _sounds.size())
		return nullptr;

	// Index 1 returns the first sound and index n > 1 returns sound n - 1, as the original does
	if (index > 1)
		return _sounds[index - 1];

	return _sounds[0];
}

SndTrackWait::SndTrackWait() : SndTrackNode(kNodeWait), _minWaitMs(0), _maxWaitMs(0), _repeat(0), _random(100) {
}

SndTrackWait::~SndTrackWait() {
}

void SndTrackWait::save(GConfigFile *file) {
	SndTrackWait defaults;

	file->addSection("WAIT");

	if (defaults._minWaitMs != _minWaitMs)
		file->setInt("MinWaitMS", _minWaitMs);

	if (defaults._maxWaitMs != _maxWaitMs)
		file->setInt("MaxWaitMS", _maxWaitMs);

	if (defaults._repeat != _repeat)
		file->setInt("Repeat", _repeat);

	if (defaults._random != _random)
		file->setInt("Random", _random);
}

SndTrack::SndTrack(const char *name) : CScript(0, nullptr, g_engine->getApp()->getInterfaceMgr()->_pausingGlobalLayer), _trackName(name), _soundType(kSoundTypeMusic), _stopping(false), _currentSound(nullptr) {
	ClassInfo::registerObject("SndTrack", this);

	_doneNotify.setAutoSend(false);
}

SndTrack::SndTrack(int dynamicCtor) : CScript(dynamicCtor), _soundType(kSoundTypeMusic), _stopping(false), _currentSound(nullptr) {
	ClassInfo::registerObject("SndTrack", this);
}

SndTrack::~SndTrack() {
	ClassInfo::unregisterObject("SndTrack", this);

	for (NodeList::iterator it = _nodeList.begin(); it != _nodeList.end(); ++it)
		delete *it;

	_nodeList.clear();
	_doneNotify.postAndAssign(nullptr);
}

void *SndTrack::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SndTrack", kInstanceKindHeap);
}

ClassInfo *SndTrack::initClassInfo() {
	static const char *const parents[] = {"CScript"};

	return new ClassInfo("SndTrack", 3, 120, 500, reinterpret_cast<CreateInstanceFunction>(&SndTrack::createInstance), nullptr, nullptr, 1, parents);
}

SndTrack *SndTrack::createInstance() {
	return new SndTrack(0);
}

const char *SndTrack::soundTypeToString(int soundType) {
	switch (soundType) {
	case kSoundTypeSfx:
		return "SFX";
	case kSoundTypeAmbient:
		return "Ambient";
	case kSoundTypeMusic:
		return "Music";
	case kSoundTypeDialogue:
		return "Dialogue";
	default:
		break;
	}

	return "Unknown";
}

bool SndTrack::stringToSoundType(const char *text, int *soundType) {
	for (int type = kSoundTypeSfx; type <= kSoundTypeDialogue; type *= 2) {
		if (!scumm_stricmp(text, soundTypeToString(type))) {
			*soundType = type;
			return true;
		}
	}

	return false;
}

SndTrackSound *SndTrack::readSoundNode(GConfigFile *config) {
	const char *name = config->getString("Name", "");
	if (!name || !*name) {
		if (Gk3Engine::isDeveloperMode())
			warning("SoundTrackMgr(%s): SOUND node must have a sound file name", config->getFileName());

		return nullptr;
	}

	SoundSpec spec;

	spec.setName(name);
	spec.setVolume(config->getFloat("Volume", spec.getVolume()));
	spec.setRepeat(config->getInt("Repeat", spec.getRepeat()));
	spec.setRandom((uint8)config->getByte("Random", spec.getRandom()));
	spec.setLoop(config->getBool("Loop", spec.isLoop()));

	int stopMethod = config->getInt("StopMethod", spec.getStopMethod());

	spec.setFadeInMs(config->getInt("FadeInMS", spec.getFadeInMs()));
	spec.setFadeOutMs(config->getInt("FadeOutMS", spec.getFadeOutMs()));
	spec.set3D(config->getBool("3D", spec.is3D()));
	if (spec.is3D()) {
		float minDist = config->getFloat("MinDist", spec.getMinDist());
		Vec3 position = *spec.getFixedPosition();

		spec.setMinDist(minDist);
		spec.setMaxDist(config->getFloat("MaxDist", minDist + 1.0f));
		position.x = config->getFloat("X", position.x);
		position.y = config->getFloat("Y", position.y);
		position.z = config->getFloat("Z", position.z);
		spec.setFixedPosition(&position);

		const char *follow = config->getString("Follow", "");
		if (follow && *follow) {
			Scene *scene = g_engine->getCurrentScene();
			if (!scene) {
				warning("SndTrack::readSoundNode(): there is no current scene to find the model '%s'", follow);
			} else {
				ModelObject *model = scene->getSceneData()->getModelFromName(follow);
				if (model)
					spec.setFollowModel(model->getHandle());
			}
		}

		if (spec.getMaxDist() < spec.getMinDist())
			spec.setMaxDist(spec.getMinDist() * 3.0f);
	}

	if (stopMethod == 1) {
		spec.setStopMethod(1);
	} else if (stopMethod == 2) {
		spec.setStopMethod(2);
	} else {
		spec.setStopMethod(0);

		if (spec.isLoop()) {
			spec.setStopMethod(2);

			if (Gk3Engine::isDeveloperMode())
				warning("SoundTrackMgr: Creating a looping sound(%s) that is supposed to stop by playing to end", spec.getName().c_str());
		}
	}

	SndTrackSound *node = new SndTrackSound(spec, nullptr);

	node->setDeleteWhenDone(config->getBool("DeleteWhenDone", node->isDeleteWhenDone()));
	return node;
}

SndTrackWait *SndTrack::readWaitNode(GConfigFile *config) {
	SndTrackWait *node = new SndTrackWait();

	node->setMinWaitMs(config->getInt("MinWaitMS", node->getMinWaitMs()));
	node->setMaxWaitMs(config->getInt("MaxWaitMS", node->getMaxWaitMs()));
	node->setRepeat(config->getInt("Repeat", node->getRepeat()));
	node->setRandom(config->getInt("Random", node->getRandom()));
	return node;
}

void SndTrack::load(GConfigFile *config) {
	GConfigSection *iterator = nullptr;
	if (config->getFirstSectionName(&iterator)) {
		do {
			config->restoreSection(&iterator);

			const char *sectionName = config->getSectionName();
			if (!scumm_stricmp(sectionName, "SOUND")) {
				readSoundSection(config);
			} else if (!scumm_stricmp(sectionName, "PRS")) {
				readPrsSection(config);
			} else if (!scumm_stricmp(sectionName, "WAIT")) {
				readWaitSection(config);
			} else if (*sectionName && scumm_stricmp(sectionName, "SoundTrack") && scumm_stricmp(sectionName, "Restore")) {
				if (Gk3Engine::isDeveloperMode())
					warning("SndTrack::Load(%s): unknown sound type '%s'", config->getFileName(), sectionName);
			}
		} while (config->getNextSectionName(&iterator));
	}

	readHeaderAndRestoreState(config);
	preloadFirstNode();
}

void SndTrack::readSoundSection(GConfigFile *config) {
	SndTrackSound *node = readSoundNode(config);
	if (node)
		_nodeList.push_back(node);
}

void SndTrack::readPrsSection(GConfigFile *config) {
	SndTrackSound *sound = readSoundNode(config);
	if (!sound)
		return;

	sound->getSpec()->setRepeat(0);

	SndTrackPrs *group = nullptr;

	if (!_nodeList.empty() && _nodeList.back()->getType() == SndTrackNode::kNodePrs)
		group = static_cast<SndTrackPrs *>(_nodeList.back());

	if (!group) {
		group = new SndTrackPrs();
		_nodeList.push_back(group);
	}

	group->addSound(sound);
}

void SndTrack::readWaitSection(GConfigFile *config) {
	SndTrackWait *node = readWaitNode(config);
	if (node)
		_nodeList.push_back(node);
}

void SndTrack::readHeaderAndRestoreState(GConfigFile *config) {
	config->setSection("SoundTrack");

	const char *typeName = config->getString("SoundType", soundTypeToString(_soundType));
	if (!typeName || !stringToSoundType(typeName, &_soundType)) {
		if (Gk3Engine::isDeveloperMode())
			warning("SoundTrack(%s) contains Illegal SoundType(%s)", config->getFileName(), typeName ? typeName : "");

		_soundType = kSoundTypeMusic;
	}

	config->setSection("Restore");

	if (config->getInt("Version", 0) <= 0)
		return;

	int state = config->getInt("State", _state);
	int remainingMs = config->getInt("MS", 0);
	if (remainingMs <= 0) {
		if (state >= 0)
			state--;
	} else {
		setWakeDelay(remainingMs);
	}

	_state = state;
	_stopping = config->getBool("Stopping", _stopping);

	int nodeIndex = config->getInt("CurrentNode", -1);
	int soundIndex = config->getInt("CurrentSound", -1);

	_currentNode = getNodeIterator(nodeIndex);
	if (!hasCurrentNode())
		return;

	SndTrackNode *node = *_currentNode;
	if (node->getType() == SndTrackNode::kNodePrs)
		_currentSound = static_cast<SndTrackPrs *>(node)->getSound(soundIndex);
	else if (node->getType() == SndTrackNode::kNodeSound)
		_currentSound = static_cast<SndTrackSound *>(node);

	if (_currentSound)
		_currentSound->getSpec()->setHandle(config->getInt("CurrentSoundHandle", 0));
}

void SndTrack::save(GConfigFile *config) {
	config->addSection("SoundTrack");
	config->setString("SoundType", soundTypeToString(_soundType));
	config->addSection("Restore");
	config->setInt("Version", 1);

	if (_targetTime) {
		uint32 now = (uint32)_timeSource->getTime();
		int remainingMs = now < _targetTime ? (int)(_targetTime - now) : 1;

		config->setInt("MS", remainingMs);
	}

	config->setInt("State", _state);

	if (_stopping)
		config->setInt("Stopping", _stopping);

	if (hasCurrentNode()) {
		int nodeIndex = getCurrentNodeIndex();
		if (nodeIndex >= 0)
			config->setInt("CurrentNode", nodeIndex);

		if (_currentSound) {
			SndTrackNode *node = *_currentNode;
			bool saveHandle = true;

			if (node->getType() == SndTrackNode::kNodeSound) {
				config->setInt("CurrentSound", 0);
			} else if (node->getType() == SndTrackNode::kNodePrs) {
				config->setInt("CurrentSound", static_cast<SndTrackPrs *>(node)->indexOfSound(_currentSound));
			} else {
				saveHandle = false;
			}

			if (saveHandle)
				config->setInt("CurrentSoundHandle", _currentSound->getSpec()->getHandle());
		}
	}

	for (NodeList::iterator it = _nodeList.begin(); it != _nodeList.end(); ++it)
		(*it)->save(config);
}

void SndTrack::start() {
	if (isRunning()) {
		if (_stopping)
			_stopping = false;

		return;
	}

	_status = 1;

	if (_currentSound) {
		Notify notify(this, 3);

		_currentSound->getSpec()->play(_soundType, &notify);
	}

	if (!_targetTime)
		advance();
}

void SndTrack::stop(const Notify *notify) {
	_stopping = true;
	fireNotify(notify);

	if (_currentSound)
		_currentSound->getSpec()->stop();
	else
		fireNotify(nullptr);
}

void SndTrack::stopSound(bool immediate) {
	if (!_currentSound)
		return;

	GSoundMgr *soundMgr = g_engine->getSoundMgr();
	int handle = _currentSound->getSpec()->getHandle();

	if (immediate)
		soundMgr->stopSound(handle, false);
	else
		soundMgr->fadeSound(handle, 0.0f, SoundSpec::kSoundFadeOutDurationMs, 2, nullptr);
}

void SndTrack::preloadFirstNode() {
	if (!_nodeList.empty())
		_nodeList.front()->preload(_soundType);
}

void SndTrack::onNotifyTarget(int code) {
	if (code != 3) {
		CScript::onNotifyTarget(code);
		return;
	}

	_currentSound = nullptr;

	if (_stopping)
		_state = 1;
	else
		_state = -1;

	setWakeDelay(1);
}

int SndTrack::runStep(int step) {
	if (step == 0)
		playNextNode();
	else if (step == 1)
		updateFollowedSound();
	else if (step == 2)
		finish();

	return 2;
}

void SndTrack::playNextNode() {
	_state = -1;
	setWakeDelay(1);

	SndTrackNode *node = advanceToNextNode();
	if (!node) {
		_state = 1;
		return;
	}

	_currentSound = nullptr;

	if (node->getType() == SndTrackNode::kNodeSound) {
		SndTrackSound *sound = static_cast<SndTrackSound *>(node);
		SoundSpec *spec = sound->getSpec();
		if (spec->getRepeat() <= 1) {
			if (spec->getRepeat() == 1)
				sound->setDeleteWhenDone(true);
		} else {
			spec->setRepeat(spec->getRepeat() - 1);
		}

		if (spec->getRandom() == 100 || g_engine->getRandomValue() % 100 <= spec->getRandom()) {
			Notify notify(this, 3);

			_currentSound = sound;
			spec->play(_soundType, &notify);
			_state = 0;
		}
	} else if (node->getType() == SndTrackNode::kNodeWait) {
		SndTrackWait *wait = static_cast<SndTrackWait *>(node);
		if (wait->getRepeat() <= 1) {
			if (wait->getRepeat() == 1)
				wait->setDeleteWhenDone(true);
		} else {
			wait->setRepeat(wait->getRepeat() - 1);
		}

		if (wait->getRandom() == 100 || g_engine->getRandomValue() % 100 <= wait->getRandom()) {
			int delay = wait->getMinWaitMs();

			if (wait->getMaxWaitMs()) {
				int range = wait->getMaxWaitMs() - delay;
				if (range > 0)
					delay += g_engine->getRandomValue() % range;
			}

			setWakeDelay(delay);
		}
	} else if (node->getType() == SndTrackNode::kNodePrs) {
		_currentSound = static_cast<SndTrackPrs *>(node)->pickRandomSound();
		if (_currentSound) {
			Notify notify(this, 3);

			_currentSound->getSpec()->play(_soundType, &notify);
			_state = 0;
		}
	}
}

void SndTrack::updateFollowedSound() {
	if (_currentSound && _currentSound->getSpec()->is3D() && _currentSound->getSpec()->getFollowModel()) {
		_currentSound->getSpec()->updatePosition();
		_state = 0;
		setWakeDelay(0);
	}
}

void SndTrack::finish() {
	fireNotify(nullptr);
	g_engine->getApp()->getSoundTrackMgr()->destroyTrack(this);
}

void SndTrack::fireNotify(const Notify *notify) {
	_doneNotify.postAndClear();

	Notify pending(notify);

	pending.postAndClear();
}

SndTrackNode *SndTrack::advanceToNextNode() {
	if (!hasCurrentNode()) {
		_currentNode = _nodeList.end();
	} else {
		SndTrackNode *node = *_currentNode;
		if (!node->isDeleteWhenDone()) {
			++_currentNode;
		} else {
			NodeIterator following = _currentNode;

			++following;
			if (following == _nodeList.end()) {
				_nodeList.erase(_currentNode);
				_currentNode = _nodeList.begin();
			} else {
				_currentNode = _nodeList.erase(_currentNode);
			}

			if (_currentSound == node)
				_currentSound = nullptr;

			delete node;
		}
	}

	if (_nodeList.empty())
		return nullptr;

	if (_currentNode == _nodeList.end())
		_currentNode = _nodeList.begin();

	return *_currentNode;
}

int SndTrack::getCurrentNodeIndex() {
	int nodeIndex = 0;
	NodeIterator it = _nodeList.begin();
	if (it == _nodeList.end())
		return -1;

	while (it != _currentNode) {
		++it;
		nodeIndex++;

		if (it == _nodeList.end())
			return -1;
	}

	return nodeIndex;
}

SndTrack::NodeIterator SndTrack::getNodeIterator(int nodeIndex) {
	if (nodeIndex < 0 || (uint32)nodeIndex >= _nodeList.size())
		return NodeIterator();

	NodeIterator it = _nodeList.begin();
	while (it != _nodeList.end()) {
		if (--nodeIndex < 0)
			break;

		++it;
	}

	return it;
}

bool SndTrack::hasCurrentNode() const {
	return _currentNode != NodeIterator();
}

SoundTrackMgr::SoundTrackMgr() : BroadcastTarget(), _persistCookie(nullptr) {
	ClassInfo::registerObject("SoundTrackMgr", this);
}

SoundTrackMgr::SoundTrackMgr(int dynamicCtor) : BroadcastTarget(dynamicCtor), _persistCookie(nullptr) {
	ClassInfo::registerObject("SoundTrackMgr", this);
}

SoundTrackMgr::~SoundTrackMgr() {
	ClassInfo::unregisterObject("SoundTrackMgr", this);

	destroyAllTracks();

	for (Common::List<SndTrack *>::iterator it = _preloadedTracks.begin(); it != _preloadedTracks.end(); ++it)
		delete *it;
}

void *SoundTrackMgr::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SoundTrackMgr", kInstanceKindHeap);
}

ClassInfo *SoundTrackMgr::initClassInfo() {
	static const char *const parents[] = {"BroadcastTarget"};

	return new ClassInfo("SoundTrackMgr", 3, 40, 200, reinterpret_cast<CreateInstanceFunction>(&SoundTrackMgr::createInstance), reinterpret_cast<PersistCallbackFunction>(&SoundTrackMgr::serializeFieldsCallback), nullptr, 1, parents);
}

SoundTrackMgr *SoundTrackMgr::createInstance() {
	return new SoundTrackMgr(0);
}

void SoundTrackMgr::serializeFieldsCallback(SoundTrackMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SoundTrackMgr::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("persistCookie", (void **)&_persistCookie, ClassInfo::findByName("SoundTrackPauseCookie"));
}

void SoundTrackMgr::onEvent(int id) {
	if (id == 1125) {
		_persistCookie = new SoundTrackPauseCookie();
		pauseTracks(_persistCookie, 31, false);
	} else if (id == 1126 || id == 1128) {
		if (_persistCookie) {
			resumeTracks(_persistCookie);

			delete _persistCookie;
			_persistCookie = nullptr;
		}
	}
}

void SoundTrackMgr::init() {
}

void SoundTrackMgr::stopTracksOfType(int typeMask, const Notify *notify) {
	const Notify *pending = notify;

	for (Common::List<SndTrack *>::iterator it = _activeTracks.begin(); it != _activeTracks.end(); ++it) {
		SndTrack *track = *it;
		if (!track->isStopping() && (track->getSoundType() & typeMask)) {
			track->stop(pending);
			pending = nullptr;
		}
	}

	if (pending) {
		Notify remaining(pending);

		remaining.postAndClear();
	}
}

void SoundTrackMgr::stopAllTracks() {
	for (Common::List<SndTrack *>::iterator it = _activeTracks.begin(); it != _activeTracks.end(); ++it)
		(*it)->stop(nullptr);
}

void SoundTrackMgr::destroyAllTracks() {
	stopAllTracks();

	for (Common::List<SndTrack *>::iterator it = _activeTracks.begin(); it != _activeTracks.end(); ++it)
		delete *it;

	_activeTracks.clear();

	if (_persistCookie) {
		delete _persistCookie;
		_persistCookie = nullptr;
	}
}

void SoundTrackMgr::startAllTracks() {
	for (Common::List<SndTrack *>::iterator it = _activeTracks.begin(); it != _activeTracks.end(); ++it)
		(*it)->start();
}

void SoundTrackMgr::playTrack(const char *name, bool startNow) {
	SndTrack *track = findActiveTrack(name);
	if (!track)
		track = getOrLoadTrack(name);

	addTrack(track, startNow);
}

void SoundTrackMgr::stopTrack(const char *name, const Notify *notify) {
	SndTrack *track = findActiveTrack(name);
	if (track) {
		track->stop(notify);
	} else {
		Notify remaining(notify);

		remaining.postAndClear();
	}
}

void SoundTrackMgr::fadeOutTrack(const char *name) {
	SndTrack *track = findActiveTrack(name);
	if (track)
		track->stopSound(false);
}

void SoundTrackMgr::resumeTrack(const char *name) {
	SndTrack *track = findActiveTrack(name);
	if (track)
		track->resume();
}

void SoundTrackMgr::destroyTrack(SndTrack *track) {
	_activeTracks.remove(track);
	delete track;
}

void SoundTrackMgr::pauseTracks(SoundTrackPauseCookie *cookie, int typeMask, bool stopNow) {
	Common::List<SndTrack *> pausedTracks;

	for (Common::List<SndTrack *>::iterator it = _activeTracks.begin(); it != _activeTracks.end(); ++it) {
		SndTrack *track = *it;
		if (!track->isStopping() && (track->getSoundType() & typeMask)) {
			GConfigFile *config = new GConfigFile(track->getTrackName().c_str());

			track->save(config);
			cookie->addTrack(config);
			track->stopSound(stopNow);
			pausedTracks.push_back(track);
		}
	}

	for (Common::List<SndTrack *>::iterator it = pausedTracks.begin(); it != pausedTracks.end(); ++it)
		destroyTrack(*it);
}

void SoundTrackMgr::resumeTracks(SoundTrackPauseCookie *cookie) {
	const Common::Array<GConfigFile *> &tracks = cookie->getTracks();
	for (uint32 i = 0; i < tracks.size(); i++) {
		GConfigFile *config = tracks[i];
		if (!config) {
			warning("SoundTrackMgr::resumeTracks(): the saved state of track %u is missing", i);
			continue;
		}

		SndTrack *track = new SndTrack(config->getFileName());

		track->load(config);
		addTrack(track, true);
	}
}

SndTrack *SoundTrackMgr::findActiveTrack(const char *name) {
	return findTrackInList(name, _activeTracks);
}

SndTrack *SoundTrackMgr::findPreloadedTrack(const char *name) {
	return findTrackInList(name, _preloadedTracks);
}

SndTrack *SoundTrackMgr::findTrackInList(const char *name, const Common::List<SndTrack *> &tracks) {
	Common::String fileName = appendStkExtension(name);

	for (Common::List<SndTrack *>::const_iterator it = tracks.begin(); it != tracks.end(); ++it) {
		if (Gk3Engine::stringsEqualIgnoreCase((*it)->getTrackName().c_str(), fileName.c_str()))
			return *it;
	}

	return nullptr;
}

Common::String SoundTrackMgr::appendStkExtension(const char *name) {
	Common::String fileName(name);
	if (fileName.find('.') == Common::String::npos)
		fileName += ".stk";

	return fileName;
}

bool SoundTrackMgr::listLacksTrack(const Common::List<SndTrack *> &tracks, const SndTrack *track) {
	Common::List<SndTrack *>::const_iterator it = tracks.begin();
	while (it != tracks.end() && *it != track)
		++it;

	return it == tracks.end();
}

void SoundTrackMgr::addTrack(SndTrack *track, bool startNow) {
	if (!track)
		return;

	if (listLacksTrack(_activeTracks, track))
		_activeTracks.push_back(track);

	if (startNow)
		track->start();
}

SndTrack *SoundTrackMgr::getOrLoadTrack(const char *name) {
	Common::String fileName = appendStkExtension(name);
	SndTrack *track = findPreloadedTrack(fileName.c_str());
	if (track)
		_preloadedTracks.remove(track);
	else
		track = loadTrack(fileName.c_str());

	return track;
}

SndTrack *SoundTrackMgr::loadTrack(const char *name) {
	SndTrack *track = nullptr;
	GConfigFile config(name);
	if (config.load(nullptr)) {
		track = new SndTrack(name);
		track->load(&config);
	}

	return track;
}

void SoundTrackMgr::preloadTrack(const char *name) {
	Common::String fileName = appendStkExtension(name);
	if (!findPreloadedTrack(fileName.c_str())) {
		SndTrack *track = loadTrack(fileName.c_str());
		if (track)
			_preloadedTracks.push_back(track);
	}
}

} // End of namespace Gk3
