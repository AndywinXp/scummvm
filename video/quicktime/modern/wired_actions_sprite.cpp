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

#include "common/system.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/sprite.h"
#include "video/quicktime/modern/track.h"
#include "video/quicktime/modern/wired.h"
#include "video/quicktime/modern/wired_expression.h"
#include "video/quicktime/modern/wired_numbers.h"
#include "video/quicktime/modern/wired_params.h"
#include "video/quicktime/modern/wired_sprite_matrix.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// mediaTypesDontMatch of the original headers
const ComponentResult kMediaTypesDontMatch = -2018;

// The flags that the actions hand to the hit test of a sprite: the image, the sprites that are not shown, a
// click, and a point in the coordinates of the movie
const uint32 kHitFlagIsClick = 8;
const uint32 kClickHitFlags = kSpriteHitImage | kSpriteHitInvisible | kHitFlagIsClick | kSpriteHitInDisplayCoordinates;

SpriteMediaHandler *spriteHandlerOf(ModernTrack *track) {
	MediaHandler *handler = track->handler();
	if (!handler || handler->mediaType() != kSpriteMediaType)
		return nullptr;

	return static_cast<SpriteMediaHandler *>(handler);
}

double fixedToDouble(Fixed value) {
	return (double)value * 0.0000152587890625;
}

double fractToDouble(Fract value) {
	return (double)value * 9.313225746154785e-10;
}

Fixed negated(Fixed value) {
	return (Fixed)(0u - (uint32)value);
}

// Where the pointer is, as the controller last saw it: the place of the event that runs the actions, or
// else the place that the host says
Common::Point currentMousePoint(WiredContext &context) {
	const WiredEvent *event = context.event();
	if (event) {
		switch (event->type) {
		case kWiredEventClick:
		case kWiredEventClickEnd:
		case kWiredEventClickEndTrigger:
		case kWiredEventEnter:
		case kWiredEventExit:
		case kWiredEventMove:
			return event->where;
		default:
			break;
		}
	}

	if (g_system && g_system->getEventManager())
		return g_system->getEventManager()->getMousePos();

	return Common::Point();
}

// A point moved by a matrix the way the toolbox moves one: as 16.16 numbers, and then rounded
Common::Point transformedPoint(const Matrix &matrix, const Common::Point &point) {
	Fixed numbers[2] = {(Fixed)((uint32)(int32)point.x << 16), (Fixed)((uint32)(int32)point.y << 16)};
	transformPoints(matrix, numbers, 1);
	return Common::Point(fixRound(numbers[0]), fixRound(numbers[1]));
}

// The actions that change a sprite: its matrix, image, visibility, layer and graphics mode, and the
// ones that move, scale, turn or stretch it
class SpriteActions : public WiredActionHandler {
public:
	ComponentResult execute(WiredContext &context, int32 command, const WiredActionList &actions, WiredAtom action) override {
		const Version version = wiredVersion(context);

		// The sprite of a release before 4.1.2 is looked for in the action, and later in the atom that named the track
		WiredAtom targetAtom = 0;
		ModernTrack *track = context.resolveTrack(actions, action, &targetAtom);
		if (!track)
			return kTrackNotInMovie;

		const int32 spriteId = context.resolveObjectId(actions, version >= kVersion4_12 ? targetAtom : action, track);
		if (!spriteId)
			return kParamErr;

		SpriteMediaHandler *sprites = spriteHandlerOf(track);
		if (!sprites)
			return kMediaTypesDontMatch;

		WiredParameterReader reader(context, actions, action);

		switch (command) {
		case kSetMatrix:
			return setMatrix(*sprites, spriteId, reader);
		case kSetImageIndex:
			return setImageIndex(version, *sprites, spriteId, reader);
		case kSetVisible:
			return setVisible(*sprites, spriteId, reader);
		case kSetLayer:
			return setLayer(*sprites, spriteId, reader);
		case kSetGraphicsMode:
			return setGraphicsMode(*sprites, spriteId, reader);
		case kPassMouseToCodec:
			return passMouse(context, *sprites, spriteId);
		case kClickOnCodec:
			return clickOnCodec(*track, *sprites, spriteId, reader);
		case kTranslate:
			return translate(version, *sprites, spriteId, reader);
		case kScale:
			return scale(version, *sprites, spriteId, reader);
		case kRotate:
			return rotate(version, *sprites, spriteId, reader);
		case kStretch:
			return stretch(version, *sprites, spriteId, reader);
		default:
			return kParamErr;
		}
	}

private:
	enum {
		kSetMatrix = 3072,
		kSetImageIndex = 3073,
		kSetVisible = 3074,
		kSetLayer = 3075,
		kSetGraphicsMode = 3076,
		kPassMouseToCodec = 3078,
		kClickOnCodec = 3079,
		kTranslate = 3080,
		kScale = 3081,
		kRotate = 3082,
		kStretch = 3083
	};

