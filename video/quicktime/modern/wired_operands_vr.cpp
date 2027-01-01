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

#include "video/quicktime/modern/errors.h"

#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/wired_expression.h"
#include "video/quicktime/modern/wired_vr.h"

namespace QuickTimeModern {

namespace {

using QuickTime::ComponentResult;

enum VrOperand {
	kOperandPanAngle = 4096,
	kOperandTiltAngle = 4097,
	kOperandFieldOfView = 4098,
	kOperandNodeId = 4099,
	kOperandHotSpotsVisible = 4100,
	kOperandViewCenterH = 4101,
	kOperandViewCenterV = 4102
};

const uint32 kViewParameterCenter = 0x104;
const uint32 kViewParameterHotSpots = 0x200;

class VrOperands : public WiredOperandProvider {
public:
	ComponentResult evaluate(WiredContext &context, int32 operand, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) override {
		QuickTimeVr::Player *player = nullptr;
		ComponentResult result = wiredVrPlayer(context, actions, valueAtom, player);
		if (result != QuickTime::kNoErr)
			return result;

		return wiredEvaluateVrOperand(wiredVersion(context), *player, operand, value);
	}
};

} // End of anonymous namespace

ComponentResult wiredEvaluateVrOperand(QuickTime::Version version, QuickTimeVr::Player &player, int32 operand, WiredValue &value) {
	float x = 0.0f;
	float y = 0.0f;
	uint32 flagsOut = 0;
	ComponentResult result = QuickTime::kNoErr;

	switch (operand) {
	case kOperandPanAngle:
		value.number = player.pan();
		break;
	case kOperandTiltAngle:
		value.number = player.tilt();
		break;
	case kOperandFieldOfView:
		value.number = player.fieldOfView();
		break;
	case kOperandNodeId:
		// The id is a number of 32 bits without a sign
		value.number = (float)(int64)player.nodeId();
		break;
	case kOperandHotSpotsVisible:
		if (version < QuickTime::kVersion5_02)
			break;

		result = player.getViewParameter(kViewParameterHotSpots, 0, x, y, flagsOut);
		if (result == QuickTime::kNoErr)
			value.number = x != 0.0f ? 1.0f : 0.0f;

		break;
	case kOperandViewCenterH:
	case kOperandViewCenterV:
		if (version < QuickTime::kVersion5_02)
			break;

		result = player.getViewParameter(kViewParameterCenter, 0, x, y, flagsOut);
		if (result == QuickTime::kNoErr)
			value.number = operand == kOperandViewCenterH ? x : y;

		break;
	default:
		break;
	}

	return result;
}

void createWiredVrOperands(WiredEngine &engine) {
	VrOperands *operands = new VrOperands();
	engine.adoptOperandProvider(operands);
	engine.registerOperands(kOperandPanAngle, kOperandViewCenterV, operands);
}

} // End of namespace QuickTimeModern
