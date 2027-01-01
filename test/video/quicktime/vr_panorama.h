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

// The view of a panorama: the scales, the limits and constraints of the three releases against the
// numbers of the original engine for seven real panoramas, the way a set view is kept inside them,
// and the conversions between points and angles.

#include <cxxtest/TestSuite.h>

#include "common/array.h"
#include "common/str.h"

#include "test/video/quicktime/vr_panorama_baseline.h"

#include "video/quicktime/display.h"
#include "video/quicktime/vr/numerics.h"
#include "video/quicktime/vr/panorama.h"
#include "video/quicktime/vr/panorama_model.h"

namespace QuickTimeVrPanoramaTest {

using namespace QuickTimeVr;

const float kPi = 3.14159265f;

/**
 * A panorama as its file describes it, before the rules of the loader. Angles
 * are degrees.
 */
struct PanoramaFile {
	const char *name;
	int viewWidth;
	int viewHeight;
	float minTilt;
	float maxTilt;
	float minFov;
	float maxFov;
	float defaultPan;
	float defaultTilt;
	float defaultFov;
	uint32 imageWidth;
	uint32 imageHeight;
	uint16 framesAcross;
	uint16 framesDown;
	bool constrained;       // The sample has atoms that narrow the limits of the pan, the tilt and the field of view.
	float constraints[6];
};

const PanoramaFile kFiles[] = {
	{"qtvr_example", 172, 151,
		-47.56892013549805f, 47.56892013549805f, 14.270676612854004f, 95.1378402709961f,
		338.70001220703125f, -0.19999998807907104f, 53.277191162109375f,
		312, 896, 1, 4,
		false, {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}},
	{"QTVR1", 500, 300,
		-37.62696838378906f, 37.62696838378906f, 7.525393486022949f, 75.25393676757812f,
		0.0f, 0.0f, 60.203147888183594f,
		636, 2592, 1, 24,
		false, {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}},
	{"QTVR3", 366, 252,
		-25.089845657348633f, 25.089845657348633f, 5.017969131469727f, 50.179691314697266f,
		0.0f, 0.0f, 40.099998474121094f,
		372, 2496, 1, 12,
		true, {0.0f, 360.0f, -25.100000381469727f, 25.100000381469727f, 5.0f, 50.20000076293945f}},
	{"Sir_Real", 320, 240,
		-30.713836669921875f, 30.713836669921875f, 12.285534858703613f, 61.42767333984375f,
		90.59999084472656f, 2.9000000953674316f, 46.0f,
		472, 2496, 1, 12,
		false, {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}},
	{"Tropical_Paradise", 320, 240,
		-40.24238204956055f, 40.24238204956055f, 12.072714805603027f, 80.4847640991211f,
		0.0f, 0.0f, 75.0f,
		1500, 5568, 1, 48,
		false, {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}},
	{"jpi_interior_vr", 320, 240,
		-44.028289794921875f, 44.028289794921875f, 0.0f, 88.05659484863281f,
		12.59999942779541f, -3.0999996662139893f, 73.96752166748047f,
		768, 2496, 1, 24,
		false, {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}},
	{"interior", 160, 120,
		-38.146026611328125f, 38.146026611328125f, 0.0f, 76.29205322265625f,
		180.0f, 0.0f, 76.29205322265625f,
		192, 768, 1, 24,
		false, {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}}
};

QuickTime::Version versionOf(int release) {
	return release == 3 ? QuickTime::kVersion3_0 : release == 4 ? QuickTime::kVersion4_12 : QuickTime::kVersion5_02;
}

/**
 * The sample that the loader makes of a file: the angles in radians, the empty
 * ones given what the tilt allows.
 */
PanoramaSample makeSample(const PanoramaFile &file, QuickTime::Version version) {
	const bool folded = version >= QuickTime::kVersion5_02;
	PanoramaSample sample;
	float maxFov = file.maxFov;
	float minFov = file.minFov;
	float defaultFov = file.defaultFov;

	if (maxFov <= 0.0f)
		maxFov = (float)((double)file.maxTilt - (double)file.minTilt);

	if (minFov <= 0.0f)
		minFov = (float)((double)maxFov * (double)0.05f);

	if (defaultFov <= 0.0f)
		defaultFov = (float)((double)maxFov * (double)0.75f);

	sample.minPan = (float)degreesToRadiansExact(0.0, folded);
	sample.maxPan = (float)degreesToRadiansExact(360.0, folded);
	sample.minTilt = (float)degreesToRadiansExact((double)file.minTilt, folded);
	sample.maxTilt = (float)degreesToRadiansExact((double)file.maxTilt, folded);
	sample.minFieldOfView = (float)degreesToRadiansExact((double)minFov, folded);
	sample.maxFieldOfView = (float)degreesToRadiansExact((double)maxFov, folded);
	sample.defaultFieldOfView = (float)degreesToRadiansExact((double)defaultFov, folded);
	sample.defaultPan = (float)degreesToRadiansExact((double)file.defaultPan, folded);
	sample.defaultTilt = (float)degreesToRadiansExact((double)file.defaultTilt, folded);

	// The image is stored turned by a quarter: its width is the extent from the top to the bottom
	// of the scene.
	sample.scene.trackId = 3;
	sample.scene.imageWidth = file.imageWidth;
	sample.scene.imageHeight = file.imageHeight;
	sample.scene.tilesAcross = file.framesAcross;
	sample.scene.tilesDown = file.framesDown;
	sample.scene.tileWidth = (uint16)(file.imageWidth / file.framesAcross);
	sample.scene.tileHeight = (uint16)(file.imageHeight / file.framesDown);
	sample.scene.verticalLayout = true;

	if (file.constrained) {
		sample.constraintMask = 7;
		for (int i = 0; i < 3; i++) {
			sample.constraintMin[i] = (float)degreesToRadiansExact((double)file.constraints[i * 2], folded);
			sample.constraintMax[i] = (float)degreesToRadiansExact((double)file.constraints[i * 2 + 1], folded);
		}
	}

	return sample;
}

bool near(float value, float expected, float relative) {
	float scale = expected < 0.0f ? -expected : expected;

	if (scale < 1.0f)
		scale = 1.0f;

	float difference = value - expected;

	if (difference < 0.0f)
		difference = -difference;

	return difference <= scale * relative;
}

} // End of namespace QuickTimeVrPanoramaTest

