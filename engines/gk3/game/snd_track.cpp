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
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

SndTrack::SndTrack(const char *name) : CScript(0, nullptr, g_engine->getApp()->getInterfaceMgr()->_pausingGlobalLayer), _trackName(name), _soundType(kSoundTypeMusic), _stopping(false), _currentSound(nullptr) {
	_doneNotify.setAutoSend(false);
}

SndTrack::SndTrack(int dynamicCtor) : CScript(dynamicCtor), _soundType(kSoundTypeMusic), _stopping(false), _currentSound(nullptr) {
}

SndTrack::~SndTrack() {
	for (NodeList::iterator it = _nodeList.begin(); it != _nodeList.end(); ++it)
		delete *it;

	_nodeList.clear();
	_doneNotify.postAndAssign(nullptr);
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

} // End of namespace Gk3
