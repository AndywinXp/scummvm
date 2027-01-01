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

// The view of an object: the grid of views, the angles of its cells, the times of its frames, the
// limits and constraints of the three releases against the numbers of the original engine for three
// real objects, the zoom and the nudges. Two tests replay what the original engine answered for
// random grids and for scripts of calls on the real objects and on copies of them with other grids,
// view states and settings, and compare it bit for bit through a digest.

#include <cxxtest/TestSuite.h>

#include "common/str.h"

#include "test/video/quicktime/vr_object_baseline.h"
#include "test/video/quicktime/vr_object_scripts.h"

#include "video/quicktime/vr/numerics.h"
#include "video/quicktime/vr/object.h"

namespace QuickTimeVrObjectTest {

using namespace QuickTimeVr;

/**
 * An object as its file describes it. Angles are degrees, and the tilt runs
 * from the lowest to the highest.
 */
struct ObjectFile {
	const char *name;
	int boxWidth;
	int boxHeight;
	uint32 columns;
	uint32 rows;
	uint32 viewDuration;
	float minPan;
	float maxPan;
	float defaultPan;
	float minTilt;
	float maxTilt;
	float defaultTilt;
	float minFov;
	float fov;
	float defaultFov;
	float centerX;
	float centerY;
	uint32 controls;
};

const ObjectFile kFiles[] = {
	{"skull", 320, 240, 16, 9, 120, 0.0f, 360.0f, 13.5f, -80.0f, 80.0f, -2.4000000953674316f, 8.0f, 64.0f, 64.0f, 160.0f, 120.0f, 69},
	{"chapel", 160, 120, 15, 5, 300, 0.0f, 360.0f, 180.0f, 0.0f, 90.0f, 45.0f, 22.5f, 360.0f, 360.0f, 0.0f, 0.0f, 69},
	{"The_Cube", 80, 80, 16, 16, 60, 0.0f, 360.0f, 351.0000305175781f, -360.0f, 0.0f, -32.90635681152344f, 8.0f, 64.0f, 64.0f, 40.0f, 40.0f, 95}
};

QuickTime::Version versionOf(int release) {
	return release == 3 ? QuickTime::kVersion3_0 : release == 4 ? QuickTime::kVersion4_12 : QuickTime::kVersion5_02;
}

float radians(float degrees, QuickTime::Version version) {
	return (float)degreesToRadiansExact((double)degrees, version >= QuickTime::kVersion5_02);
}

ObjectSample makeSample(const ObjectFile &file, QuickTime::Version version) {
	ObjectSample sample;

	sample.columns = file.columns;
	sample.rows = file.rows;
	sample.viewDuration = file.viewDuration;
	sample.minPan = radians(file.minPan, version);
	sample.maxPan = radians(file.maxPan, version);
	sample.defaultPan = radians(file.defaultPan, version);
	sample.minTilt = radians(file.minTilt, version);
	sample.maxTilt = radians(file.maxTilt, version);
	sample.defaultTilt = radians(file.defaultTilt, version);
	sample.minFieldOfView = radians(file.minFov, version);
	sample.fieldOfView = radians(file.fov, version);
	sample.defaultFieldOfView = radians(file.defaultFov, version);
	sample.defaultCenterX = file.centerX;
	sample.defaultCenterY = file.centerY;
	sample.controlSettings = file.controls;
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

/**
 * A small object: 4 columns round the whole circle, 3 rows from 0.6 down to
 * -0.6, a frame lasting 10 and two view states.
 */
ObjectSample makeGrid() {
	ObjectSample sample;

	sample.columns = 4;
	sample.rows = 3;
	sample.viewDuration = 10;
	sample.viewStateCount = 2;
	sample.minPan = 0.0f;
	sample.maxPan = 6.2831855f;
	sample.minTilt = -0.6f;
	sample.maxTilt = 0.6f;
	sample.defaultPan = 1.0f;
	sample.defaultTilt = 0.0f;
	sample.minFieldOfView = 0.2f;
	sample.fieldOfView = 1.0f;
	sample.defaultFieldOfView = 1.0f;
	sample.defaultCenterX = 160.0f;
	sample.defaultCenterY = 120.0f;
	sample.controlSettings = kWrapPan | kCanZoom | kTranslation;
	return sample;
}

uint32 bitsOf(float value) {
	uint32 bits;

	memcpy(&bits, &value, sizeof(bits));
	return bits;
}

float floatOfBits(uint32 bits) {
	float value;

	memcpy(&value, &bits, sizeof(value));
	return value;
}

uint32 parseHex(const Common::String &text) {
	uint32 value = 0;

	for (uint i = 0; i < text.size(); i++) {
		const char c = text[i];

		value = value * 16 + (uint32)(c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10);
	}

	return value;
}

int parseInt(const Common::String &text) {
	int value = 0;
	bool negative = false;

	for (uint i = 0; i < text.size(); i++) {
		if (text[i] == '-')
			negative = true;
		else
			value = value * 10 + (text[i] - '0');
	}

	return negative ? -value : value;
}

/** The digest of the lines that a run printed: FNV-1a over the bytes. */
uint64 digestOf(const Common::String &text) {
	uint64 hash = 0xCBF29CE484222325ull;

	for (uint i = 0; i < text.size(); i++) {
		hash ^= (byte)text[i];
		hash *= 0x100000001B3ull;
	}

	return hash;
}

/** The fields of a line of a script: the operation and up to three words. */
struct ScriptLine {
	char op;
	Common::String words[3];

	explicit ScriptLine(const Common::String &line) : op(line.empty() ? 0 : line[0]) {
		uint word = 0;

		for (uint i = 1; i < line.size() && word < 3; i++) {
			if (line[i] == ' ') {
				if (!words[word].empty())
					word++;
			} else {
				words[word] += line[i];
			}
		}
	}
};

/**
 * Runs a script of calls on an object view the way a host would and writes down
 * what the view answered, one line for each call, in the form that the original
 * engine was recorded in. The movie is not there: the view keeps the movie time,
 * and the matrix of the track is taken when it changes, as the original set it.
 */
class ScriptRunner {
public:
	ScriptRunner(QuickTime::Version version, const char *objectSample, const Common::Rect &box, int32 duration)
		: _releaseVersion(version), _box(box), _duration(duration),
				_version(version >= QuickTime::kVersion5_02 ? 5 : version >= QuickTime::kVersion4_12 ? 4 : 3),
		  _nudgeMode(kNudgeByInteraction), _translateOnMouseDown(false), _view(nullptr) {
		byte raw[88];

		for (int i = 0; i < 88; i++)
			raw[i] = (byte)((parseHex(Common::String(objectSample + i * 2, 1)) << 4) | parseHex(Common::String(objectSample + i * 2 + 1, 1)));

		const bool folded = version >= QuickTime::kVersion5_02;
		const byte *p = raw + 4;
		ObjectSample &sample = _node.object;

		sample.interface = readU16(p);
		sample.viewStateCount = readU16(p);

		const uint16 defaultViewState = readU16(p);
		const uint16 mouseDownViewState = readU16(p);

		sample.viewDuration = readU32(p);
		sample.columns = readU32(p) & 0xFFFF;
		sample.rows = readU32(p) & 0xFFFF;
		sample.mouseMotionScale = readF32(p);
		sample.minPan = degreesToRadians(readF32(p), folded);
		sample.maxPan = degreesToRadians(readF32(p), folded);
		sample.defaultPan = degreesToRadians(readF32(p), folded);
		sample.maxTilt = degreesToRadians(readF32(p), folded);
		sample.minTilt = degreesToRadians(readF32(p), folded);
		sample.defaultTilt = degreesToRadians(readF32(p), folded);
		sample.minFieldOfView = degreesToRadians(readF32(p), folded);
		sample.fieldOfView = degreesToRadians(readF32(p), folded);
		sample.defaultFieldOfView = degreesToRadians(readF32(p), folded);
		sample.defaultCenterX = readF32(p);
		sample.defaultCenterY = readF32(p);
		sample.viewRate = readF32(p);
		sample.frameRate = readF32(p);
		sample.animationSettings = readU32(p);
		sample.controlSettings = readU32(p);
		sample.defaultViewState = defaultViewState >= 1 && defaultViewState <= sample.viewStateCount ? defaultViewState : 1;
		sample.mouseDownViewState = mouseDownViewState >= 1 && mouseDownViewState <= sample.viewStateCount ? mouseDownViewState : sample.viewStateCount;
	}

	/** The lines that the script made the view write, one after the other. */
	Common::String run(const char *script) {
		ObjectView view(_releaseVersion, _node, 0);
		Common::String lines;
		QuickTime::Matrix lastMatrix;
		Common::Rect lastClip(0, 0, 0, 0);
		int index = 0;

		QuickTime::matrixIdentity(lastMatrix);
		view.setTrackBox(_box);
		view.resetToDefaults();
		_view = &view;

		Common::String text("start");
		Common::String line;
		const char *next = script;

		for (bool first = true;; first = false) {
			Common::String extra;
			int err = 0;

			if (!first) {
				line.clear();
				while (*next && *next != '\n')
					line += *next++;

				if (!*next && line.empty())
					break;

				if (*next)
					next++;

				text = line;
				err = apply(ScriptLine(line), extra);
			}

			ObjectFrame frame;

			view.frame(_box, frame);
			if (!QuickTime::matrixEqual(frame.matrix, lastMatrix)) {
				lastMatrix = frame.matrix;
				lastClip = frame.clip;
			}

			const ViewState state = view.viewState();
			float constraints[6];

			for (int kind = 0; kind < 3; kind++)
				view.getConstraints((ViewKind)kind, constraints[kind * 2], constraints[kind * 2 + 1]);

			int32 movieTime = view.movieTime();

			if (movieTime > _duration)
				movieTime = _duration;

			if (movieTime < 0)
				movieTime = 0;

			lines += Common::String::format("%d %s err=%d%s | pan=%08x tilt=%08x fov=%08x cx=%08x cy=%08x | vs=%u/%u/%u mt=%d | "
				"cons=%08x,%08x,%08x,%08x,%08x,%08x | m=%d,%d,%d,%d,%d,%d,%d,%d,%d clip=%d,%d,%d,%d\n", index++, text.c_str(), err, extra.c_str(),
				bitsOf(state.pan), bitsOf(state.tilt), bitsOf(state.fieldOfView), bitsOf(state.centerX), bitsOf(state.centerY), (uint)view.defaultViewState(),
				(uint)view.currentViewState(), (uint)view.mouseDownViewState(), (int)movieTime, bitsOf(constraints[0]), bitsOf(constraints[1]),
				bitsOf(constraints[2]), bitsOf(constraints[3]), bitsOf(constraints[4]), bitsOf(constraints[5]), (int)lastMatrix.m[0][0],
				(int)lastMatrix.m[0][1], (int)lastMatrix.m[0][2], (int)lastMatrix.m[1][0], (int)lastMatrix.m[1][1], (int)lastMatrix.m[1][2],
				(int)lastMatrix.m[2][0], (int)lastMatrix.m[2][1], (int)lastMatrix.m[2][2], lastClip.left, lastClip.top, lastClip.right, lastClip.bottom);
		}

		_view = nullptr;
		return lines;
	}

private:
	QuickTime::Version _releaseVersion;
	Common::Rect _box;
	int32 _duration;
	int _version;
	int _nudgeMode;
	bool _translateOnMouseDown;
	NodeData _node;
	ObjectView *_view;

	static uint16 readU16(const byte *&p) {
		const uint16 value = (uint16)((p[0] << 8) | p[1]);

		p += 2;
		return value;
	}

	static uint32 readU32(const byte *&p) {
		const uint32 value = ((uint32)p[0] << 24) | ((uint32)p[1] << 16) | ((uint32)p[2] << 8) | p[3];

		p += 4;
		return value;
	}

	static float readF32(const byte *&p) {
		return floatOfBits(readU32(p));
	}

	// The answer that a call of the interface of the original gave for what the view answered.
	int apply(const ScriptLine &line, Common::String &extra) {
		ObjectView &view = *_view;
		const Common::String &a = line.words[0];
		const Common::String &b = line.words[1];
		const Common::String &c = line.words[2];
		const bool folded = _releaseVersion >= QuickTime::kVersion5_02;

		switch (line.op) {
		case 'P':
			return view.setPan(floatOfBits(parseHex(a)));

		case 'T':
			return view.setTilt(floatOfBits(parseHex(a)));

		case 'F':
			return view.setFieldOfView(floatOfBits(parseHex(a)));

		case 'C':
			return view.setViewCenter(floatOfBits(parseHex(a)), floatOfBits(parseHex(b)));

		case 'K':
			return view.setConstraints((ViewKind)parseInt(a), floatOfBits(parseHex(b)), floatOfBits(parseHex(c)));

		case 'W': {
			float result = 0.0f;
			const int kind = parseInt(a);
			int err = _version >= 4 ? -30542 : -50;

			if (kind == 0 || kind == 1 || kind == 2 || kind == 4 || kind == 5)
				err = view.wrapAndConstrain((ViewKind)kind, floatOfBits(parseHex(b)), result);

			extra = Common::String::format(" out=%08x", bitsOf(result));
			return err;
		}

		case 'N':
		case 'I': {
			const double degrees = (double)(uint32)parseInt(a);
			const float direction = folded ? (float)(degrees * 0.017453292519943334) : (float)(degrees * 3.1415926535898 * 0.005555555555555556);

			if (line.op == 'N')
				return view.nudge(direction, 1.0f, kNudgeRotate, false, false);

			return view.nudge(direction, 1.0f, _nudgeMode, _translateOnMouseDown, false);
		}

		case 'M': {
			const int value = parseInt(a);

			if (value < 0 || value > 2)
				return -50;

			_nudgeMode = value;
			return _version >= 4 ? 0 : -50;
		}

		case 'L':
			_translateOnMouseDown = parseInt(a) != 0;
			return 0;

		case 'S':
			return view.setControlSetting(parseInt(a), parseInt(b) != 0);

		case 'A':
			return view.setAnimationSetting(parseInt(a), parseInt(b) != 0);

		case 'R': {
			const int err = parseInt(a) == 1 ? view.setFrameRate(floatOfBits(parseHex(b))) : view.setViewRate(floatOfBits(parseHex(b)));

			extra = Common::String::format(" rates=%08x,%08x", bitsOf(view.frameRate()), bitsOf(view.viewRate()));
			return err;
		}

		case 'V': {
			const int type = parseInt(a);
			const uint16 state = (uint16)parseInt(b);

			if (type == 0)
				return view.setDefaultViewState(state);

			if (type == 3)
				return view.setMouseDownViewState(state);

			if (type == 2) {
				view.setCurrentViewState(state);
				return 0;
			}

			return -50;
		}

		case 'Q':
			return view.setViewCurrentTime(parseInt(a));

		case 'Z':
			extra = Common::String::format(" vct=%d", (int)view.viewCurrentTime());
			return 0;

		case 'D':
			view.resetToDefaults();
			return 0;

		case 'G':
			extra = Common::String::format(" status=%x", (uint)view.constraintStatus());
			return 0;

		case 'X': {
			bool value = false;
			const int err = view.getControlSetting(parseInt(a), value);

			extra = Common::String::format(" value=%d", (int)value);
			return err;
		}

		case 'Y': {
			bool value = false;
			const int err = view.getAnimationSetting(parseInt(a), value);

			extra = Common::String::format(" value=%d", (int)value);
			return err;
		}

		default:
			return 0;
		}
	}
};

/**
 * A source of numbers that is the same everywhere: the objects of the recorded
 * scenarios are made from it.
 */
struct Generator {
	uint32 state;

	explicit Generator(uint32 seed) : state(seed ? seed : 1u) {}

	uint32 next() {
		state ^= state << 13;
		state ^= state >> 17;
		state ^= state << 5;
		return state;
	}

	double unit() { return (double)(next() >> 8) / 16777216.0; }
	double range(double low, double high) { return low + (high - low) * unit(); }
	int integer(int low, int high) { return low + (int)(next() % (uint32)(high - low + 1)); }
};

/**
 * Writes down what an object answers for random grids and angles, in the form
 * that the original engine was recorded in.
 */
Common::String runScenarios(QuickTime::Version version, uint32 seed, int scenarios) {
	Generator rng(seed);
	Common::String lines;

	for (int sc = 0; sc < scenarios; sc++) {
		NodeData node;
		ObjectSample &o = node.object;
		const int columns = rng.integer(1, 36);
		const int rows = rng.integer(1, 18);
		const int kind = rng.integer(0, 3);
		bool wrapPan;
		bool wrapTilt = false;

		o.columns = (uint32)columns;
		o.rows = (uint32)rows;
		if (kind == 0) {
			o.minPan = 0.0f;
			o.maxPan = (float)6.2831853;
			wrapPan = true;
		} else {
			o.minPan = (float)rng.range(-3.0, 1.0);
			o.maxPan = (float)(o.minPan + rng.range(0.5, 5.0));
			wrapPan = rng.integer(0, 5) == 0;
		}

		if (rng.integer(0, 3) == 0) {
			o.minTilt = (float)(-3.1415926);
			o.maxTilt = (float)3.1415926;
			wrapTilt = rng.integer(0, 1) != 0;
		} else if (rng.integer(0, 5) == 0) {
			o.minTilt = o.maxTilt = 0.0f;
		} else {
			o.minTilt = (float)rng.range(-1.6, 0.2);
			o.maxTilt = (float)(o.minTilt + rng.range(0.3, 1.6));
		}

		const float minFov = (float)rng.range(0.05, 0.5);
		const float maxFov = (float)rng.range(0.8, 3.0);
		const int32 viewDuration = rng.integer(1, 3) * 20;
		const int32 trackStart = rng.integer(0, 3) * 1000;
		const bool canZoom = rng.integer(0, 2) != 0;
		const bool translation = rng.integer(0, 1) != 0;

		o.minFieldOfView = minFov;
		o.fieldOfView = maxFov;
		o.defaultFieldOfView = maxFov;
		o.viewDuration = (uint32)viewDuration;
		o.controlSettings = (wrapPan ? kWrapPan : 0) | (wrapTilt ? kWrapTilt : 0) | (canZoom ? kCanZoom : 0) | (translation ? kTranslation : 0);

		float c[4] = {o.minPan, o.maxPan, o.minTilt, o.maxTilt};

		if (rng.integer(0, 2) == 0) {
			float a = (float)(o.minPan + (o.maxPan - o.minPan) * rng.range(0.0, 0.5));
			float b = (float)(o.minPan + (o.maxPan - o.minPan) * rng.range(0.5, 1.0));

			if (rng.integer(0, 3) == 0)
				SWAP(a, b);

			c[0] = a;
			c[1] = b;
		}

		if (rng.integer(0, 2) == 0 && o.maxTilt > o.minTilt) {
			float a = (float)(o.minTilt + (o.maxTilt - o.minTilt) * rng.range(0.0, 0.5));
			float b = (float)(o.minTilt + (o.maxTilt - o.minTilt) * rng.range(0.5, 1.0));

			if (rng.integer(0, 3) == 0)
				SWAP(a, b);

			c[2] = a;
			c[3] = b;
		}

		ObjectView view(version, node, trackStart);

		view.setConstraints(kViewPan, c[0], c[1]);
		view.setConstraints(kViewTilt, c[2], c[3]);

		lines += Common::String::format("sc%d cols=%d rows=%d pan=%08x,%08x tilt=%08x,%08x wrap=%d,%d vd=%d ts=%d c=%08x,%08x,%08x,%08x\n", sc, columns, rows,
			bitsOf(o.minPan), bitsOf(o.maxPan), bitsOf(o.minTilt), bitsOf(o.maxTilt), (int)wrapPan, (int)wrapTilt, viewDuration, trackStart, bitsOf(c[0]),
			bitsOf(c[1]), bitsOf(c[2]), bitsOf(c[3]));

		for (int i = 0; i < 24; i++) {
			float pan = (float)rng.range(-7.0, 9.0);
			float tilt = (float)rng.range(-4.5, 4.5);

			if (i < 8) {
				pan = (float)(o.minPan + (o.maxPan - o.minPan) * rng.unit());
				tilt = (float)(o.minTilt + (o.maxTilt - o.minTilt) * rng.unit());
			}

			// A value that is not a number or not finite, where the original does not loop on it
			if (!wrapPan && !wrapTilt && rng.integer(0, 5) == 0) {
				static const uint32 kNasty[] = {0x7FC00000u, 0xFFC00000u, 0x7F800000u, 0xFF800000u, 0x80000000u, 0x00000000u, 0x7F7FFFFFu};

				if (rng.integer(0, 1))
					pan = floatOfBits(kNasty[rng.integer(0, 6)]);

				if (rng.integer(0, 1))
					tilt = floatOfBits(kNasty[rng.integer(0, 6)]);
			}

			int row = -999;
			int column = -999;

			// The cell of an angle beyond the range of a 64-bit integer depends on the processor
			// that the original ran on
			if (!(ABS((double)pan) >= 1e12) && !(ABS((double)tilt) >= 1e12))
				view.anglesToIndex(pan, tilt, row, column);

			float p1 = pan;
			float t2 = tilt;
			const uint32 f1 = view.constrainAngles(&p1, nullptr);
			const uint32 f2 = view.constrainAngles(nullptr, &t2);
			float p3 = pan;
			float t3 = tilt;
			const uint32 f3 = view.constrainAngles(&p3, &t3);
			float wp;
			float wt;
			const int e1 = view.wrapAndConstrain(kViewPan, pan, wp);
			const int e2 = view.wrapAndConstrain(kViewTilt, tilt, wt);

			lines += Common::String::format("  a%d in=%08x,%08x idx=%d,%d cp=%08x/%u ct=%08x/%u both=%08x,%08x/%u wp=%08x/%d wt=%08x/%d\n", i, bitsOf(pan),
				bitsOf(tilt), row, column, bitsOf(p1), f1, bitsOf(t2), f2, bitsOf(p3), bitsOf(t3), f3, bitsOf(wp), e1, bitsOf(wt), e2);
		}

		for (int r = -1; r <= rows; r++) {
			for (int col = -1; col <= columns; col++) {
				if (rng.integer(0, 2) != 0 && r != -1 && col != -1 && r != rows && col != columns)
					continue;

				float pan;
				float tilt;

				view.indexToAngles(r, col, pan, tilt);
				lines += Common::String::format("  i%d,%d pan=%08x tilt=%08x t=%d\n", r, col, bitsOf(pan), bitsOf(tilt), (int)view.frameStartTime(r, col));
			}
		}

		for (int i = 0; i < 10; i++) {
			const int32 time = (int32)rng.integer(-50, viewDuration * columns * rows + 60);
			const int32 offset = rng.integer(0, 3) == 0 ? rng.integer(-30, 30) : 0;
			float pan;
			float tilt;

			view.timeToAngles(time, offset, pan, tilt);
			lines += Common::String::format("  t%d,%d pan=%08x tilt=%08x\n", (int)time, (int)offset, bitsOf(pan), bitsOf(tilt));
		}

		for (int i = 0; i < 10; i++) {
			static const uint32 kNastyFov[] = {0x7FC00000u, 0xFFC00000u, 0x7F800000u, 0xFF800000u, 0x00000000u};
			float fov = (float)rng.range(0.0, 3.4);

			if (i == 0)
				fov = minFov;

			if (i == 1)
				fov = maxFov;

			if (i >= 7)
				fov = floatOfBits(kNastyFov[rng.integer(0, 4)]);

			float out;
			const int status = view.wrapAndConstrain(kViewFieldOfView, fov, out);

			lines += Common::String::format("  f%d in=%08x out=%08x st=%d\n", i, bitsOf(fov), bitsOf(out), status);
		}

		for (int i = 0; c[0] <= c[1] && c[2] <= c[3] && i < 8; i++) {
			float pan = (float)(c[0] + (c[1] - c[0]) * rng.unit());
			float tilt = (float)(c[2] + (c[3] - c[2]) * rng.unit());
			float fov = (float)(minFov + (maxFov - minFov) * rng.unit());

			if (i == 0)
				fov = minFov;

			if (i == 1)
				fov = maxFov;

			if (i == 2) {
				pan = c[0];
				tilt = c[2];
			}

			if (i == 3) {
				pan = c[1];
				tilt = c[3];
			}

			view.setPan(pan);
			view.setTilt(tilt);
			view.setFieldOfView(fov);
			lines += Common::String::format("  s%d pan=%08x tilt=%08x fov=%08x status=%x\n", i, bitsOf(pan), bitsOf(tilt), bitsOf(fov),
				(uint)view.constraintStatus());
		}

		for (int i = 0; i < 6; i++) {
			const float fov = (float)rng.range(0.05, 3.2);
			const float reference = i == 0 ? maxFov : (float)rng.range(0.5, 3.2);
			const double ratio = view.zoomRatio(fov, reference);
			uint64 ratioBits;

			memcpy(&ratioBits, &ratio, sizeof(ratioBits));
			lines += Common::String::format("  z%d %08x%08x\n", i, (uint)(ratioBits >> 32), (uint)(ratioBits & 0xFFFFFFFFu));
		}
	}

	return lines;
}

} // End of namespace QuickTimeVrObjectTest

class QuickTimeVrObjectTestSuite : public CxxTest::TestSuite {
public:
	// The cell that an angle falls in, the angles of the middle of a cell and the time of its
	// frames.
	void testGridMapping() {
		using namespace QuickTimeVrObjectTest;

		QuickTime::Version version = QuickTime::kVersion3_0;
		NodeData node;

		node.object = makeGrid();

		ObjectView view(version, node, 1000);
		int row;
		int column;

		// A quarter of the circle for a column, the top of the tilt range for the first row
		view.anglesToIndex(0.1f, 0.5f, row, column);
		TS_ASSERT_EQUALS(row, 0);
		TS_ASSERT_EQUALS(column, 0);
		view.anglesToIndex(1.7f, 0.0f, row, column);
		TS_ASSERT_EQUALS(row, 1);
		TS_ASSERT_EQUALS(column, 1);
		view.anglesToIndex(6.0f, -0.55f, row, column);
		TS_ASSERT_EQUALS(row, 2);
		TS_ASSERT_EQUALS(column, 3);

		// The end of the ranges belongs to the last cell
		view.anglesToIndex(6.2831855f, -0.6f, row, column);
		TS_ASSERT_EQUALS(row, 2);
		TS_ASSERT_EQUALS(column, 3);

		// Every cell is found again from the angles that it is given
		for (int r = 0; r < 3; r++) {
			for (int c = 0; c < 4; c++) {
				float pan;
				float tilt;

				view.indexToAngles(r, c, pan, tilt);
				view.anglesToIndex(pan, tilt, row, column);
				TS_ASSERT_EQUALS(row, r);
				TS_ASSERT_EQUALS(column, c);
			}
		}

		// The views follow each other in the track, a row after the other, and the frames of a view
		// fill its duration
		TS_ASSERT_EQUALS(view.frameStartTime(0, 0), 1000);
		TS_ASSERT_EQUALS(view.frameStartTime(0, 3), 1030);
		TS_ASSERT_EQUALS(view.frameStartTime(2, 1), 1000 + (2 * 4 + 1) * 10);

		float pan;
		float tilt;

		view.timeToAngles(95, 0, pan, tilt);
		view.anglesToIndex(pan, tilt, row, column);
		TS_ASSERT_EQUALS(row, 2);
		TS_ASSERT_EQUALS(column, 1);
	}