class QuickTimeVrPanoramaTestSuite : public CxxTest::TestSuite {
public:
	// The scales of a view that is easy to work out by hand: a whole circle of 2000 pixels and a
	// scene of 800 pixels between tilts of half a radian.
	void testScalesOfASimplePanorama() {
		using namespace QuickTimeVrPanoramaTest;

		static const QuickTime::Version releases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

		for (uint i = 0; i < ARRAYSIZE(releases); i++) {
			QuickTime::Version version = releases[i];
			NodeData node;

			node.panorama.minPan = 0.0f;
			node.panorama.maxPan = 6.2831855f;
			node.panorama.minTilt = -0.5f;
			node.panorama.maxTilt = 0.5f;
			node.panorama.minFieldOfView = 0.1f;
			node.panorama.maxFieldOfView = 0.9f;
			node.panorama.defaultFieldOfView = 0.5f;
			node.panorama.scene.trackId = 1;
			node.panorama.scene.tileWidth = 400;
			node.panorama.scene.tileHeight = 100;
			node.panorama.scene.tilesAcross = 2;
			node.panorama.scene.tilesDown = 20;
			node.panorama.scene.imageWidth = 800;
			node.panorama.scene.imageHeight = 2000;

			PanoramaView view(version, node);

			view.setViewSize(320, 240);
			TS_ASSERT(view.setUp());

			const PanoramaModel *model = view.model();

			TS_ASSERT(model != nullptr);
			if (!model)
				return;

			// 2000 pixels for 2 pi, 799 for the tangents of plus and minus half a radian, the
			// middle of the scene half way
			TS_ASSERT(near(model->horizontalScale(), 2000.0f / 6.2831855f, 1e-5f));
			TS_ASSERT(near(model->verticalScale(), 799.0f / (2.0f * 0.5463025f), 1e-5f));
			TS_ASSERT(near(model->projectionHeight(), 799.0f, 1e-5f));
			TS_ASSERT(near(model->verticalOffset(), 399.5f, 1e-5f));
			TS_ASSERT(model->fullCircle());
			TS_ASSERT_EQUALS(model->projectionKind(), 2);
		}
	}

