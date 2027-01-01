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

// The set up keeps the products and sums apart: a compiler must not fuse them into one rounding.
#ifdef _MSC_VER
#pragma fp_contract(off)
#else
#pragma STDC FP_CONTRACT OFF
#endif

#include "video/quicktime/vr/numerics.h"

#include "video/quicktime/vr/warp_quad.h"

namespace QuickTimeVr {

namespace {

// The tangents of the angles where the pieces of the fit of the projection meet, then a last one
// that no view reaches.
const float kBreakpoints[18] = {
	-5.0f, -3.5999999f, -2.70000005f, -2.0f, -1.39999998f, -1.0f,
	-0.577350259f, -0.288675129f, 0.0f, 0.288675129f, 0.577350259f, 1.0f,
	1.39999998f, 2.0f, 2.70000005f, 3.5999999f, 5.0f, 127.0f
};

// For every piece the three coefficients of the polynomial of the pan, then the three of the
// polynomial of the tilt.
const float kPieces[108] = {
	-1.13637412f, 0.0621433295f, 0.00290638651f, 0.421828747f, 0.0589062646f, 0.00269818865f,
	-0.902413189f, 0.152387232f, 0.0116466349f, 0.648517072f, 0.145484105f, 0.0110086715f,
	-0.704441011f, 0.262222141f, 0.026910685f, 0.82125777f, 0.241123334f, 0.0242725797f,
	-0.494067758f, 0.418933719f, 0.0561456718f, 0.983836234f, 0.361776352f, 0.0466965698f,
	-0.267842442f, 0.647346735f, 0.11392083f, 1.11736572f, 0.495125949f, 0.0800584778f,
	-0.0902412012f, 0.897591054f, 0.202282399f, 1.16104209f, 0.553340495f, 0.0994182453f,
	0.00510477275f, 1.08765495f, 0.29730469f, 1.10129046f, 0.423979461f, 0.0294865761f,
	0.0121507272f, 1.10271597f, 0.302507848f, 1.02202201f, 0.152179509f, -0.205100194f,
	0.0f, 1.01090181f, 0.126150087f, 1.00014639f, 0.00764779933f, -0.447792888f,
	0.0f, 1.01090181f, -0.126150087f, 1.00014639f, -0.00764779933f, -0.447792888f,
	-0.0121507272f, 1.10271597f, -0.302507848f, 1.02202201f, -0.152179509f, -0.205100194f,
	-0.00510477275f, 1.08765495f, -0.29730469f, 1.10129046f, -0.423979461f, 0.0294865761f,
	0.0902412012f, 0.897591054f, -0.202282399f, 1.16104209f, -0.553340495f, 0.0994182453f,
	0.267842442f, 0.647346735f, -0.11392083f, 1.11736572f, -0.495125949f, 0.0800584778f,
	0.494067758f, 0.418933719f, -0.0561456718f, 0.983836234f, -0.361776352f, 0.0466965698f,
	0.704441011f, 0.262222141f, -0.026910685f, 0.82125777f, -0.241123334f, 0.0242725797f,
	0.902413189f, 0.152387232f, -0.0116466349f, 0.648517072f, -0.145484105f, 0.0110086715f,
	1.13637412f, 0.0621433295f, -0.00290638651f, 0.421828747f, -0.0589062646f, 0.00269818865f
};

const int kLastPiece = 17;

// How many widths of the canvas the set up adds to bring the middle of the picture into it, at
// most.
const int kMaxTurns = 4096;

uint32 floatBits(float value) {
	union {
		float f;
		uint32 bits;
	} converter;
	converter.f = value;
	return converter.bits;
}

bool isFinite(float value) {
	return value - value == 0.0f;
}

// How far into a pixel of the canvas the position of a pixel of the picture is taken: the middle
// for the copy, less for the means.
double sampleOffsetOf(PixelKind kind, int level) {
	if (kind == kPixelIndexed8 || level == kLevelNearest)
		return 0.5;

	if (level == kLevelAverage)
		return 0.25;

	return 0.03125;
}

// The rounding of a 16.16 value of the set up that keeps doubles: there is no float in between.
int32 roundInlineFixed(double value) {
	return ftol32(value + (!(value >= 0.0) ? -0.5 : 0.5));
}

} // End of anonymous namespace

QuadWarp::QuadWarp(QuickTime::Version version) : _version(version), _unfilledPiecesUsed(0) {
}

int QuadWarp::levelOf(uint32 quality) const {
	if (quality < (_version >= QuickTime::kVersion5_02 ? 0x201u : (_version >= QuickTime::kVersion4_12 ? 0x200u : 0u)))
		return kLevelNearest;

	return quality >= 0x300 ? kLevelBlend : kLevelAverage;
}

int32 QuadWarp::roundFixed(double value) const {
	if (_version >= QuickTime::kVersion3_0 && _version < QuickTime::kVersion5_02) {
		// The value is rounded to a float, half a unit is added away from zero, and the sum is
		// rounded to a float again
		const float argument = (float)value;
		const double rounded = floatBits(argument) > 0x80000000u ? (double)argument - 0.5 : (double)argument + 0.5;
		return ftol32((double)(float)rounded);
	}

	const float argument = (float)value;
	return ftol32(!(argument >= 0.0f) ? (double)argument - 0.5 : (double)argument + 0.5);
}

bool QuadWarp::render(const PanoWarpPacket &packet, Graphics::ManagedSurface &destination, const Common::Rect &area) {
	const PixelKind kind = packet.canvasKind;
	const QuadKernels *kernels = quadKernels(kind);

	if (!kernels || destination.format.bytesPerPixel != kernels->bytes || !packet.canvas)
		return false;

	if (area.isEmpty() || area.left < 0 || area.top < 0 || area.right > destination.w || area.bottom > destination.h)
		return false;

	if (packet.canvasExtentX <= 0 || packet.canvasRowBytes <= 0 || (int64)packet.canvasRowBytes < (int64)packet.canvasExtentX * kernels->bytes)
		return false;

	if (!isFinite(packet.verticalScale) || !isFinite(packet.horizontalScale) || !isFinite(packet.verticalOffset) || !isFinite(packet.focalLength) ||
	    !isFinite(packet.pan) || !isFinite(packet.tilt) || !isFinite(packet.panRangeMax) || !(packet.horizontalScale > 0.0f) || !(packet.focalLength > 0.0f))
		return false;

	if (area.height() < 2)
		return true;

	Band band;
	band.canvas = packet.canvas;
	band.canvasRowBytes = packet.canvasRowBytes;
	band.canvasWidth = packet.canvasExtentX;

	// The pan is counted in turns of the strip that the original kept in memory when the canvas was
	// too wide for it. The picture reads the same pixels, from the turn of the strip that the first
	// column is in, and the numbers are the ones of the strip. A picture that is wider than the
	// strip would need more than one turn of it, which a row does not do: it keeps the whole
	// canvas.
	band.stripWidth = band.canvasWidth;
	if (packet.stripExtentX > 0 && packet.stripExtentX < packet.canvasExtentX && packet.canvasExtentX % packet.stripExtentX == 0 &&
	    (double)packet.visibleHalfWidth * 2.0 + 8.0 <= (double)packet.stripExtentX)
		band.stripWidth = packet.stripExtentX;

	band.destination = (byte *)destination.getBasePtr(area.left, area.top);
	band.destinationRowBytes = destination.pitch;
	band.width = area.width();
	band.height = area.height();
	band.level = levelOf(packet.imagingQuality);
	band.kind = kind;
	band.kernels = kernels;
	band.verticalScale = packet.verticalScale;
	band.horizontalScale = packet.horizontalScale;
	band.verticalOffset = packet.verticalOffset;
	band.panLimitPixels = packet.panLimitPixels;
	band.panWrapOffset = (int32)((uint32)packet.panLimitPixels % (uint32)band.stripWidth);
	band.stripBase = (int32)(((uint32)packet.panLimitPixels - (uint32)band.panWrapOffset) % (uint32)band.canvasWidth);
	band.negatedTilt = -packet.tilt;
	band.focalLength = packet.focalLength;

	const double distance = (double)packet.panRangeMax - (double)packet.pan;
	band.panDistance = (float)distance;
	if (packet.fullCircle) {
		if (_version >= QuickTime::kVersion3_0 && _version < QuickTime::kVersion5_02)
			band.panDistance = (float)((double)band.panDistance - 1.0 / (double)band.horizontalScale);
		else
			band.panDistance = (float)(distance - 1.0 / (double)band.horizontalScale);
	}

	if (packet.projectionKind)
		return drawPerspective(band);

	return drawLinear(band);
}

// The columns of the canvas that a position along the row of the strip is counted from: in the
// first part the strip as it lies in the canvas, in the second one turn of the strip on.
void QuadWarp::setColumnOffsets(const Band &band, int32 column, int32 *offsets) {
	offsets[0] = (int32)((uint32)column + (uint32)band.stripBase);
	offsets[1] = (int32)((uint32)column - (uint32)band.stripWidth + (uint32)((band.stripBase + band.stripWidth) % band.canvasWidth));
}

// The set up that rounds to 32-bit floats where the original stored them.
bool QuadWarp::setUpPerspectiveWithFloats(const Band &band, Perspective &state) {
	const float halfWidth = (float)((double)(band.width - 1) * 0.5);
	const float halfHeight = (float)((double)(band.height - 1) * 0.5);
	const float sampleOffset = (float)sampleOffsetOf(band.kind, band.level);
	state.leftEdge = -halfWidth;

	const double cosine = cos((double)band.negatedTilt);
	state.denominatorStep = (float)-sin((double)band.negatedTilt);
	state.denominator = (float)((double)band.focalLength * cosine - (double)state.denominatorStep * (double)halfHeight);
	state.numeratorStep = (float)cosine;
	state.numerator = (float)-((double)band.focalLength * (double)state.denominatorStep + cosine * (double)halfHeight);

	const double panOffsetValue = (double)band.panDistance * (double)band.horizontalScale - (double)band.panLimitPixels + (double)band.panWrapOffset;
	float panOffset = (float)panOffsetValue;

	if (!(panOffsetValue >= 0.0)) {
		double wrapped;
		int turns = 0;
		do {
			wrapped = (double)panOffset + (double)(float)(double)(uint32)band.stripWidth;
			panOffset = (float)wrapped;
		} while (!(wrapped >= 0.0) && ++turns < kMaxTurns);

		if (!(wrapped >= 0.0))
			return false;
	}

	state.verticalOffsetFixed = (float)(((double)band.verticalOffset + (double)sampleOffset) * 262144.0);

	// The edge of the picture that is the steepest is where the denominator is the smallest
	float edgeDenominator;
	if (floatBits(state.denominatorStep) > 0x80000000u)
		edgeDenominator = (float)((double)(band.height - 1) * (double)state.denominatorStep + (double)state.denominator);
	else
		edgeDenominator = state.denominator;

	const float tangentOfEdge = (float)((double)state.leftEdge / (double)edgeDenominator);
	state.firstPiece = 0;
	do {
		if ((double)kBreakpoints[state.firstPiece] > (double)tangentOfEdge)
			break;

		state.firstPiece++;
	} while (state.firstPiece < kPieceCount);

	const double edgeAngle = atan2(-(double)tangentOfEdge, 1.0) * (double)band.horizontalScale;
	float angleOffset = (float)edgeAngle;
	bool edgeInside = false;

	if (edgeAngle >= (double)panOffset) {
		angleOffset = -panOffset;
		panOffset = (float)((double)(uint32)band.stripWidth + (double)panOffset);
	} else {
		const double remaining = (double)(uint32)band.stripWidth - (double)panOffset;
		const float remainingStored = (float)remaining;
		if (remaining > (double)angleOffset)
			edgeInside = true;
		else
			angleOffset = remainingStored;
	}

	if (edgeInside) {
		state.edgeDX = 0;
		state.edgeX = (int32)((uint32)band.width << 18);
	} else {
		const double tangent = tan(((double)angleOffset + 1.0) / (double)band.horizontalScale);
		const float tangentStored = (float)tangent;
		state.edgeX = roundFixed((tangent * (double)state.denominator + (double)halfWidth + 1.0) * 262144.0);
		state.edgeDX = roundFixed((double)state.denominatorStep * (double)tangentStored * 262144.0);
	}

	const int32 columnA = ftol32((double)panOffset);
	setColumnOffsets(band, columnA, state.row.columnOffset);
	fillPieces(band, state, (float)(((double)sampleOffset - (double)columnA + (double)panOffset) * 262144.0));
	return true;
}

bool QuadWarp::setUpPerspectiveWithDoubles(const Band &band, Perspective &state) {
	const float halfWidth = (float)((double)(band.width - 1) * 0.5);
	const float halfHeight = (float)((double)(band.height - 1) * 0.5);
	const float sampleOffset = (float)sampleOffsetOf(band.kind, band.level);
	state.leftEdge = -halfWidth;

	const double cosine = cos((double)band.negatedTilt);
	state.denominatorStep = (float)-sin((double)band.negatedTilt);
	state.denominator = (float)((double)band.focalLength * cosine - (double)state.denominatorStep * (double)halfHeight);
	state.numeratorStep = (float)cosine;
	state.numerator = (float)-((double)band.focalLength * (double)state.denominatorStep + cosine * (double)halfHeight);

	double panOffsetValue = (double)band.panDistance * (double)band.horizontalScale - (double)band.panLimitPixels + (double)band.panWrapOffset;
	float panOffset = (float)panOffsetValue;

	if (!(panOffsetValue >= 0.0)) {
		int turns = 0;
		do
			panOffsetValue = panOffsetValue + (double)(uint32)band.stripWidth;
		while (!(panOffsetValue >= 0.0) && ++turns < kMaxTurns);

		if (!(panOffsetValue >= 0.0))
			return false;

		panOffset = (float)panOffsetValue;
	}

	state.verticalOffsetFixed = (float)(((double)sampleOffset + (double)band.verticalOffset) * 262144.0);

	double edgeDenominator;
	if (!(state.denominatorStep >= 0.0f))
		edgeDenominator = (double)(band.height - 1) * (double)state.denominatorStep + (double)state.denominator;
	else
		edgeDenominator = (double)state.denominator;

	const double tangentOfEdge = (double)state.leftEdge / edgeDenominator;
	state.firstPiece = 0;
	do {
		if (!(tangentOfEdge >= (double)kBreakpoints[state.firstPiece]))
			break;

		state.firstPiece++;
	} while (state.firstPiece < kPieceCount);

	const float edgeAngle = (float)(atan2(-tangentOfEdge, 1.0) * (double)band.horizontalScale);
	bool edgeInside = false;
	double angleDistance;

	if (!(panOffsetValue > (double)edgeAngle)) {
		angleDistance = -panOffsetValue;
		panOffset = (float)((double)(uint32)band.stripWidth + (double)panOffset);
	} else {
		angleDistance = (double)band.stripWidth - panOffsetValue;
		if (angleDistance > (double)edgeAngle)
			edgeInside = true;
	}

	if (edgeInside) {
		state.edgeDX = 0;
		state.edgeX = (int32)((uint32)band.width << 18);
	} else {
		const double tangent = tan((angleDistance + 1.0) / (double)band.horizontalScale);
		const float tangentStored = (float)tangent;
		state.edgeX = roundFixed((double)(float)((tangent * (double)state.denominator + (double)halfWidth + 1.0) * 262144.0));
		state.edgeDX = roundFixed((double)(float)((double)tangentStored * (double)state.denominatorStep * 262144.0));
	}

	const int32 columnA = ftol32((double)panOffset);
	setColumnOffsets(band, columnA, state.row.columnOffset);
	fillPieces(band, state, (float)(((double)panOffset - (double)columnA + (double)sampleOffset) * 262144.0));
	return true;
}

// Scale the pieces from the one that the edge of the picture is in to the ones past its middle, to
// the canvas in 14.18.
void QuadWarp::fillPieces(const Band &band, Perspective &state, float rowFixedOffset) {
	int pieceCount = 19 - 2 * state.firstPiece;
	const float verticalScaleFixed = (float)((double)band.verticalScale * 262144.0);
	const float horizontalScaleFixed = (float)((double)band.horizontalScale * 262144.0);

	if (!state.firstPiece)
		pieceCount--;

	memset(state.pieces, 0, sizeof(state.pieces));
	if (pieceCount > kPieceCount - state.firstPiece)
		pieceCount = kPieceCount - state.firstPiece;

	state.endPiece = state.firstPiece + (pieceCount > 0 ? pieceCount : 0);

	for (int i = 0; i < pieceCount; i++) {
		const float *source = &kPieces[6 * (state.firstPiece + i)];
		Piece &piece = state.pieces[state.firstPiece + i];
		piece.x0 = (float)((double)source[0] * (double)horizontalScaleFixed + (double)rowFixedOffset);
		piece.x1 = (float)((double)source[1] * (double)horizontalScaleFixed);
		piece.x2 = (float)((double)source[2] * (double)horizontalScaleFixed);
		piece.y0 = (float)((double)source[3] * (double)verticalScaleFixed);
		piece.y1 = (float)((double)source[4] * (double)verticalScaleFixed);
		piece.y2 = (float)((double)source[5] * (double)verticalScaleFixed);
	}
}

// The spans of the next row, from the numbers of the set up rounded to floats where the original
// stored them.
void QuadWarp::advanceRowWithFloats(const Band &band, Perspective &state) {
	state.denominator = (float)((double)state.denominatorStep + (double)state.denominator);
	state.edgeX = (int32)((uint32)state.edgeX + (uint32)state.edgeDX);

	const float denominator = state.denominator;
	const double reciprocalExact = 1.0 / (double)denominator;
	const float reciprocal = (float)reciprocalExact;
	float position = (float)(reciprocalExact * (double)state.leftEdge);
	state.numerator = (float)((double)state.numeratorStep + (double)state.numerator);
	const float rowScale = (float)((double)state.numerator * (double)reciprocal);

	int32 widthBefore = 0;
	if (state.edgeX > 0) {
		widthBefore = state.edgeX >> 18;
		if (band.width < widthBefore)
			widthBefore = band.width;
	}

	const double squareStep = (double)reciprocal * (double)reciprocal * 2.0;
	int piece = state.firstPiece < kLastPiece ? state.firstPiece : kLastPiece;
	const int32 total = band.width - widthBefore;
	const float scaleX = (float)squareStep;
	const float scaleY = (float)(squareStep * (double)rowScale);

	if (!((double)kBreakpoints[piece] > (double)position)) {
		bool below;
		do {
			below = !((double)position >= (double)kBreakpoints[piece + 1]);
			piece++;
		} while (!below && piece < kLastPiece);
	}

	QuadSpan *span = state.row.spans;
	int32 remaining = widthBefore;
	int spans = 0;

	for (int part = 0; part < 2; part++) {
		state.row.spanCount[part] = 0;
		if (remaining) {
			while (remaining && spans < QuadRow::kMaxSpans) {
				int32 length = ftol32(((double)kBreakpoints[piece] - (double)position) * (double)denominator);
				while (length <= 0 && piece < kLastPiece) {
					piece++;
					length = ftol32(((double)kBreakpoints[piece] - (double)position) * (double)denominator);
				}

				if (length < 0)
					length = 0;

				remaining -= length;
				if (remaining < 0) {
					length += remaining;
					remaining = 0;
				}

				const double square = (double)position * (double)position;
				const Piece &p = state.pieces[piece];
				const double rate = ((double)position * 2.0 + (double)reciprocal) * (double)reciprocal;
				if (piece < state.firstPiece || piece >= state.endPiece)
					_unfilledPiecesUsed++;

				span->count = length;
				span->x = ftol32((double)p.x2 * square + (double)p.x1 * (double)position + (double)p.x0);
				span->dx = ftol32((double)p.x1 * (double)reciprocal + (double)p.x2 * rate);
				span->ddx = ftol32((double)p.x2 * (double)scaleX);
				span->y = ftol32((square * (double)p.y2 + (double)p.y1 * (double)position + (double)p.y0) * (double)rowScale +
				                 (double)state.verticalOffsetFixed);
				span->dy = ftol32((rate * (double)p.y2 + (double)p.y1 * (double)reciprocal) * (double)rowScale);
				span->ddy = ftol32((double)p.y2 * (double)scaleY);

				state.row.spanCount[part]++;
				spans++;
				span++;
				if (piece < kLastPiece)
					piece++;

				position = (float)((double)length * (double)reciprocal + (double)position);
			}

			if (piece > 0)
				piece--;
		}

		remaining = total;
	}
}

void QuadWarp::advanceRowWithDoubles(const Band &band, Perspective &state) {
	const double denominatorValue = (double)state.denominatorStep + (double)state.denominator;
	state.denominator = (float)denominatorValue;
	state.edgeX = (int32)((uint32)state.edgeX + (uint32)state.edgeDX);

	const double reciprocal = 1.0 / denominatorValue;
	double position = reciprocal * (double)state.leftEdge;
	const double numeratorValue = (double)state.numeratorStep + (double)state.numerator;
	state.numerator = (float)numeratorValue;
	const float rowScale = (float)(numeratorValue * reciprocal);

	int32 widthBefore = 0;
	if (state.edgeX > 0) {
		widthBefore = state.edgeX >> 18;
		if (band.width < widthBefore)
			widthBefore = band.width;
	}

	int piece = state.firstPiece < kLastPiece ? state.firstPiece : kLastPiece;
	const int32 total = band.width - widthBefore;
	const double squareStep = reciprocal * reciprocal * 2.0;
	const double rowScaledSquareStep = squareStep * (double)rowScale;

	while (!((double)kBreakpoints[piece] > position) && piece < kLastPiece)
		piece++;

	QuadSpan *span = state.row.spans;
	int32 remaining = widthBefore;
	int spans = 0;

	for (int part = 0; part < 2; part++) {
		state.row.spanCount[part] = 0;
		if (remaining) {
			while (remaining && spans < QuadRow::kMaxSpans) {
				int32 length = ftol32(((double)kBreakpoints[piece] - position) * denominatorValue);
				while (length <= 0 && piece < kLastPiece) {
					piece++;
					length = ftol32(((double)kBreakpoints[piece] - position) * denominatorValue);
				}

				if (length < 0)
					length = 0;

				remaining -= length;
				if (remaining < 0) {
					length += remaining;
					remaining = 0;
				}

				const double square = position * position;
				const Piece &p = state.pieces[piece];
				const float rate = (float)((position * 2.0 + reciprocal) * reciprocal);
				if (piece < state.firstPiece || piece >= state.endPiece)
					_unfilledPiecesUsed++;

				span->count = length;
				span->x = ftol32((double)p.x2 * square + (double)p.x1 * position + (double)p.x0);
				span->dx = ftol32(reciprocal * (double)p.x1 + (double)rate * (double)p.x2);
				span->ddx = ftol32(squareStep * (double)p.x2);
				span->y = ftol32((square * (double)p.y2 + position * (double)p.y1 + (double)p.y0) * (double)rowScale + (double)state.verticalOffsetFixed);
				span->dy = ftol32((reciprocal * (double)p.y1 + (double)rate * (double)p.y2) * (double)rowScale);
				span->ddy = ftol32(rowScaledSquareStep * (double)p.y2);

				state.row.spanCount[part]++;
				spans++;
				span++;
				if (piece < kLastPiece)
					piece++;

				position = (double)length * reciprocal + position;
			}

			if (piece > 0)
				piece--;
		}

		remaining = total;
	}
}

bool QuadWarp::drawPerspective(const Band &band) {
	Perspective state;
	memset(&state, 0, sizeof(state));

	if (_version >= QuickTime::kVersion3_0 && _version < QuickTime::kVersion5_02) {
		if (!setUpPerspectiveWithFloats(band, state))
			return false;
	} else if (!setUpPerspectiveWithDoubles(band, state)) {
		return false;
	}

	// The first row is one step from these
	state.numerator = (float)((double)state.numerator - (double)state.numeratorStep);
	state.edgeX = (int32)((uint32)state.edgeX - (uint32)state.edgeDX);
	state.denominator = (float)((double)state.denominator - (double)state.denominatorStep);

	byte *destination = band.destination;
	for (int32 row = 0; row < band.height; row++) {
		if (_version >= QuickTime::kVersion3_0 && _version < QuickTime::kVersion5_02)
			advanceRowWithFloats(band, state);
		else
			advanceRowWithDoubles(band, state);

		band.kernels->perspective[band.level](state.row, band.canvas, band.canvasRowBytes, destination);
		destination += band.destinationRowBytes;
	}

	return true;
}

bool QuadWarp::drawLinear(const Band &band) {
	const double sampleOffsetValue = sampleOffsetOf(band.kind, band.level);
	const float halfWidth = (float)((double)(uint32)(band.width - 1) * 0.5);
	const float halfHeight = (float)((double)(uint32)(band.height - 1) * 0.5);

	int32 y;
	int32 dy;
	int32 x;
	uint32 dx;

	if (_version >= QuickTime::kVersion3_0 && _version < QuickTime::kVersion5_02) {
		const float sampleOffset = (float)sampleOffsetValue;
		double rate = (double)band.verticalScale / (double)band.focalLength;
		const float stepY = (float)rate;
		dy = roundFixed(rate * 65536.0);
		const double tiltRise = tan((double)band.negatedTilt) * (double)band.verticalScale;
		y = roundFixed((tiltRise + ((double)band.verticalOffset - (double)halfHeight * (double)stepY) + (double)sampleOffset) * 65536.0);
		rate = (double)band.horizontalScale / (double)band.focalLength;
		const float stepX = (float)rate;
		dx = (uint32)roundFixed(rate * 65536.0);
		const double panPixels = (double)band.panDistance * (double)band.horizontalScale - (double)band.panLimitPixels;
		x = roundFixed((panPixels - (double)halfWidth * (double)stepX + (double)band.panWrapOffset) * 65536.0);
	} else {
		double rate = (double)band.verticalScale / (double)band.focalLength;
		dy = roundInlineFixed(rate * 65536.0);
		const double tiltRise = tan((double)band.negatedTilt) * (double)band.verticalScale;
		y = roundInlineFixed((tiltRise + ((double)band.verticalOffset - rate * (double)halfHeight) + sampleOffsetValue) * 65536.0);
		rate = (double)band.horizontalScale / (double)band.focalLength;
		dx = (uint32)roundInlineFixed(rate * 65536.0);
		const double panPixels = (double)band.panDistance * (double)band.horizontalScale - rate * (double)halfWidth;
		x = roundInlineFixed((panPixels - (double)band.panLimitPixels + (double)band.panWrapOffset) * 65536.0);
	}

	if (dx == 0)
		return false;

	if (x < 0) {
		const int32 span = (int32)((uint32)band.stripWidth << 16);
		if (span <= 0)
			return false;

		do
			x = (int32)((uint32)x + (uint32)span);
		while (x < 0);
	}

	LinearRow row;
	row.dx = dx;
	row.canvasWidth = band.stripWidth;
	row.columnOffset[0] = band.stripBase;
	row.columnOffset[1] = (band.stripBase + band.stripWidth) % band.canvasWidth;
	row.firstLength = ((uint32)((uint32)band.stripWidth << 16) - (uint32)x) / dx + 1;
	if (row.firstLength > (uint32)band.width)
		row.firstLength = (uint32)band.width;

	row.secondLength = (uint32)band.width - row.firstLength;
	row.x = (int32)((uint32)x + (uint32)ftol32(sampleOffsetValue * 65536.0));

	byte *destination = band.destination;
	for (int32 r = 0; r < band.height; r++) {
		row.y = y;
		band.kernels->linear[band.level](row, band.canvas, band.canvasRowBytes, destination);
		destination += band.destinationRowBytes;
		y = (int32)((uint32)y + (uint32)dy);
	}

	return true;
}

} // End of namespace QuickTimeVr
