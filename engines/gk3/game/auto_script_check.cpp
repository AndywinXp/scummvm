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
#include "gk3/base/vector3.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/animator.h"
#include "gk3/game/auto_script.h"
#include "gk3/game/model_object.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/interface/app.h"

namespace Gk3 {

void AutoScript::checkWhenNear() {
	NearEntryMap::iterator entry = _nearMap.begin();
	if (entry == _nearMap.end()) {
		_nearTarget = nullptr;
		return;
	}

	Animator *animator = g_engine->getApp()->getAnimator();
	SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();
	int noun = Gk3Engine::parseNoun(entry->first.c_str());
	if (!noun) {
		if (Gk3Engine::isDeveloperMode())
			warning("Attempted a WhenNear in fidget script with Noun %s ,unknown or not in the current scene.", entry->first.c_str());

		return;
	}

	float distance = entry->second.first;
	Vector3 first;
	Vector3 second;
	Actor *actor = animator->findActorById(noun);
	if (actor) {
		const Vec3 *position = actor->getWalker()->getCurPos();

		first.x = position->x;
		first.y = position->y;
		first.z = position->z;
	} else {
		ModelObject *model = sceneData->getModelFromNoun(noun);
		if (!model) {
			if (Gk3Engine::isDeveloperMode())
				warning("Attempted a WhenNear in fidget script with Noun %s ,unknown or not in the current scene.", entry->first.c_str());

			return;
		}

		if (model->getType() == 4) {
			if (Gk3Engine::isDeveloperMode())
				warning("Attempted a WhenNear in fidget script with first Noun as %s. It is a scene model.", entry->first.c_str());

			return;
		}

		BoundingBox *bounds = g_engine->getModelBoundingBox(model->getHandle());
		Vector3 corners[2];

		corners[0].x = bounds->min.x;
		corners[0].y = bounds->min.y;
		corners[0].z = bounds->min.z;
		corners[1].x = bounds->max.x;
		corners[1].y = bounds->max.y;
		corners[1].z = bounds->max.z;
		corners[0].midpointOfPair(&first.x);
	}

	if (_nearNounTwo) {
		Actor *otherActor = animator->findActorById(_nearNounTwo);
		if (otherActor) {
			const Vec3 *position = otherActor->getWalker()->getCurPos();

			second.x = position->x;
			second.y = position->y;
			second.z = position->z;
		} else {
			ModelObject *otherModel = sceneData->getModelFromNoun(_nearNounTwo);
			if (!otherModel) {
				if (Gk3Engine::isDeveloperMode())
					warning("Attempted a WhenNear in fidget script with Noun %s ,unknown or not in the current scene.", entry->first.c_str());

				return;
			}

			BoundingBox sceneBounds;
			BoundingBox *bounds;

			if (otherModel->getType() == 4) {
				g_engine->getSceneModelBounds(&sceneBounds, sceneData->getGraphicsScene(), otherModel->getName());
				bounds = &sceneBounds;
			} else {
				bounds = g_engine->getModelBoundingBox(otherModel->getHandle());
			}

			Vector3 corners[2];

			corners[0].x = bounds->min.x;
			corners[0].y = bounds->min.y;
			corners[0].z = bounds->min.z;
			corners[1].x = bounds->max.x;
			corners[1].y = bounds->max.y;
			corners[1].z = bounds->max.z;
			corners[0].midpointOfPair(&second.x);
		}

		if (distance > fabs(first.distanceTo(&second.x))) {
			ScrNode *label = findLabelNode(entry->second.second.c_str());

			_checkNear = false;
			_nearTarget = label;
			return;
		}

		_nearTarget = nullptr;
		return;
	}

	const Vec3 *ownPosition = _actorParent->getWalker()->getCurPos();
	if (distance > fabs(first.distanceTo(&ownPosition->x))) {
		ScrNode *label = findLabelNode(entry->second.second.c_str());

		_checkNear = false;
		_nearTarget = label;
		return;
	}

	_nearTarget = nullptr;
}

void AutoScript::checkWhenNoLongerNear() {
	NearEntryMap::iterator entry = _notNearMap.begin();
	if (entry == _notNearMap.end()) {
		_notNearTarget = nullptr;
		return;
	}

	Animator *animator = g_engine->getApp()->getAnimator();
	SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();
	int noun = Gk3Engine::parseNoun(entry->first.c_str());
	if (!noun) {
		if (Gk3Engine::isDeveloperMode())
			warning("Attempted a WhenNoLongerNear in fidget script with Noun %s ,unknown or not in the current scene.", entry->first.c_str());

		return;
	}

	float distance = entry->second.first;
	Vector3 first;
	Vector3 second;
	Actor *actor = animator->findActorById(noun);
	if (actor) {
		const Vec3 *position = actor->getWalker()->getCurPos();

		first.x = position->x;
		first.y = position->y;
		first.z = position->z;
	} else {
		ModelObject *model = sceneData->getModelFromNoun(noun);
		if (!model) {
			if (Gk3Engine::isDeveloperMode())
				warning("Attempted a WhenNoLongerNear in fidget script with Noun %s ,unknown or not in the current scene.", entry->first.c_str());

			return;
		}

		if (model->getType() == 4) {
			if (Gk3Engine::isDeveloperMode())
				warning("Attempted a WhenNoLongerNear in fidget script with first Noun as %s. It is a scene model.", entry->first.c_str());

			return;
		}

		BoundingBox *bounds = g_engine->getModelBoundingBox(model->getHandle());
		Vector3 corners[2];

		corners[0].x = bounds->min.x;
		corners[0].y = bounds->min.y;
		corners[0].z = bounds->min.z;
		corners[1].x = bounds->max.x;
		corners[1].y = bounds->max.y;
		corners[1].z = bounds->max.z;
		corners[0].midpointOfPair(&first.x);
	}

	if (_notNearNounTwo) {
		Actor *otherActor = animator->findActorById(_notNearNounTwo);
		if (otherActor) {
			const Vec3 *position = otherActor->getWalker()->getCurPos();

			second.x = position->x;
			second.y = position->y;
			second.z = position->z;
		} else {
			ModelObject *otherModel = sceneData->getModelFromNoun(_notNearNounTwo);
			if (!otherModel) {
				if (Gk3Engine::isDeveloperMode())
					warning("Attempted a WhenNoLongerNear in fidget script with Noun %s ,unknown or not in the current scene.", entry->first.c_str());

				return;
			}

			BoundingBox sceneBounds;
			BoundingBox *bounds;

			if (otherModel->getType() == 4) {
				g_engine->getSceneModelBounds(&sceneBounds, sceneData->getGraphicsScene(), otherModel->getName());
				bounds = &sceneBounds;
			} else {
				bounds = g_engine->getModelBoundingBox(otherModel->getHandle());
			}

			Vector3 corners[2];

			corners[0].x = bounds->min.x;
			corners[0].y = bounds->min.y;
			corners[0].z = bounds->min.z;
			corners[1].x = bounds->max.x;
			corners[1].y = bounds->max.y;
			corners[1].z = bounds->max.z;
			corners[0].midpointOfPair(&second.x);
		}

		if (distance < fabs(first.distanceTo(&second.x))) {
			ScrNode *label = findLabelNode(entry->second.second.c_str());

			_checkNotNear = false;
			_notNearTarget = label;
			return;
		}

		_notNearTarget = nullptr;
		return;
	}

	const Vec3 *ownPosition = _actorParent->getWalker()->getCurPos();
	if (distance < fabs(first.distanceTo(&ownPosition->x))) {
		ScrNode *label = findLabelNode(entry->second.second.c_str());

		_checkNotNear = false;
		_notNearTarget = label;
		return;
	}

	_notNearTarget = nullptr;
}

void AutoScript::checkWhenInView() {
	NearEntryMap::iterator entry = _viewMap.begin();
	if (entry == _viewMap.end()) {
		_viewTarget = nullptr;
		return;
	}

	int noun = Gk3Engine::parseNoun(entry->first.c_str());
	if (!noun) {
		if (Gk3Engine::isDeveloperMode())
			warning("Attempted a WhenInView in fidget script with Noun %s ,unknown or not in the current scene.", entry->first.c_str());

		return;
	}

	if (!_actorParent->inView(noun, entry->second.first, _viewDistance)) {
		_viewTarget = nullptr;
		return;
	}

	ScrNode *label = findLabelNode(entry->second.second.c_str());

	_checkView = false;
	_viewTarget = label;
}

} // End of namespace Gk3
