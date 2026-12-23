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
#include "gk3/anim/g_anim.h"
#include "gk3/anim/g_anim_action.h"
#include "gk3/base/vector3.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/character_data.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_model_action.h"

namespace Gk3 {

static const float kPi = 3.1415927f;
static const float kTwoPi = 6.2831855f;

void ActorWalker::initAnimHi(GAnim *anim, AnimHi *info, bool computeHeading) {
	GModel *savedModel = info->model;
	GModel *savedHeadingModel = info->headingModel;

	createWalkerCopies(anim, info);

	if (computeHeading)
		updateAnimHiReference(info);

	getAnimHiPositionAndHeading(info, &info->startWalkFrame0Pos.x, &info->startWalkFrame0Dir);

	for (uint32 i = 0; i < info->curWalkAnimModelList.size(); i++)
		delete info->curWalkAnimModelList[i];

	info->curWalkAnimModelList.clear();
	info->model = savedModel;
	info->headingModel = savedHeadingModel;
	rebuildAnimHiModelList(anim, info);
}

void ActorWalker::updateAnimHiReference(AnimHi *info) {
	info->model->findForwardVertex(_characterData->hipAxesMeshIndex, &info->referencePointGroupIndex, &info->referencePointVertexIndex);

	bool used = info->headingModelUsed;

	info->headingModelUsed = false;
	info->headingAdjust = getAnimHiHeading(info);
	info->headingModelUsed = used;
	updateHeadingModelAdjust(info);
}

void ActorWalker::updateHeadingModelAdjust(AnimHi *info) {
	if (info->headingModel) {
		if (info->headingModelUsed) {
			findDoritoReferenceVertex(info);
			info->headingModelAdjust = getAnimHiHeading(info);
		}
	}
}

float ActorWalker::getAnimHiHeading(AnimHi *info) {
	float position[3];
	float heading;

	getAnimHiReferencePoint(info, position, &heading);

	float result = kPi - heading;
	while (result < -kPi)
		result = result + kTwoPi;

	while (result > kPi)
		result = result - kTwoPi;

	return result;
}

float *ActorWalker::getAnimHiReferencePoint(AnimHi *info, float *outPosition, float *outHeading) {
	float heading;

	info->model->getMeshGroupVertices(_characterData->hipAxesMeshIndex, _characterData->hipAxesGroupIndex, (Vec3 *)outPosition, _characterData->hipAxesPointIndex, 1, true);

	if (info->headingModelUsed) {
		Vec3 points[3];

		info->headingModel->getMeshGroupVertices(0, 0, points, 0, 3, true);

		Vector3 from(points[info->headingModelReferencePoint2].x, points[info->headingModelReferencePoint2].y, points[info->headingModelReferencePoint2].z);

		heading = from.headingTo(&points[info->headingModelReferencePoint].x);
	} else {
		Vec3 target;
		Vector3 start(outPosition[0], outPosition[1], outPosition[2]);

		info->model->getMeshGroupVertices(_characterData->hipAxesMeshIndex, info->referencePointGroupIndex, &target, info->referencePointVertexIndex, 1, true);
		heading = start.headingTo(&target.x);
	}

	*outHeading = heading;
	return outHeading;
}

void ActorWalker::getAnimHiPositionAndHeading(AnimHi *info, float *outPosition, float *outHeading) {
	getAnimHiReferencePoint(info, outPosition, outHeading);

	float adjust = info->headingModelUsed ? info->headingModelAdjust : info->headingAdjust;

	*outHeading = adjust + *outHeading;
	if (*outHeading < 0.0f) {
		do {
			*outHeading = *outHeading + kTwoPi;
		} while (*outHeading < 0.0f);
	}

	if (*outHeading > kTwoPi) {
		do {
			*outHeading = *outHeading - kTwoPi;
		} while (*outHeading > kTwoPi);
	}
}

void ActorWalker::findDoritoReferenceVertex(AnimHi *info) {
	GModel *model = info->headingModel;

	model->touch();

	bool single = model->getMeshCount() == 1;
	if (single) {
		model->touch();

		GMesh *mesh = model->getMesh(0);

		single = mesh && mesh->getGroupCount() == 1 && mesh->getGroupVertexCount(0) == 3;
	}

	if (!single && Gk3Engine::isDeveloperMode())
		warning("ActorWalker: Actor(%s) Dorito is not a single polygon with 3 vertices", _characterData->modelName.c_str());

	Vec3 points[3];

	model->getMeshGroupVertices(0, 0, points, 0, 3, true);

	Vector3 first(points[0].x, points[0].y, points[0].z);
	Vector3 second(points[1].x, points[1].y, points[1].z);
	float distance01 = first.distanceTo(&points[1].x);
	float distance02 = first.distanceTo(&points[2].x);
	float distance12 = second.distanceTo(&points[2].x);
	float smallest = distance12;
	if (smallest >= distance02)
		smallest = distance02;

	if (smallest >= distance01)
		smallest = distance01;

	if (smallest == distance01) {
		info->headingModelReferencePoint = 2;
	} else {
		if (smallest == distance02) {
			info->headingModelReferencePoint = 1;
			info->headingModelReferencePoint2 = 0;
			return;
		}

		info->headingModelReferencePoint = 0;
	}

	info->headingModelReferencePoint2 = 1;
}

void ActorWalker::createWalkerCopies(GAnim *anim, AnimHi *info) {
	GModel *savedModel = info->model;
	GModel *savedHeadingModel = info->headingModel;

	info->headingModelUsed = false;
	info->model = nullptr;
	info->headingModel = nullptr;
	info->curWalkAnimModelList.clear();
	anim->touch();

	for (int32 i = 0; i < anim->getActionCount(); i++) {
		GAnimAction *action = anim->getAction(i);
		GModelAction *modelAction = action->getModelAction();
		GModel *source = modelAction->getModel();
		GModelAction *copyAction = modelAction->clone("WalkerCopy");
		GModel *copy = source->clone("WalkerCopy");

		if (source == savedModel) {
			info->model = copy;
		} else if (source == savedHeadingModel) {
			info->headingModel = copy;
			info->headingModelUsed = true;
		}

		info->curWalkAnimModelList.push_back(copy);

		if (action->hasTransform())
			copy->setTransform(action->getTransform(), -1);
		else
			copy->setTransform(&Matrix4x3::identity, -1);

		copyAction->setModel(copy);
		copyAction->applyFrame(0);
		delete copyAction;
	}
}

bool ActorWalker::appendAnimModel(GAnimEventsX *event, void *list) {
	Common::Array<GModel *> *models = static_cast<Common::Array<GModel *> *>(list);
	GAnimAction *action = static_cast<GAnimAction *>(event);

	models->push_back(action->getModelAction()->getModel());
	return true;
}

void ActorWalker::rebuildAnimHiModelList(GAnim *anim, AnimHi *info) {
	info->curWalkAnimModelList.clear();
	info->headingModelUsed = false;

	if (anim) {
		anim->forEachEvent(appendAnimModel, 1, &info->curWalkAnimModelList);

		if (info->headingModel)
			info->headingModelUsed = anim->findActionEvent(info->headingModel) != nullptr;
	} else {
		info->curWalkAnimModelList.push_back(info->model);
	}
}

float ActorWalker::getHeadingFromTransform(const Matrix4x3 *transform) {
	float source[3];
	float destination[3];

	source[0] = 0.0f;
	source[1] = 1.0f;
	source[2] = 0.0f;
	transform->transformPoints(destination, source, 1, 12);
	destination[0] = destination[0] - transform->translateX;
	destination[1] = destination[1] - transform->translateY;
	destination[2] = destination[2] - transform->translateZ;
	return atan2(destination[0], destination[2]);
}

} // End of namespace Gk3