	static ComponentResult setMatrix(SpriteMediaHandler &sprites, int32 spriteId, WiredParameterReader &reader) {
		Matrix minimum, maximum, current, value;
		for (int row = 0; row < 3; row++) {
			for (int column = 0; column < 3; column++) {
				minimum.m[row][column] = INT32_MIN;
				maximum.m[row][column] = INT32_MAX;
			}
		}

		ComponentResult result = sprites.spriteMatrix(spriteId, current);
		if (result != kNoErr)
			return result;

		WiredMatrixRules rules;
		rules.flagsMask = 6;
		rules.current = &current;
		rules.minimum = &minimum;
		rules.maximum = &maximum;
		result = reader.readMatrix(1, value, &rules);
		if (result != kNoErr)
			return result;

		return sprites.setSpriteMatrix(spriteId, value);
	}

	// The images count from 1 before 4.1.2, and from 0 (no image) after
	static ComponentResult setImageIndex(Version version, SpriteMediaHandler &sprites, int32 spriteId, WiredParameterReader &reader) {
		int16 current = 0;
		ComponentResult result = sprites.spriteImageIndex(spriteId, current);
		if (result != kNoErr)
			return result;

		WiredNumberRules rules;
		rules.flagsMask = 6;
		rules.hasCurrent = rules.hasMinimum = rules.hasMaximum = true;
		rules.current = current;
		rules.minimum = version >= kVersion4_12 ? 0 : 1;
		rules.maximum = (int16)sprites.imageCount();
		rules.isSigned = true;

		int16 value = 0;
		result = reader.readShort(1, value, &rules);
		if (result != kNoErr)
			return result;

		return sprites.setSpriteImageIndex(spriteId, value);
	}

	static ComponentResult setVisible(SpriteMediaHandler &sprites, int32 spriteId, WiredParameterReader &reader) {
		byte current = 0;
		ComponentResult result = sprites.spriteVisibleByte(spriteId, current);
		if (result != kNoErr)
			return result;

		// Only the toggle flag is allowed
		WiredNumberRules rules;
		rules.flagsMask = 8;
		rules.hasCurrent = true;
		rules.current = current;

		int16 value = 0;
		result = reader.readShort(1, value, &rules);
		if (result != kNoErr)
			return result;

		return sprites.setSpriteVisibleValue(spriteId, value);
	}

	static ComponentResult setLayer(SpriteMediaHandler &sprites, int32 spriteId, WiredParameterReader &reader) {
		int16 current = 0;
		ComponentResult result = sprites.spriteLayer(spriteId, current);
		if (result != kNoErr)
			return result;

		WiredNumberRules rules;
		rules.flagsMask = 6;
		rules.hasCurrent = rules.hasMinimum = rules.hasMaximum = true;
		rules.current = current;
		rules.minimum = INT16_MIN;
		rules.maximum = INT16_MAX;

		int16 value = 0;
		result = reader.readShort(1, value, &rules);
		if (result != kNoErr)
			return result;

		return sprites.setSpriteLayer(spriteId, value);
	}