	// The releases differ in the cell of a time that is before the track, and in a cell that is
	// outside the grid.
	void testCellsOutsideTheGrid() {
		using namespace QuickTimeVrObjectTest;

		NodeData node;

		node.object = makeGrid();

		QuickTime::Version old = QuickTime::kVersion4_12;
		QuickTime::Version newer = QuickTime::kVersion5_02;
		ObjectView first(old, node, 0);
		ObjectView second(newer, node, 0);

		// 4.1.2 takes the numbers as they are; 5.02 brings a cell inside the grid
		TS_ASSERT_EQUALS(first.frameStartTime(0, 6), 60);
		TS_ASSERT_EQUALS(first.frameStartTime(-1, 0), -40);
		TS_ASSERT_EQUALS(second.frameStartTime(0, 6), 30);
		TS_ASSERT_EQUALS(second.frameStartTime(-1, 0), 0);
		TS_ASSERT_EQUALS(second.frameStartTime(7, 7), 110);

		float pan;
		float tilt;
		float before;

		second.timeToAngles(-20, 0, pan, tilt);
		second.indexToAngles(0, 0, before, tilt);
		TS_ASSERT_EQUALS(pan, before);
	}

	// The numbers that the original engine gave for the real objects: the limits, the constraints,
	// the first picture and the three set views.
	void testRealObjectsAgainstTheOriginal() {
		using namespace QuickTimeVrObjectTest;

		for (uint row = 0; row < ARRAYSIZE(kBaseline); row++) {
			const BaselineRow &expected = kBaseline[row];
			const ObjectFile *file = nullptr;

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

			node.object = makeSample(*file, version);

			ObjectView view(version, node, 0);
			Common::Rect box(0, 0, file->boxWidth, file->boxHeight);

			view.setTrackBox(box);
			view.resetToDefaults();

			TSM_ASSERT(expected.name, near(radiansToDegrees(view.viewState().pan, folded), expected.first[0], 1e-5f));
			TSM_ASSERT(expected.name, near(radiansToDegrees(view.viewState().tilt, folded), expected.first[1], 1e-5f));
			TSM_ASSERT(expected.name, near(radiansToDegrees(view.viewState().fieldOfView, folded), expected.first[2], 1e-5f));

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

	// A pan that wraps goes round, one that does not stops at the end and says so, and the
	// constraints narrow what is allowed.
	void testConstraints() {
		using namespace QuickTimeVrObjectTest;

		QuickTime::Version version = QuickTime::kVersion4_12;
		NodeData node;

		node.object = makeGrid();

		ObjectView view(version, node, 0);

		view.resetToDefaults();
		TS_ASSERT_EQUALS(view.setPan(7.0f), (int32)kErrNone);
		TS_ASSERT(near(view.viewState().pan, 7.0f - 6.2831855f, 1e-4f));
		TS_ASSERT_EQUALS(view.setTilt(1.0f), (int32)kErrConstrained);
		TS_ASSERT_EQUALS(view.viewState().tilt, 0.6f);

		// A range inside the limits is taken, and the view goes inside it
		TS_ASSERT_EQUALS(view.setConstraints(kViewTilt, -0.2f, 0.2f), (int32)kErrNone);
		TS_ASSERT_EQUALS(view.viewState().tilt, 0.2f);
		TS_ASSERT_EQUALS(view.setTilt(-0.5f), (int32)kErrConstrained);
		TS_ASSERT_EQUALS(view.viewState().tilt, -0.2f);
		TS_ASSERT((view.constraintStatus() & 0x8) != 0);

		// One that is wider than the limits is cut to them
		TS_ASSERT_EQUALS(view.setConstraints(kViewTilt, -5.0f, 5.0f), (int32)kErrNone);

		float minimum;
		float maximum;

		TS_ASSERT_EQUALS(view.getConstraints(kViewTilt, minimum, maximum), (int32)kErrNone);
		TS_ASSERT_EQUALS(minimum, -0.6f);
		TS_ASSERT_EQUALS(maximum, 0.6f);

		// The field of view: a range the wrong way round is refused, one outside the limits is cut
		// and says so
		TS_ASSERT_EQUALS(view.setConstraints(kViewFieldOfView, 0.8f, 0.3f), (int32)kErrParam);
		TS_ASSERT_EQUALS(view.setFieldOfView(0.5f), (int32)kErrNone);
		TS_ASSERT_EQUALS(view.setConstraints(kViewFieldOfView, 0.1f, 0.6f), (int32)kErrOutOfRange);
		TS_ASSERT_EQUALS(view.getConstraints(kViewFieldOfView, minimum, maximum), (int32)kErrNone);
		TS_ASSERT_EQUALS(minimum, 0.2f);
		TS_ASSERT_EQUALS(maximum, 0.6f);
		TS_ASSERT_EQUALS(view.viewState().fieldOfView, 0.5f);
		TS_ASSERT_EQUALS(view.setConstraints(kViewFieldOfView, 0.2f, 0.4f), (int32)kErrConstrained);
		TS_ASSERT_EQUALS(view.viewState().fieldOfView, 0.4f);
		TS_ASSERT_EQUALS(view.setConstraints(kViewFieldOfView, 0.2f, 0.6f), (int32)kErrNone);

		// Asking what a value would become leaves the view as it is
		float result;

		TS_ASSERT_EQUALS(view.wrapAndConstrain(kViewFieldOfView, 0.9f, result), (int32)kErrConstrained);
		TS_ASSERT_EQUALS(result, 0.6f);
		TS_ASSERT_EQUALS(view.wrapAndConstrain(kViewPan, -1.0f, result), (int32)kErrNone);
		TS_ASSERT(near(result, 6.2831855f - 1.0f, 1e-4f));
		TS_ASSERT_EQUALS(view.wrapAndConstrain((ViewKind)7, 0.9f, result), (int32)kErrUnimplemented);
		TS_ASSERT_EQUALS(view.getLimits(kViewCenterH, minimum, maximum), (int32)kErrUnimplemented);
	}

	// The zoom is a matrix of the track about the middle of its box; the clip is the part of the
	// track that fills the box.
	void testZoomMatrixAndClip() {
		using namespace QuickTimeVrObjectTest;

		QuickTime::Version version = QuickTime::kVersion4_12;
		NodeData node;

		node.object = makeGrid();

		ObjectView view(version, node, 0);
		Common::Rect box(0, 0, 320, 240);

		view.setTrackBox(box);
		view.resetToDefaults();

		// Not zoomed, the track is where it was
		ObjectFrame frame;

		view.frame(box, frame);
		TS_ASSERT(frame.clip == box);
		TS_ASSERT_EQUALS(frame.matrix.m[0][0], 0x10000);
		TS_ASSERT_EQUALS(frame.matrix.m[1][1], 0x10000);
		TS_ASSERT_EQUALS(frame.matrix.m[2][0], 0);
		TS_ASSERT_EQUALS(frame.matrix.m[2][1], 0);

		// Half the field of view shows half of the track, twice as large
		TS_ASSERT_EQUALS(view.setFieldOfView(0.5f), (int32)kErrNone);
		view.frame(box, frame);
		TS_ASSERT(frame.clip == Common::Rect(80, 60, 240, 180));
		TS_ASSERT_EQUALS(frame.matrix.m[0][0], 0x20000);
		TS_ASSERT_EQUALS(frame.matrix.m[1][1], 0x20000);
		TS_ASSERT_EQUALS(frame.matrix.m[2][0], -160 * 65536);
		TS_ASSERT_EQUALS(frame.matrix.m[2][1], -120 * 65536);

		// The centre cannot go where the zoomed image would leave a gap at the edge of the box
		TS_ASSERT_EQUALS(view.setViewCenter(100.0f, 100.0f), (int32)kErrNone);
		TS_ASSERT_EQUALS(view.setViewCenter(1000.0f, 1000.0f), (int32)kErrConstrained);
		TS_ASSERT_EQUALS(view.viewState().centerX, 240.0f);
		TS_ASSERT_EQUALS(view.viewState().centerY, 180.0f);
		view.frame(box, frame);
		TS_ASSERT(frame.clip == Common::Rect(160, 120, 320, 240));

		// An object that cannot zoom or translate says so
		TS_ASSERT_EQUALS(view.setControlSetting(kControlCanZoom, false), (int32)kErrNone);
		TS_ASSERT_EQUALS(view.setFieldOfView(0.4f), (int32)kErrConstrained);
		TS_ASSERT_EQUALS(view.setControlSetting(kControlTranslation, false), (int32)kErrNone);
		TS_ASSERT_EQUALS(view.setViewCenter(100.0f, 100.0f), (int32)kErrConstrained);
		TS_ASSERT_EQUALS(view.setControlSetting(99, true), (int32)kErrSetting);
	}

	// The zoom of 5.02 is the ratio of the angles read as the 5.02 code reads them; the others use
	// the constants of their own.
	void testZoomRatioOfTheReleases() {
		using namespace QuickTimeVrObjectTest;

		NodeData node;

		node.object = makeGrid();

		QuickTime::Version old = QuickTime::kVersion3_0;
		QuickTime::Version newer = QuickTime::kVersion5_02;
		ObjectView first(old, node, 0);
		ObjectView second(newer, node, 0);

		TS_ASSERT_EQUALS(first.zoomRatio(1.0f, 1.0f), 1.0);
		TS_ASSERT(near((float)first.zoomRatio(0.5f, 1.0f), 2.0f, 1e-4f));
		TS_ASSERT(near((float)second.zoomRatio(0.5f, 1.0f), 2.0f, 1e-4f));
	}

	// A view state is one more grid of views in the track; the state that is shown starts after the
	// ones before it.
	void testViewStates() {
		using namespace QuickTimeVrObjectTest;

		QuickTime::Version version = QuickTime::kVersion4_12;
		NodeData node;

		node.object = makeGrid();

		ObjectView view(version, node, 500);
		Common::Rect box(0, 0, 320, 240);

		view.setTrackBox(box);
		view.resetToDefaults();

		ObjectFrame frame;

		view.frame(box, frame);
		TS_ASSERT_EQUALS(frame.duration, 10);
		TS_ASSERT_EQUALS(view.viewStateDuration(), 120);

		const QuickTime::TimeValue start = frame.start;

		view.setCurrentViewState(2);
		TS_ASSERT_EQUALS(view.currentViewState(), 2u);
		view.frame(box, frame);
		TS_ASSERT_EQUALS(frame.start, start + 120);

		// A state outside the ones that the object has is brought inside
		view.setCurrentViewState(9);
		TS_ASSERT_EQUALS(view.currentViewState(), 2u);
		view.setCurrentViewState(0);
		TS_ASSERT_EQUALS(view.currentViewState(), 1u);

		// A view that shows the default state goes with it when the default changes
		TS_ASSERT_EQUALS(view.setDefaultViewState(2), (int32)kErrNone);
		TS_ASSERT_EQUALS(view.defaultViewState(), 2u);
		TS_ASSERT_EQUALS(view.currentViewState(), 2u);
		TS_ASSERT_EQUALS(view.setMouseDownViewState(5), (int32)kErrViewState);
		TS_ASSERT_EQUALS(view.mouseDownViewState(), 2u);
		TS_ASSERT_EQUALS(view.setMouseDownViewState(0), (int32)kErrViewState);
		TS_ASSERT_EQUALS(view.mouseDownViewState(), 1u);
	}

	// The time inside the frames of a view is kept when the view moves to another cell, so that an
	// animation goes on.
	void testMovieTimeIsKeptAcrossCells() {
		using namespace QuickTimeVrObjectTest;

		QuickTime::Version version = QuickTime::kVersion4_12;
		NodeData node;

		node.object = makeGrid();

		ObjectView view(version, node, 0);

		view.resetToDefaults();

		const QuickTime::TimeValue start = view.viewStartTime();

		view.setMovieTime(start + 6);
		TS_ASSERT_EQUALS(view.setPan(3.5f), (int32)kErrNone);
		TS_ASSERT_EQUALS(view.movieTime(), view.viewStartTime() + 6);

		Common::Rect box(0, 0, 320, 240);
		ObjectFrame frame;

		view.frame(box, frame);
		TS_ASSERT_EQUALS(frame.movieTime, frame.start + 6);

		// A view that starts again at its first frame when it changes cell
		TS_ASSERT_EQUALS(view.setAnimationSetting(kAnimationStartFirstViewFrame, true), (int32)kErrNone);
		view.setMovieTime(view.viewStartTime() + 6);
		TS_ASSERT_EQUALS(view.setPan(0.2f), (int32)kErrNone);
		TS_ASSERT_EQUALS(view.movieTime(), view.viewStartTime());
	}

	// The time of the movie inside the view is read and set as the original did: the view first
	// goes to the cell that the time falls in.
	void testViewCurrentTime() {
		using namespace QuickTimeVrObjectTest;

		QuickTime::Version version = QuickTime::kVersion3_0;
		NodeData node;

		node.object = makeGrid();

		ObjectView view(version, node, 0);

		view.resetToDefaults();

		// The movie is moved by itself to the third frame of the view of row 2, column 3
		const QuickTime::TimeValue start = view.frameStartTime(2, 3);

		view.setMovieTime(start + 3);
		TS_ASSERT_EQUALS(view.viewCurrentTime(), 3);
		TS_ASSERT_EQUALS(view.currentRow(), 2);
		TS_ASSERT_EQUALS(view.currentColumn(), 3);
		TS_ASSERT_EQUALS(view.viewStartTime(), start);

		// The angles are the ones of the middle of that cell
		float pan;
		float tilt;

		view.indexToAngles(2, 3, pan, tilt);
		TS_ASSERT_EQUALS(view.viewState().pan, pan);
		TS_ASSERT_EQUALS(view.viewState().tilt, tilt);

		TS_ASSERT_EQUALS(view.setViewCurrentTime(7), (int32)kErrNone);
		TS_ASSERT_EQUALS(view.movieTime(), start + 7);
		TS_ASSERT_EQUALS(view.setViewCurrentTime(99), (int32)kErrOutOfRange);
		TS_ASSERT_EQUALS(view.movieTime(), start + 9);
		TS_ASSERT_EQUALS(view.setViewCurrentTime(-4), (int32)kErrOutOfRange);
		TS_ASSERT_EQUALS(view.movieTime(), start);
	}

	// A nudge moves the view by a cell, and the releases differ in what happens to the other axis.
	void testNudge() {
		using namespace QuickTimeVrObjectTest;

		NodeData node;

		node.object = makeGrid();

		QuickTime::Version old = QuickTime::kVersion3_0;
		QuickTime::Version newer = QuickTime::kVersion4_12;
		ObjectView first(old, node, 0);
		ObjectView second(newer, node, 0);

		first.resetToDefaults();
		second.resetToDefaults();
		first.setTilt(0.1f);
		second.setTilt(0.1f);

		const float tilt = second.viewState().tilt;

		// Towards the right or the left of the screen the object turns a column
		const int columnBefore = second.currentColumn();

		TS_ASSERT_EQUALS(second.nudge(3.1415927f, 1.0f, kNudgeRotate, false, false), (int32)kErrNone);
		TS_ASSERT_EQUALS(second.currentColumn(), (columnBefore + 1) % 4);

		// 4.1.2 leaves the tilt alone; 3.0 puts it on the middle of its row
		TS_ASSERT_EQUALS(second.viewState().tilt, tilt);
		TS_ASSERT_EQUALS(first.nudge(3.1415927f, 1.0f, kNudgeRotate, false, false), (int32)kErrNone);
		TS_ASSERT(first.viewState().tilt != tilt);

		// A step that goes past the end of the tilt does nothing and says so
		const int rowBefore = second.currentRow();

		TS_ASSERT_EQUALS(second.nudge(1.5707964f, 1.0f, kNudgeRotate, false, false), (int32)kErrNone);
		TS_ASSERT_EQUALS(second.currentRow(), rowBefore + 1);
		TS_ASSERT_EQUALS(second.nudge(1.5707964f, 1.0f, kNudgeRotate, false, false), (int32)kErrConstrained);
		TS_ASSERT_EQUALS(second.currentRow(), rowBefore + 1);

		// A nudge of the centre moves it by pixels; the mode that the interaction settings choose
		// is the one of the key or the setting
		Common::Rect box(0, 0, 320, 240);

		second.setTrackBox(box);
		second.setFieldOfView(0.5f);
		TS_ASSERT_EQUALS(second.nudge(0.0f, 5.0f, kNudgeTranslate, false, false), (int32)kErrNone);
		TS_ASSERT_EQUALS(second.nudge(0.0f, 5.0f, kNudgeByInteraction, true, false), (int32)kErrNone);
		TS_ASSERT_EQUALS(second.nudge(0.0f, 1.0f, 3, false, false), (int32)kErrParam);
	}

	void testSettingsByNumber() {
		using namespace QuickTimeVrObjectTest;

		QuickTime::Version version = QuickTime::kVersion3_0;
		NodeData node;

		node.object = makeGrid();

		ObjectView view(version, node, 0);
		bool value = false;

		TS_ASSERT_EQUALS(view.getControlSetting(kControlWrapPan, value), (int32)kErrNone);
		TS_ASSERT(value);
		TS_ASSERT_EQUALS(view.getControlSetting(kControlWrapTilt, value), (int32)kErrNone);
		TS_ASSERT(!value);
		TS_ASSERT_EQUALS(view.getControlSetting(kControlTranslation, value), (int32)kErrNone);
		TS_ASSERT(value);
		TS_ASSERT_EQUALS(view.getControlSetting(8, value), (int32)kErrSetting);
		TS_ASSERT_EQUALS(view.getAnimationSetting(kAnimationPalindromeViews, value), (int32)kErrNone);
		TS_ASSERT_EQUALS(view.getAnimationSetting(0x20, value), (int32)kErrSetting);
		TS_ASSERT_EQUALS(view.setAnimationSetting(kAnimationSyncViewToFrameRate, true), (int32)kErrNone);
		TS_ASSERT_EQUALS(view.getAnimationSetting(kAnimationSyncViewToFrameRate, value), (int32)kErrNone);
		TS_ASSERT(value);

		// A rate is a 16.16 number between plus and minus a hundred
		TS_ASSERT_EQUALS(view.setFrameRate(2.5f), (int32)kErrNone);
		TS_ASSERT_EQUALS(view.frameRate(), 2.5f);
		TS_ASSERT_EQUALS(view.setViewRate(250.0f), (int32)kErrOutOfRange);
		TS_ASSERT_EQUALS(view.viewRate(), 100.0f);
		TS_ASSERT_EQUALS(view.setViewRate(-250.0f), (int32)kErrOutOfRange);
		TS_ASSERT_EQUALS(view.viewRate(), -100.0f);
	}

	// Random grids, angles and fields of view: what the original engine answered for the same ones,
	// through a digest of the answers.
	void testRandomGridsAgainstTheOriginal() {
		using namespace QuickTimeVrObjectTest;

		for (uint i = 0; i < ARRAYSIZE(kScenarioRuns); i++) {
			for (int release = 3; release <= 5; release++) {
				QuickTime::Version version = versionOf(release);
				const Common::String lines = runScenarios(version, kScenarioRuns[i].seed, kScenarioRuns[i].scenarios);

				TSM_ASSERT_EQUALS(Common::String::format("seed %u, release %d", (uint)kScenarioRuns[i].seed, release).c_str(), digestOf(lines),
					kScenarioRuns[i].digests[release - 3]);
			}
		}
	}

	// Scripts of calls on the real objects and on copies of them with other grids, view states and
	// settings: what the original engine answered.
	void testScriptsAgainstTheOriginal() {
		using namespace QuickTimeVrObjectTest;

		for (uint i = 0; i < ARRAYSIZE(kScriptRuns); i++) {
			const ScriptRun &run = kScriptRuns[i];

			for (int release = 3; release <= 5; release++) {
				QuickTime::Version version = versionOf(release);
				ScriptRunner runner(version, run.objectSample, Common::Rect(run.box[0], run.box[1], run.box[2], run.box[3]), run.duration);
				const Common::String lines = runner.run(kScripts[run.script]);

				TSM_ASSERT_EQUALS(Common::String::format("%s, release %d", run.name, release).c_str(), digestOf(lines), run.digests[release - 3]);
			}
		}
	}
};
