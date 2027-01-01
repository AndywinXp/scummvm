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

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/sprite.h"
#include "video/quicktime/modern/track.h"
#include "video/quicktime/modern/wired.h"
#include "video/quicktime/modern/wired_expression.h"
#include "video/quicktime/modern/wired_operands.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

enum SpriteOperand {
	kOperandBoundsLeft = 3072,
	kOperandBoundsTop = 3073,
	kOperandBoundsRight = 3074,
	kOperandBoundsBottom = 3075,
	kOperandImageIndex = 3076,
	kOperandVisible = 3077,
	kOperandLayer = 3078,
	kOperandTrackVariable = 3079,
	kOperandTrackSpriteCount = 3080,
	kOperandTrackImageCount = 3081,
	kOperandSpriteId = 3082,
	kOperandSpriteIndex = 3083,
	kOperandFirstCornerX = 3084,
	kOperandFourthCornerY = 3091,
	kOperandRegistrationPointX = 3092,
	kOperandRegistrationPointY = 3093,
	kOperandSpriteIdAtPoint = 3094,
	kOperandSpriteName = 3095
};

// What a sprite call of the original answers a handler that is not a sprite handler: the low 16 bits of
// the number that the component manager gives for a selector that the handler does not have
const ComponentResult kNotASpriteHandler = (int16)kBadComponentSelector;

SpriteMediaHandler *spriteHandlerOf(ModernTrack *track) {
	MediaHandler *handler = track->handler();
	if (!handler || handler->mediaType() != kSpriteMediaType)
		return nullptr;

	return static_cast<SpriteMediaHandler *>(handler);
}

float fixedToFloat(Fixed value) {
	return (float)((double)value * 0.0000152587890625);
}

// The four corners of the image of a sprite, as the matrix and the registration point of the image
// put them: pairs of 16.16 numbers, from the top left clockwise
ComponentResult spriteCorners(const SpriteMediaHandler &sprites, int32 spriteId, Fixed corners[8]) {
	Matrix spriteMatrix;
	ComponentResult result = sprites.spriteMatrix(spriteId, spriteMatrix);
	if (result != kNoErr)
		return result;

	int16 imageIndex = 0;
	result = sprites.spriteImageIndex(spriteId, imageIndex);
	if (result != kNoErr)
		return result;

	Fixed registrationX = 0;
	Fixed registrationY = 0;
	result = sprites.imageRegistrationPoint(imageIndex, registrationX, registrationY);
	if (result != kNoErr)
		return result;

	Matrix matrix;
	matrixIdentity(matrix);
	matrixTranslate(matrix, (Fixed)(0u - (uint32)registrationX), (Fixed)(0u - (uint32)registrationY));
	matrixConcat(spriteMatrix, matrix);

	int16 width = 0;
	int16 height = 0;
	result = sprites.spriteImageSize(spriteId, width, height);
	if (result != kNoErr)
		return result;

	const Fixed right = (Fixed)((uint32)(int32)width << 16);
	const Fixed bottom = (Fixed)((uint32)(int32)height << 16);
	corners[0] = 0;
	corners[1] = 0;
	corners[2] = right;
	corners[3] = 0;
	corners[4] = right;
	corners[5] = bottom;
	corners[6] = 0;
	corners[7] = bottom;
	transformPoints(matrix, corners, 4);
	return kNoErr;
}

// The smallest or the largest of the numbers at an even place (the x of the corners) or an odd one (the y)
Fixed cornerExtreme(const Fixed corners[8], int first, bool largest) {
	Fixed extreme = corners[first];
	for (int corner = 1; corner < 4; corner++) {
		const Fixed value = corners[first + 2 * corner];
		if (largest ? value > extreme : value < extreme)
			extreme = value;
	}

	return extreme;
}