	static ComponentResult setGraphicsMode(SpriteMediaHandler &sprites, int32 spriteId, WiredParameterReader &reader) {
		GraphicsMode minimum, maximum, current, value;
		for (int i = 0; i < 3; i++) {
			minimum.opColor[i] = 0;
			maximum.opColor[i] = 0xFFFF;
		}

		ComponentResult result = sprites.spriteGraphicsMode(spriteId, current);
		if (result != kNoErr)
			return result;

		WiredGraphicsModeRules rules;
		rules.flagsMask = 6;
		rules.current = &current;
		rules.minimum = &minimum;
		rules.maximum = &maximum;
		rules.isSigned = true;
		result = reader.readGraphicsMode(1, value, &rules);
		if (result != kNoErr)
			return result;

		return sprites.setSpriteGraphicsMode(spriteId, value);
	}

	// A click at the place of the pointer that the image of the sprite may take for itself; the answer of the test is not used
	static ComponentResult passMouse(WiredContext &context, SpriteMediaHandler &sprites, int32 spriteId) {
		const Common::Point where = currentMousePoint(context);
		bool hit = false;
		sprites.hitTestSprite(spriteId, where.x, where.y, kClickHitFlags, hit);
		return kNoErr;
	}

	// The same for a point that the action gives, in the coordinates of the sprite and not of the movie
	static ComponentResult clickOnCodec(ModernTrack &track, SpriteMediaHandler &sprites, int32 spriteId, WiredParameterReader &reader) {
		Common::Point location;
		Common::Point minimum(INT16_MIN, INT16_MIN);
		Common::Point maximum(INT16_MAX, INT16_MAX);
		WiredPointRules rules;
		rules.minimum = &minimum;
		rules.maximum = &maximum;

		ComponentResult result = reader.readPoint(1, location, &rules);
		if (result != kNoErr)
			return result;

		Matrix matrix;
		result = sprites.spriteMatrix(spriteId, matrix);
		if (result != kNoErr)
			return result;

		location = transformedPoint(matrix, location);
		location = transformedPoint(track.displayMatrix(), location);

		bool hit = false;
		sprites.hitTestSprite(spriteId, location.x, location.y, kClickHitFlags, hit);
		return result;
	}

	static ComponentResult translate(Version version, SpriteMediaHandler &sprites, int32 spriteId, WiredParameterReader &reader) {
		Fixed horizontal = 0;
		Fixed vertical = 0;
		byte resetTranslation = 0;

		ComponentResult result = reader.readFixed(1, horizontal, nullptr);
		if (result == kNoErr)
			result = reader.readFixed(2, vertical, nullptr);

		if (result == kNoErr)
			result = reader.readByte(3, resetTranslation, nullptr);

		Matrix matrix;
		if (result == kNoErr)
			result = sprites.spriteMatrix(spriteId, matrix);

		if (result != kNoErr)
			return result;

		if (version >= kVersion5_02 && matrixType(matrix) == kMatrixPerspective) {
			// The move goes through the projective column of the matrix. The products of two floats are
			// exact in a double, and each sum is rounded once.
			const float a00 = (float)fixedToDouble(matrix.m[0][0]);
			const float a10 = (float)fixedToDouble(matrix.m[1][0]);
			const float a20 = (float)fixedToDouble(matrix.m[2][0]);
			const float a01 = (float)fixedToDouble(matrix.m[0][1]);
			const float a11 = (float)fixedToDouble(matrix.m[1][1]);
			const float a21 = (float)fixedToDouble(matrix.m[2][1]);
			const float w0 = (float)fractToDouble(matrix.m[0][2]);
			const float w1 = (float)fractToDouble(matrix.m[1][2]);
			const float w2 = (float)fractToDouble(matrix.m[2][2]);
			float x;
			float y;

			// With the reset flag the move is from the place that the origin has on the picture
			if (resetTranslation) {
				x = (float)(fixedToDouble(horizontal) - (double)a20 / (double)w2);
				y = (float)(fixedToDouble(vertical) - (double)a21 / (double)w2);
			} else {
				x = (float)fixedToDouble(horizontal);
				y = (float)fixedToDouble(vertical);
			}

			matrix.m[0][0] = wiredDoubleToFixed((double)x * (double)w0 + (double)a00);
			matrix.m[1][0] = wiredDoubleToFixed((double)x * (double)w1 + (double)a10);
			matrix.m[2][0] = wiredDoubleToFixed((double)x * (double)w2 + (double)a20);
			matrix.m[0][1] = wiredDoubleToFixed((double)y * (double)w0 + (double)a01);
			matrix.m[1][1] = wiredDoubleToFixed((double)y * (double)w1 + (double)a11);
			matrix.m[2][1] = wiredDoubleToFixed((double)y * (double)w2 + (double)a21);
		} else {
			if (resetTranslation) {
				matrix.m[2][0] = 0;
				matrix.m[2][1] = 0;
			}

			matrixTranslate(matrix, horizontal, vertical);
		}

		return sprites.setSpriteMatrix(spriteId, matrix);
	}