	// The numbers that the original engine gave for the real panoramas: the limits that a host
	// reads, the constraints, and the read backs of three views.
	void testRealPanoramasAgainstTheOriginal() {
		using namespace QuickTimeVrPanoramaTest;

		for (uint row = 0; row < ARRAYSIZE(kBaseline); row++) {
			const BaselineRow &expected = kBaseline[row];
			const PanoramaFile *file = nullptr;

			for (uint i = 0; i < ARRAYSIZE(kFiles); i++) {
				if (Common::String(kFiles[i].name) == expected.name)
					file = &kFiles[i];
			}

			TS_ASSERT(file != nullptr);
			if (!file)
				continue;

			QuickTime::Version version = versionOf(expected.release);
			const bool folded = version >= QuickTime::kVersion5_02;
			NodeData node;

			node.panorama = makeSample(*file, version);

			PanoramaView view(version, node);

			view.setViewSize(file->viewWidth, file->viewHeight);
			TS_ASSERT(view.setUp());

			ViewState first = view.viewState();

			TSM_ASSERT(expected.name, near(radiansToDegrees(first.pan, folded), expected.first[0], 1e-5f));
			TSM_ASSERT(expected.name, near(radiansToDegrees(first.tilt, folded), expected.first[1], 1e-5f));
			TSM_ASSERT(expected.name, near(radiansToDegrees(first.fieldOfView, folded), expected.first[2], 1e-5f));

			for (int kind = 0; kind < 3; kind++) {
				float minimum;
				float maximum;

				TS_ASSERT_EQUALS(view.getLimits((ViewKind)kind, minimum, maximum), (int32)kErrNone);
				TSM_ASSERT(expected.name, near(radiansToDegrees(minimum, folded), expected.limits[kind * 2], 1e-5f));
				TSM_ASSERT(expected.name, near(radiansToDegrees(maximum, folded), expected.limits[kind * 2 + 1], 1e-5f));

				TS_ASSERT_EQUALS(view.getConstraints((ViewKind)kind, minimum, maximum), (int32)kErrNone);
				TSM_ASSERT(expected.name, near(radiansToDegrees(minimum, folded), expected.constraints[kind * 2], 1e-5f));
				TSM_ASSERT(expected.name, near(radiansToDegrees(maximum, folded), expected.constraints[kind * 2 + 1], 1e-5f));
			}

			// The three views of the original run: the pan, the tilt and the field of view are set
			// one after the other; "-" leaves one alone
			static const float views[3][3] = {{45.0f, 5.0f, 35.0f}, {-1000.0f, -3.0f, -1000.0f}, {300.0f, 2.0f, 25.0f}};

			for (int v = 0; v < 3; v++) {
				int32 errors[3] = {0, 0, 0};

				if (views[v][0] > -999.0f)
					errors[0] = view.setPan(degreesToRadians(views[v][0], folded));

				if (views[v][1] > -999.0f)
					errors[1] = view.setTilt(degreesToRadians(views[v][1], folded));

				if (views[v][2] > -999.0f)
					errors[2] = view.setFieldOfView(degreesToRadians(views[v][2], folded));

				for (int i = 0; i < 3; i++)
					TSM_ASSERT_EQUALS(expected.name, errors[i], expected.errors[v * 3 + i]);

				ViewState state = view.viewState();

				TSM_ASSERT(expected.name, near(radiansToDegrees(state.pan, folded), expected.readBack[v * 3], 1e-5f));
				TSM_ASSERT(expected.name, near(radiansToDegrees(state.tilt, folded), expected.readBack[v * 3 + 1], 1e-5f));
				TSM_ASSERT(expected.name, near(radiansToDegrees(state.fieldOfView, folded), expected.readBack[v * 3 + 2], 1e-5f));
			}
		}
	}