// The operands that ask for a sprite, a sprite track or its variables
class SpriteOperands : public WiredOperandProvider {
public:
	ComponentResult evaluate(WiredContext &context, int32 operand, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) override {
		switch (operand) {
		case kOperandTrackVariable:
			return evaluateVariable(context, actions, valueAtom, value);
		case kOperandTrackSpriteCount:
		case kOperandTrackImageCount:
			return evaluateCount(context, operand, actions, valueAtom, value);
		case kOperandSpriteIdAtPoint:
			return evaluateSpriteAtPoint(context, actions, valueAtom, value);
		case kOperandSpriteName:
			return evaluateName(context, actions, valueAtom, value);
		default:
			break;
		}

		if (operand <= kOperandBoundsBottom || (operand >= kOperandFirstCornerX && operand <= kOperandFourthCornerY))
			return evaluateGeometry(context, operand, actions, valueAtom, value);

		return evaluateProperty(context, operand, actions, valueAtom, value);
	}

private:
	// The track and the sprite of an operand. The geometry and the image index of 4.1.2 and later name the
	// sprite with the atom that named the track, the other properties with the atom of the operand.
	ComponentResult findSprite(WiredContext &context, int32 operand, const WiredActionList &actions, WiredAtom valueAtom, ModernTrack *&track, int32 &spriteId) {
		const Version version = wiredVersion(context);
		WiredAtom targetAtom = 0;
		track = context.resolveTrack(actions, valueAtom, &targetAtom);
		if (!track)
			return kTrackNotInMovie;

		const bool byTarget = version >= kVersion4_12 && (operand == kOperandImageIndex || operand <= kOperandBoundsBottom ||
			(operand >= kOperandFirstCornerX && operand <= kOperandFourthCornerY));
		spriteId = context.resolveObjectId(actions, byTarget ? targetAtom : valueAtom, track);
		if (!spriteId)
			return kParamErr;

		return kNoErr;
	}

	ComponentResult evaluateGeometry(WiredContext &context, int32 operand, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) {
		ModernTrack *track = nullptr;
		int32 spriteId = 0;
		ComponentResult result = findSprite(context, operand, actions, valueAtom, track, spriteId);
		if (result != kNoErr)
			return result;

		SpriteMediaHandler *sprites = spriteHandlerOf(track);
		if (!sprites)
			return kNotASpriteHandler;

		Fixed corners[8];
		result = spriteCorners(*sprites, spriteId, corners);
		if (result != kNoErr)
			return result;

		switch (operand) {
		case kOperandBoundsLeft:
			value.number = fixedToFloat(cornerExtreme(corners, 0, false));
			break;
		case kOperandBoundsTop:
			value.number = fixedToFloat(cornerExtreme(corners, 1, false));
			break;
		case kOperandBoundsRight:
			value.number = fixedToFloat(cornerExtreme(corners, 0, true));
			break;
		case kOperandBoundsBottom:
			value.number = fixedToFloat(cornerExtreme(corners, 1, true));
			break;
		default:
			value.number = fixedToFloat(corners[operand - kOperandFirstCornerX]);
			break;
		}

		return kNoErr;
	}

	ComponentResult evaluateProperty(WiredContext &context, int32 operand, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) {
		ModernTrack *track = nullptr;
		int32 spriteId = 0;
		ComponentResult result = findSprite(context, operand, actions, valueAtom, track, spriteId);
		if (result != kNoErr)
			return result;

		SpriteMediaHandler *sprites = spriteHandlerOf(track);
		if (!sprites)
			return kNotASpriteHandler;

		switch (operand) {
		case kOperandImageIndex: {
			int16 imageIndex = 0;
			result = sprites->spriteImageIndex(spriteId, imageIndex);
			if (result == kNoErr)
				value.number = (float)imageIndex;

			return result;
		}
		case kOperandVisible: {
			byte visible = 0;
			result = sprites->spriteVisibleByte(spriteId, visible);
			if (result == kNoErr)
				value.number = (float)visible;

			return result;
		}
		case kOperandLayer: {
			int16 layer = 0;
			result = sprites->spriteLayer(spriteId, layer);
			if (result == kNoErr)
				value.number = (float)layer;

			return result;
		}
		case kOperandSpriteId:
			value.number = (float)spriteId;
			return kNoErr;
		case kOperandSpriteIndex: {
			// The places count from 1
			const int index = sprites->spriteIndexOf(spriteId);
			if (index < 0)
				return kInvalidSpriteId;

			value.number = (float)(index + 1);
			return kNoErr;
		}
		default: {
			int16 imageIndex = 0;
			result = sprites->spriteImageIndex(spriteId, imageIndex);
			Fixed x = 0;
			Fixed y = 0;
			if (result == kNoErr)
				result = sprites->imageRegistrationPoint(imageIndex, x, y);

			if (result == kNoErr)
				value.number = fixedToFloat(operand == kOperandRegistrationPointX ? x : y);

			return result;
		}
		}
	}