	static ComponentResult scale(Version version, SpriteMediaHandler &sprites, int32 spriteId, WiredParameterReader &reader) {
		Fixed horizontalScale = 0;
		Fixed verticalScale = 0;

		ComponentResult result = reader.readFixed(1, horizontalScale, nullptr);
		if (result == kNoErr)
			result = reader.readFixed(2, verticalScale, nullptr);

		Matrix matrix;
		if (result == kNoErr)
			result = sprites.spriteMatrix(spriteId, matrix);

		// Before 5.02 the matrix is asked for a second time
		if (result == kNoErr && version < kVersion5_02)
			result = sprites.spriteMatrix(spriteId, matrix);

		if (result != kNoErr)
			return result;

		if (version >= kVersion5_02 && matrixType(matrix) == kMatrixPerspective) {
			// A scale about the place that the origin has on the picture, put after the matrix
			const float pivotX = (float)fixedToDouble(matrix.m[2][0]);
			const float pivotY = (float)fixedToDouble(matrix.m[2][1]);
			const float projection = (float)fractToDouble(matrix.m[2][2]);
			Matrix change;
			matrixIdentity(change);
			change.m[0][0] = horizontalScale;
			change.m[1][1] = verticalScale;
			change.m[2][0] = wiredDoubleToFixed((1.0 - fixedToDouble(horizontalScale)) * (double)pivotX / (double)projection);
			change.m[2][1] = wiredDoubleToFixed((1.0 - fixedToDouble(verticalScale)) * (double)pivotY / (double)projection);
			matrixConcat(change, matrix);
		} else {
			const Fixed pivotX = matrix.m[2][0];
			const Fixed pivotY = matrix.m[2][1];
			matrixTranslate(matrix, negated(pivotX), negated(pivotY));
			matrixScale(matrix, horizontalScale, verticalScale, 0, 0);
			matrixTranslate(matrix, pivotX, pivotY);
		}

		return sprites.setSpriteMatrix(spriteId, matrix);
	}

	static ComponentResult rotate(Version version, SpriteMediaHandler &sprites, int32 spriteId, WiredParameterReader &reader) {
		Fixed degrees = 0;
		ComponentResult result = reader.readFixed(1, degrees, nullptr);

		Matrix matrix;
		if (result == kNoErr)
			result = sprites.spriteMatrix(spriteId, matrix);

		if (result != kNoErr)
			return result;

		if (version >= kVersion5_02 && matrixType(matrix) == kMatrixPerspective) {
			// A turn about the place that the origin has on the picture (the place is divided by the
			// projective term in extended precision, and then rounded to a float), put after the matrix
			const float pivotX = (float)fixedToDouble(matrix.m[2][0]);
			const float pivotY = (float)fixedToDouble(matrix.m[2][1]);
			const double projection = fractToDouble(matrix.m[2][2]);
			const float centerX = (float)((double)pivotX / projection);
			const float centerY = (float)((double)pivotY / projection);
			Matrix rotation;
			matrixIdentity(rotation);
			wiredRotateMatrix(rotation, degrees);
			const float cos00 = (float)fixedToDouble(rotation.m[0][0]);
			const float sin10 = (float)fixedToDouble(rotation.m[1][0]);
			const float sin01 = (float)fixedToDouble(rotation.m[0][1]);
			const float cos11 = (float)fixedToDouble(rotation.m[1][1]);
			rotation.m[2][0] = wiredDoubleToFixed((1.0 - (double)cos00) * (double)centerX - (double)sin10 * (double)centerY);
			rotation.m[2][1] = wiredDoubleToFixed((1.0 - (double)cos11) * (double)centerY - (double)sin01 * (double)centerX);
			matrixConcat(rotation, matrix);
		} else {
			const Fixed pivotX = matrix.m[2][0];
			const Fixed pivotY = matrix.m[2][1];
			matrixTranslate(matrix, negated(pivotX), negated(pivotY));
			wiredRotateMatrix(matrix, degrees);
			matrixTranslate(matrix, pivotX, pivotY);
		}

		return sprites.setSpriteMatrix(spriteId, matrix);
	}