	// A pan goes round the circle, a tilt that is too high stops at the limit and says so, and a
	// field of view takes the tilt that is left with it.
	void testSettersKeepTheViewInsideTheLimits() {
		using namespace QuickTimeVrPanoramaTest;

		QuickTime::Version version = QuickTime::kVersion4_12;
		NodeData node;

		node.panorama = makeSample(kFiles[1], version);

		PanoramaView view(version, node);

		view.setViewSize(kFiles[1].viewWidth, kFiles[1].viewHeight);
		TS_ASSERT(view.setUp());

		TS_ASSERT_EQUALS(view.setFieldOfView(1.0f), (int32)kErrNone);
		TS_ASSERT(near(view.viewState().fieldOfView, 1.0f, 1e-5f));

		// The pan wraps without a word
		TS_ASSERT_EQUALS(view.setPan(7.0f), (int32)kErrNone);
		TS_ASSERT(near(view.viewState().pan, 7.0f - 2.0f * kPi, 1e-4f));
		TS_ASSERT_EQUALS(view.setPan(-1.0f), (int32)kErrNone);
		TS_ASSERT(near(view.viewState().pan, 2.0f * kPi - 1.0f, 1e-4f));

		// The tilt that would show past the top is held at the highest that the field of view
		// allows
		TS_ASSERT_EQUALS(view.setTilt(1.2f), (int32)kErrConstrained);
		TS_ASSERT(view.viewState().tilt < 1.2f);
		TS_ASSERT(view.viewState().tilt > 0.0f);
		TS_ASSERT((view.constraintStatus() & kLimitTiltHigh) != 0);
		TS_ASSERT_EQUALS(view.setTilt(0.0f), (int32)kErrNone);
		TS_ASSERT((view.constraintStatus() & (kLimitTiltHigh | kLimitTiltLow)) == 0);

		// The field of view is held between its limits
		float minimum;
		float maximum;

		TS_ASSERT_EQUALS(view.getConstraints(kViewFieldOfView, minimum, maximum), (int32)kErrNone);
		TS_ASSERT_EQUALS(view.setFieldOfView(maximum + 0.5f), (int32)kErrConstrained);
		TS_ASSERT(near(view.viewState().fieldOfView, maximum, 1e-5f));
		TS_ASSERT_EQUALS(view.setFieldOfView(minimum * 0.5f), (int32)kErrConstrained);
		TS_ASSERT(near(view.viewState().fieldOfView, minimum, 1e-5f));
	}

	// Narrowing the constraints keeps the view in them, and they never leave the limits of the
	// node.
	void testConstraintsCanBeNarrowed() {
		using namespace QuickTimeVrPanoramaTest;

		QuickTime::Version version = QuickTime::kVersion3_0;
		NodeData node;

		node.panorama = makeSample(kFiles[1], version);

		PanoramaView view(version, node);

		view.setViewSize(kFiles[1].viewWidth, kFiles[1].viewHeight);
		TS_ASSERT(view.setUp());

		TS_ASSERT_EQUALS(view.setFieldOfView(0.5f), (int32)kErrNone);
		TS_ASSERT_EQUALS(view.setTilt(0.0f), (int32)kErrNone);
		TS_ASSERT_EQUALS(view.setConstraints(kViewTilt, -0.2f, 0.2f), (int32)kErrNone);

		float minimum;
		float maximum;

		TS_ASSERT_EQUALS(view.getConstraints(kViewTilt, minimum, maximum), (int32)kErrNone);
		TS_ASSERT(near(minimum, -0.2f, 1e-6f));
		TS_ASSERT(near(maximum, 0.2f, 1e-6f));
		TS_ASSERT_EQUALS(view.setTilt(0.4f), (int32)kErrConstrained);
		TS_ASSERT(view.viewState().tilt <= 0.2f);

		// A range wider than the node allows is cut
		TS_ASSERT_EQUALS(view.setConstraints(kViewTilt, -5.0f, 5.0f), (int32)kErrNone);
		TS_ASSERT_EQUALS(view.getConstraints(kViewTilt, minimum, maximum), (int32)kErrNone);
		TS_ASSERT(maximum < 1.0f);
		TS_ASSERT(minimum > -1.0f);

		// There is no such thing as a limit of the centre of a panorama
		TS_ASSERT_EQUALS(view.getLimits(kViewCenterH, minimum, maximum), (int32)kErrUnimplemented);
		TS_ASSERT_EQUALS(view.getConstraints(kViewCenterV, minimum, maximum), (int32)kErrUnimplemented);
		TS_ASSERT_EQUALS(view.setConstraints(kViewCenterH, 0.0f, 1.0f), (int32)kErrUnimplemented);
		TS_ASSERT_EQUALS(view.setViewCenter(1.0f, 1.0f), (int32)kErrUnimplemented);
	}