	// The variable of the track. The answer of the handler is not looked at: a variable that is not there is 0, and
	// as a text an empty one. A variable that holds a text answers it, and the number that the text makes.
	ComponentResult evaluateVariable(WiredContext &context, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) {
		ModernTrack *track = context.resolveTrack(actions, valueAtom);
		if (!track)
			return kTrackNotInMovie;

		WiredParameters parameters(context, actions, valueAtom);
		int32 variableId = 0;
		ComponentResult result = parameters.readLong(1, variableId);
		if (result != kNoErr)
			return result;

		SpriteMediaHandler *sprites = spriteHandlerOf(track);
		if (!sprites)
			return kNoErr;

		float number = 0.0f;
		sprites->actionVariable(variableId, number);
		value.number = number;

		bool isText = false;
		Common::String text;
		if (sprites->actionVariableText(variableId, isText, text) != kNoErr) {
			// A text that cannot be had is an empty one
			value.isText = true;
		} else if (isText) {
			value.isText = true;
			value.text = text;
		}

		return kNoErr;
	}

	ComponentResult evaluateCount(WiredContext &context, int32 operand, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) {
		ModernTrack *track = context.resolveTrack(actions, valueAtom);
		if (!track)
			return kTrackNotInMovie;

		// The answer of the handler is not looked at
		SpriteMediaHandler *sprites = spriteHandlerOf(track);
		if (sprites)
			value.number = (float)(operand == kOperandTrackSpriteCount ? sprites->spriteCount() : sprites->imageCount());

		return kNoErr;
	}

	// The sprite at a point, given in the coordinates of the track: the point is moved by the display matrix of the track first
	ComponentResult evaluateSpriteAtPoint(WiredContext &context, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) {
		ModernTrack *track = context.resolveTrack(actions, valueAtom);
		if (!track)
			return kTrackNotInMovie;

		WiredParameters parameters(context, actions, valueAtom);
		int16 horizontal = 0;
		int16 vertical = 0;
		ComponentResult result = parameters.readShort(1, horizontal);
		if (result == kNoErr)
			result = parameters.readShort(2, vertical);

		if (result != kNoErr)
			return result;

		SpriteMediaHandler *sprites = spriteHandlerOf(track);
		if (!sprites)
			return kNotASpriteHandler;

		Fixed point[2] = {(Fixed)((uint32)(int32)horizontal << 16), (Fixed)((uint32)(int32)vertical << 16)};
		transformPoints(track->displayMatrix(), point, 1);

		int32 spriteId = 0;
		result = sprites->hitTestSpritesInTrack(fixRound(point[0]), fixRound(point[1]), kSpriteHitBounds, spriteId);
		if (result == kNoErr)
			value.number = (float)spriteId;

		return result;
	}

	// The name of a sprite, as a text; the sprite is the one of the operand, and an operand without one names none
	ComponentResult evaluateName(WiredContext &context, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) {
		ModernTrack *track = context.resolveTrack(actions, valueAtom);
		if (!track)
			return kTrackNotInMovie;

		const int32 spriteId = context.resolveObjectId(actions, valueAtom, track);
		SpriteMediaHandler *sprites = spriteHandlerOf(track);
		if (!sprites)
			return kNotASpriteHandler;

		byte name[256];
		memset(name, 0, sizeof(name));
		const ComponentResult result = sprites->spriteName(spriteId, name);
		if (result != kNoErr)
			return result;

		value.isText = true;
		value.text = Common::String((const char *)name + 1, name[0]);
		value.number = wiredTextToNumber(value.text);
		return kNoErr;
	}
};

} // End of anonymous namespace

void createWiredSpriteOperands(WiredEngine &engine) {
	SpriteOperands *provider = new SpriteOperands();
	engine.adoptOperandProvider(provider);
	engine.registerOperands(3072, 3095, provider);
}

} // End of namespace QuickTimeModern