	// The image is stretched over four points: the matrix takes its corners, as the registration point
	// of the image puts them, to the four numbers of the action
	static ComponentResult stretch(Version version, SpriteMediaHandler &sprites, int32 spriteId, WiredParameterReader &reader) {
		int16 imageIndex = 0;
		ComponentResult result = sprites.spriteImageIndex(spriteId, imageIndex);
		Fixed registrationX = 0;
		Fixed registrationY = 0;
		if (result == kNoErr)
			result = sprites.imageRegistrationPoint(imageIndex, registrationX, registrationY);

		int16 width = 0;
		int16 height = 0;
		if (result == kNoErr)
			result = sprites.spriteImageSize(spriteId, width, height);

		if (result != kNoErr)
			return result;

		// The corners of the image, as the shape of the old release holds them: the number of points and then the points
		const Fixed right = (Fixed)((uint32)(int32)width << 16);
		const Fixed bottom = (Fixed)((uint32)(int32)height << 16);
		Fixed source[9];
		source[0] = 4;
		source[1] = negated(registrationX);
		source[2] = negated(registrationY);
		source[3] = (Fixed)((uint32)right - (uint32)registrationX);
		source[4] = negated(registrationY);
		source[5] = (Fixed)((uint32)right - (uint32)registrationX);
		source[6] = (Fixed)((uint32)bottom - (uint32)registrationY);
		source[7] = negated(registrationX);
		source[8] = (Fixed)((uint32)bottom - (uint32)registrationY);

		Fixed target[9];
		target[0] = 4;
		for (uint i = 0; i < 8; i++) {
			result = reader.readFixed(i + 1, target[i + 1], nullptr);
			if (result != kNoErr)
				return result;
		}

		Matrix matrix;
		matrixIdentity(matrix);
		if (version >= kVersion4_12)
			matrixFromQuads(matrix, source + 1, target + 1);
		else
			wiredMatrixFromGeometry(source, target, matrix);

		return sprites.setSpriteMatrix(spriteId, matrix);
	}
};

// The actions of the track: the variables that the actions and the operands share, and the sprites that
// the actions make and take away
class SpriteTrackActions : public WiredActionHandler {
public:
	ComponentResult execute(WiredContext &context, int32 command, const WiredActionList &actions, WiredAtom action) override {
		const Version version = wiredVersion(context);

		ModernTrack *track = context.resolveTrack(actions, action);
		if (!track)
			return kTrackNotInMovie;

		SpriteMediaHandler *sprites = spriteHandlerOf(track);
		if (!sprites)
			return kMediaTypesDontMatch;

		// Before 4.1.2 the track has the one action that sets a variable
		if (version < kVersion4_12 && command != kSetVariable)
			return kParamErr;

		WiredParameters parameters(context, actions, action);

		switch (command) {
		case kSetVariable:
			return setVariable(*sprites, parameters);
		case kNewSprite:
			return newSprite(*sprites, parameters);
		case kDisposeSprite:
			return disposeSprite(*sprites, parameters);
		case kSetVariableToText:
			return setVariableToText(*sprites, parameters);
		case kConcatVariables:
			return concatVariables(*sprites, parameters);
		case kSetVariableToMovieUrl:
		case kSetVariableToMovieBaseUrl:
			return setVariableToMovieUrl(version, action, *sprites, parameters);
		default:
			return kParamErr;
		}
	}

private:
	enum {
		kSetVariable = 7168,
		kNewSprite = 7169,
		kDisposeSprite = 7170,
		kSetVariableToText = 7171,
		kConcatVariables = 7172,
		kSetVariableToMovieUrl = 7173,
		kSetVariableToMovieBaseUrl = 7174
	};