	// The wrap that a host asks for answers what a set would, and leaves the view where it is.
	void testWrapAndConstrainLeavesTheView() {
		using namespace QuickTimeVrPanoramaTest;

		QuickTime::Version version = QuickTime::kVersion4_12;
		NodeData node;

		node.panorama = makeSample(kFiles[3], version);

		PanoramaView view(version, node);

		view.setViewSize(kFiles[3].viewWidth, kFiles[3].viewHeight);
		TS_ASSERT(view.setUp());

		ViewState before = view.viewState();
		float result;

		TS_ASSERT_EQUALS(view.wrapAndConstrain(kViewPan, 8.0f, result), (int32)kErrNone);
		TS_ASSERT(near(result, 8.0f - 2.0f * kPi, 1e-4f));
		TS_ASSERT_EQUALS(view.wrapAndConstrain(kViewTilt, 2.0f, result), (int32)kErrConstrained);
		TS_ASSERT(result < 1.0f);
		TS_ASSERT_EQUALS(view.wrapAndConstrain(kViewCenterH, 2.0f, result), (int32)kErrUnimplemented);

		TS_ASSERT_EQUALS(view.viewState().pan, before.pan);
		TS_ASSERT_EQUALS(view.viewState().tilt, before.tilt);
		TS_ASSERT_EQUALS(view.viewState().fieldOfView, before.fieldOfView);
	}

	// Asking what a field of view would become is not harmless: one that is large pushes the tilt,
	// and putting the old one back does not undo it.
	void testWrapOfTheFieldOfViewPushesTheTilt() {
		using namespace QuickTimeVrPanoramaTest;

		QuickTime::Version version = QuickTime::kVersion4_12;
		NodeData node;

		node.panorama = makeSample(kFiles[1], version);

		PanoramaView view(version, node);

		view.setViewSize(kFiles[1].viewWidth, kFiles[1].viewHeight);
		TS_ASSERT(view.setUp());
		TS_ASSERT_EQUALS(view.setFieldOfView(0.3f), (int32)kErrNone);
		TS_ASSERT_EQUALS(view.setTilt(0.3f), (int32)kErrNone);

		float result;

		TS_ASSERT_EQUALS(view.wrapAndConstrain(kViewFieldOfView, 1.2f, result), (int32)kErrNone);
		TS_ASSERT(near(result, 1.2f, 1e-5f));
		TS_ASSERT(near(view.viewState().fieldOfView, 0.3f, 1e-5f));
		TS_ASSERT(view.viewState().tilt < 0.3f);
		TS_ASSERT(view.viewState().tilt > 0.0f);

		// A pan or a tilt that is asked about is put back as it was
		const float tilt = view.viewState().tilt;

		TS_ASSERT_EQUALS(view.wrapAndConstrain(kViewTilt, 0.0f, result), (int32)kErrNone);
		TS_ASSERT_EQUALS(view.viewState().tilt, tilt);
	}

