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

// The arithmetic of the synthesizer keeps the order and the width of the operations of the
// original, so that no multiply is fused into the add that follows it.
#pragma STDC FP_CONTRACT OFF

#include "video/quicktime/modern/dls_voice_math.h"

namespace QuickTimeModern {

int32 dlsTruncate(double value) {
	if (!(value > -9223372036854775808.0 && value < 9223372036854775808.0))
		return 0;

	return (int32)(uint32)((uint64)(int64)value & 0xFFFFFFFFu);
}

double dlsCentsToRatio(double cents) {
	return pow(2.0, cents * 0.0008333333333333334);
}

double dlsLinearToDecibels(double linear) {
	// A number that is not a number is taken for silence too
	if (!(linear < 0.0 || linear > 0.0))
		return -1000.0;

	return log10(linear) * 20.0;
}

double dlsDecibelsToLinear(double decibels) {
	return pow(10.0, decibels * 0.05);
}

static double curveLinear(float value) {
	return value;
}

static double curveConcave(float value) {
	return (double)value * (double)value;
}

static double curveConvex(float value) {
	return pow((double)value, 2.0);
}

static double curveSwitch(float value) {
	if (value >= 0.5)
		return 1.0;

	return 0.0;
}

double dlsControllerTransform(float value, bool bipolar, bool invert, int curve) {
	if (invert)
		value = (float)(1.0 - value);

	float sign = 1.0f;

	if (bipolar) {
		double doubled = (double)value + (double)value - 1.0;

		if (!(doubled >= 0.0)) {
			sign = -1.0f;
			doubled = -doubled;
		}

		value = (float)doubled;
	}

	double curved;

	switch (curve) {
	case kDLSCurveLinear:
		curved = curveLinear(value);
		break;
	case kDLSCurveConcave:
		curved = curveConcave(value);
		break;
	case kDLSCurveConvex:
		curved = curveConvex(value);
		break;
	case kDLSCurveSwitch:
		curved = curveSwitch(value);
		break;
	default:
		curved = 0.0;
		break;
	}

	if (bipolar)
		return curved * sign;

	return curved;
}

double DLSByteController::evaluate(bool bipolar, bool invert, int curve) const {
	float scaled = (float)((double)value * 0.0078740157);

	return dlsControllerTransform(scaled, bipolar, invert, curve);
}

double DLSWordController::evaluate(bool bipolar, bool invert, int curve) const {
	int32 raw = (int32)(uint16)(((uint16)msb << 7) | lsb);
	float scaled = (float)((double)raw * 0.000061035156);

	return dlsControllerTransform(scaled, bipolar, invert, curve);
}

} // End of namespace QuickTimeModern