	static ComponentResult setVariable(SpriteMediaHandler &sprites, WiredParameters &parameters) {
		int32 variableId = 0;
		float value = 0.0f;

		ComponentResult result = parameters.readLong(1, variableId);
		if (result != kNoErr)
			return result;

		result = parameters.readFloat(2, value);
		if (result != kNoErr)
			return result;

		return sprites.setActionVariable(variableId, value);
	}

	static ComponentResult newSprite(SpriteMediaHandler &sprites, WiredParameters &parameters) {
		SpriteMediaHandler::NewSprite sprite;

		ComponentResult result = parameters.readLong(1, sprite.spriteId);
		if (result == kNoErr)
			result = parameters.readShort(2, sprite.imageIndex);

		if (result == kNoErr)
			result = parameters.readMatrix(3, sprite.matrix);

		if (result == kNoErr)
			result = parameters.readShort(4, sprite.visible);

		if (result == kNoErr)
			result = parameters.readShort(5, sprite.layer);

		if (result == kNoErr)
			result = parameters.readGraphicsMode(6, sprite.mode);

		if (result == kNoErr)
			result = parameters.readLong(7, sprite.actionHandlerId);

		if (result != kNoErr)
			return result;

		return sprites.newSprite(sprite);
	}

	static ComponentResult disposeSprite(SpriteMediaHandler &sprites, WiredParameters &parameters) {
		int32 spriteId = 0;
		ComponentResult result = parameters.readLong(1, spriteId);
		if (result != kNoErr)
			return result;

		return sprites.disposeSprite(spriteId);
	}

	static ComponentResult setVariableToText(SpriteMediaHandler &sprites, WiredParameters &parameters) {
		int32 variableId = 0;
		Common::String text;

		ComponentResult result = parameters.readLong(1, variableId);
		if (result != kNoErr)
			return result;

		result = parameters.readCString(2, text);
		if (result != kNoErr)
			return result;

		return sprites.setActionVariableToText(variableId, text);
	}

	// A variable that is not there, or whose number is not a variable, counts as an empty text
	static Common::String textOfVariable(const SpriteMediaHandler &sprites, int32 variableId) {
		bool isText = false;
		Common::String text;
		if (sprites.actionVariableText(variableId, isText, text) != kNoErr)
			return Common::String();

		return text;
	}

	static ComponentResult concatVariables(SpriteMediaHandler &sprites, WiredParameters &parameters) {
		int32 firstVariableId = 0;
		int32 secondVariableId = 0;
		int32 destinationVariableId = 0;

		ComponentResult result = parameters.readLong(1, firstVariableId);
		if (result == kNoErr)
			result = parameters.readLong(2, secondVariableId);

		if (result == kNoErr)
			result = parameters.readLong(3, destinationVariableId);

		// What the setting of the variable answers is not used
		if (result == kNoErr)
			sprites.setActionVariableToText(destinationVariableId, textOfVariable(sprites, firstVariableId) + textOfVariable(sprites, secondVariableId));

		return result;
	}

	// The host does not give a movie the address that it came from, so the text that the variable is given is
	// the one that the original gives a movie that has no address: an empty one. When the first parameter
	// cannot be read, a release before 5.02 sets the variable that has the number of the action atom.
	static ComponentResult setVariableToMovieUrl(Version version, WiredAtom action, SpriteMediaHandler &sprites, WiredParameters &parameters) {
		int32 variableId = version >= kVersion5_02 ? 0 : (int32)action;
		int32 given = 0;
		if (parameters.readLong(1, given) == kNoErr)
			variableId = given;

		sprites.setActionVariableToText(variableId, Common::String());
		return kNoErr;
	}
};

} // End of anonymous namespace

void createWiredSpriteActions(WiredEngine &engine) {
	SpriteActions *handler = new SpriteActions();
	engine.adoptActionHandler(handler);
	engine.registerActions(3072, 3083, handler);
}

void createWiredSpriteTrackActions(WiredEngine &engine) {
	SpriteTrackActions *handler = new SpriteTrackActions();
	engine.adoptActionHandler(handler);
	engine.registerActions(7168, 7174, handler);
}

} // End of namespace QuickTimeModern