	// What a caller sets before the view is set up is kept, and used in place of the defaults of
	// the node.
	void testAnglesSetBeforeTheViewIsSetUp() {
		using namespace QuickTimeVrPanoramaTest;

		QuickTime::Version version = QuickTime::kVersion3_0;
		NodeData node;

		node.panorama = makeSample(kFiles[1], version);

		PanoramaView view(version, node);

		TS_ASSERT(!view.isSetUp());
		TS_ASSERT_EQUALS(view.setPan(1.5f), (int32)kErrNone);
		TS_ASSERT_EQUALS(view.viewState().pan, 1.5f);

		float minimum;
		float maximum;

		// Until then the constraints are the limits that the node will set
		TS_ASSERT_EQUALS(view.getConstraints(kViewTilt, minimum, maximum), (int32)kErrNone);
		TS_ASSERT_EQUALS(minimum, node.panorama.minTilt);
		TS_ASSERT_EQUALS(maximum, node.panorama.maxTilt);

		TS_ASSERT(!view.setUp());
		view.setViewSize(kFiles[1].viewWidth, kFiles[1].viewHeight);
		TS_ASSERT(view.setUp());
		TS_ASSERT(near(view.viewState().pan, 1.5f, 1e-5f));
		TS_ASSERT_EQUALS(view.viewState().tilt, node.panorama.defaultTilt);
		TS_ASSERT(near(view.viewState().fieldOfView, node.panorama.defaultFieldOfView, 1e-5f));
	}

	// A point of the picture and the angles that it shows are each other's inverse, and the middle
	// of the picture is where the view looks.
	void testPointsAndAnglesAreInverses() {
		using namespace QuickTimeVrPanoramaTest;

		static const QuickTime::Version releases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

		for (uint i = 0; i < ARRAYSIZE(releases); i++) {
			QuickTime::Version version = releases[i];
			NodeData node;

			node.panorama = makeSample(kFiles[1], version);

			PanoramaView view(version, node);

			view.setViewSize(kFiles[1].viewWidth, kFiles[1].viewHeight);
			TS_ASSERT(view.setUp());
			view.setPan(1.0f);
			view.setTilt(0.1f);
			view.setFieldOfView(0.8f);

			float pan;
			float tilt;

			TS_ASSERT(view.pointToAngles(Common::Point(kFiles[1].viewWidth / 2, kFiles[1].viewHeight / 2), pan, tilt));
			TS_ASSERT(near(pan, 1.0f, 0.01f));
			TS_ASSERT(near(tilt, 0.1f, 0.02f));

			// The direction that the view looks at is in the middle of the picture
			Common::Point middle;

			TS_ASSERT(view.anglesToPoint(1.0f, 0.1f, middle));
			TS_ASSERT(middle.x >= kFiles[1].viewWidth / 2 - 1 && middle.x <= kFiles[1].viewWidth / 2 + 1);
			TS_ASSERT(middle.y >= kFiles[1].viewHeight / 2 - 1 && middle.y <= kFiles[1].viewHeight / 2 + 1);

			// A position in the unrolled panorama and its direction are each other's inverse; the
			// pan is the position over the scale of the pixels
			float x;
			float y;
			float backPan;
			float backTilt;

			TS_ASSERT(view.anglesToCoord(1.0f, 0.1f, x, y));
			TS_ASSERT(view.coordToAngles(x, y, backPan, backTilt));
			TS_ASSERT(near(backPan, 1.0f, 1e-5f));
			TS_ASSERT(near(backTilt, 0.1f, 1e-4f));
			TS_ASSERT(x > 0.0f);
			TS_ASSERT(y > 0.0f);

			Common::Point point(120, 90);

			TS_ASSERT(view.pointToAngles(point, pan, tilt));

			Common::Point back;

			TS_ASSERT(view.anglesToPoint(pan, tilt, back));
			TS_ASSERT(back.x >= point.x - 2 && back.x <= point.x + 2);
			TS_ASSERT(back.y >= point.y - 2 && back.y <= point.y + 2);
		}
	}

	// The correction is a property of the imaging mode; the static one is in force at once and the
	// motion one when the view draws.
	void testImagingProperties() {
		using namespace QuickTimeVrPanoramaTest;

		QuickTime::Version version = QuickTime::kVersion4_12;
		NodeData node;

		node.panorama = makeSample(kFiles[1], version);

		PanoramaView view(version, node);

		view.setViewSize(kFiles[1].viewWidth, kFiles[1].viewHeight);
		TS_ASSERT(view.setUp());
		TS_ASSERT_EQUALS(view.correction(), 2);
		TS_ASSERT_EQUALS(view.imagingQuality(kImagingStatic), 768u);
		TS_ASSERT_EQUALS(view.imagingQuality(kImagingMotion), 256u);

		view.setImaging(kImagingStatic, kPropertyCorrection, kCorrectionNone);
		TS_ASSERT_EQUALS(view.correction(), 0);
		view.setImaging(kImagingMotion, kPropertyCorrection, kCorrectionPartial);
		TS_ASSERT_EQUALS(view.correction(), 0);
		view.setImaging(kImagingAll, kPropertyQuality, 0x100);
		TS_ASSERT_EQUALS(view.imagingQuality(kImagingStatic), 0x100u);

		// 3.0 raises a low quality to 0x200; the later releases take it as it is
		QuickTime::Version older = QuickTime::kVersion3_0;
		PanoramaView first(older, node);

		first.setImaging(kImagingAll, kPropertyQuality, 0x100);
		TS_ASSERT_EQUALS(first.imagingQuality(kImagingMotion), 0x200u);
		first.setImaging(kImagingAll, kPropertyQuality, 0);
		TS_ASSERT_EQUALS(first.imagingQuality(kImagingMotion), 0u);
	}

	// The id of the hot spot under a point: a picture of four frames, each of one id, round the
	// circle, in the canvas of each generation.
	void testHotSpotUnderThePointer() {
		using namespace QuickTimeVrPanoramaTest;

		static const QuickTime::Version releases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12};

		for (uint i = 0; i < ARRAYSIZE(releases); i++) {
			QuickTime::Version version = releases[i];
			NodeData node;

			node.panorama = makeSample(kFiles[0], version);

			// The picture of the hot spots has the size of the scene; its four frames are one above
			// the other
			node.panorama.hotSpots.trackId = 4;
			node.panorama.hotSpots.firstSample = 0;
			node.panorama.hotSpots.imageWidth = 312;
			node.panorama.hotSpots.imageHeight = 896;
			node.panorama.hotSpots.tileWidth = 312;
			node.panorama.hotSpots.tileHeight = 224;
			node.panorama.hotSpots.tilesAcross = 1;
			node.panorama.hotSpots.tilesDown = 4;
			node.panorama.hotSpots.verticalLayout = true;

			// The scene needs a picture too, so that the view can be loaded; every tile of it is
			// the same
			node.panorama.scene.firstSample = 0;

			struct Decoder : public TileDecoder {
				bool decodeTile(uint32 trackId, uint32 sample, const Graphics::PixelFormat &format, Graphics::ManagedSurface &tile) override {
					int width = trackId == 4 ? 312 : 312;
					int height = 224;

					tile.create(width, height, format);
					if (format.bytesPerPixel == 1)
						tile.fillRect(Common::Rect(0, 0, width, height), sample + 1);
					else
						tile.fillRect(Common::Rect(0, 0, width, height), format.RGBToColor(100, 100, 100));

					return true;
				}
			} decoder;

			PanoramaView view(version, node);

			view.setViewSize(kFiles[0].viewWidth, kFiles[0].viewHeight);
			TS_ASSERT(view.load(decoder, QuickTime::DisplayModel::forDepth(32).frameFormat()));
			TS_ASSERT(view.isSetUp());

			// Looking at the middle of each quarter of the circle, the middle of the picture is on
			// the frame of that quarter
			static const float pans[4] = {0.3f, 1.9f, 3.4f, 5.0f};

			for (uint q = 0; q < 4; q++) {
				view.setPan(pans[q]);
				uint32 expected = (uint32)(pans[q] / (2.0f * kPi) * 4.0f) + 1;
				uint32 found = view.hotSpotAt(Common::Point(kFiles[0].viewWidth / 2, kFiles[0].viewHeight / 2));

				TS_ASSERT_EQUALS(found, expected);
			}

			// A point outside the picture is on no hot spot
			TS_ASSERT_EQUALS(view.hotSpotAt(Common::Point(-1, 5)), 0u);
			TS_ASSERT_EQUALS(view.hotSpotAt(Common::Point(5, kFiles[0].viewHeight)), 0u);
		}
	}
};
