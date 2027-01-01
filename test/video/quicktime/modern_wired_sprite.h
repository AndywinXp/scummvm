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

#include <cxxtest/TestSuite.h>

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_builder.h"
#include "test/video/quicktime/modern_sprite_support.h"
#include "test/video/quicktime/modern_wired_builder.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/sprite.h"
#include "video/quicktime/modern/wired_sprite_matrix.h"

// The actions that change a sprite and the variables of its track, the operands that ask about them, and
// the matrices that QuickTime 3.0 builds for the stretch of a sprite. Every expected number is worked out
// here by hand from the rules of the original, not read off the code. The tests that need a movie with a
// sprite track and the engine of the actions that runs it say so with a warning when the engine cannot
// find the track yet.

class QuickTimeModernWiredSpriteTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernWiredTest::Actions Actions;
	typedef QuickTimeModernWiredTest::Atom Atom;
	typedef QuickTimeModernWiredTest::Bytes Bytes;
	typedef QuickTimeModernSpriteTest::ImageSpec Image;
	typedef QuickTimeModern::SpriteMediaHandler Handler;

	enum Result {
		kOk = 0,
		kParamErr = -50,
		kMediaTypesDontMatch = -2018,
		kTrackNotInMovie = -2030,
		kInvalidSpriteIndex = -2067,
		kInvalidSpriteId = -2069,
		kCannotFind = -2101,
		kDuplicate = -2105
	};

	static const int32 kOne = 0x10000;

	static const uint kVersions = 3;

	static QuickTime::Version version(uint index) {
		static const QuickTime::Version versions[kVersions] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		return versions[index];
	}

	static Bytes matrixData(const QuickTime::Matrix &matrix) {
		Bytes bytes;
		for (uint i = 0; i < 9; i++) {
			const Bytes part = QuickTimeModernWiredTest::bytesBE32((uint32)matrix.m[i / 3][i % 3]);
			bytes = QuickTimeModernWiredTest::join(bytes, part);
		}

		return bytes;
	}

	static Bytes modeData(uint32 mode, uint16 red, uint16 green, uint16 blue) {
		Bytes bytes = QuickTimeModernWiredTest::bytesBE32(mode);
		bytes = QuickTimeModernWiredTest::join(bytes, QuickTimeModernWiredTest::bytesBE16(red));
		bytes = QuickTimeModernWiredTest::join(bytes, QuickTimeModernWiredTest::bytesBE16(green));
		return QuickTimeModernWiredTest::join(bytes, QuickTimeModernWiredTest::bytesBE16(blue));
	}

	static QuickTime::Matrix moved(int x, int y) {
		return QuickTimeModernSpriteTest::translation(x, y);
	}

	// One sprite of the key sample with the atoms that it holds
	static Bytes spriteAtom(int32 id, int image, int x, int y, int layer, const char *name) {
		using namespace QuickTimeModernSpriteTest;
		Common::Array<Bytes> parts;
		parts.push_back(leaf(1, 1, matrixBytes(moved(x, y))));
		parts.push_back(leaf(4, 1, bytes16(1)));
		parts.push_back(leaf(5, 1, bytes16(layer)));
		parts.push_back(leaf(100, 1, bytes16(image)));
		if (name) {
			Bytes text;
			text.push_back((byte)strlen(name));
			for (const char *c = name; *c; c++)
				text.push_back((byte)*c);

			parts.push_back(leaf(MKTAG('n', 'a', 'm', 'e'), 1, text));
		}

		return node(MKTAG('s', 'p', 'r', 't'), id, parts);
	}

	// The key sample of the tests: the sprite 1 shows the image 1 (20 by 20, its registration point at 0, 0) at 10, 10 in layer 1,
	// and the sprite 2, named "two", the image 2 (10 by 10, registered at 5, 5) at 40, 40 in layer 0, in front of it
	static Bytes keySample() {
		using namespace QuickTimeModernSpriteTest;
		Common::Array<Bytes> images;
		images.push_back(Image(20, 20, 255, 0, 0).atom());
		images.push_back(Image(10, 10, 0, 255, 0).registeredAt(5, 5).atom());

		Common::Array<Bytes> shared;
		shared.push_back(node(MKTAG('i', 'm', 'c', 't'), 1, images));

		Common::Array<Bytes> root;
		root.push_back(node(MKTAG('d', 'f', 'l', 't'), 1, shared));
		root.push_back(spriteAtom(1, 1, 10, 10, 1, nullptr));
		root.push_back(spriteAtom(2, 2, 40, 40, 0, "two"));
		return container(node(MKTAG('s', 'e', 'a', 'n'), 1, root));
	}

	// A movie of a sprite track made of the key sample (and a track that a fake handler plays, when asked), with the engine of the
	// actions, and the handler of the sprites at the first sample
	struct SpriteMovie {
		QuickTimeModernMovieTest::Rig rig;
		QuickTimeModern::ModernMovie *movie;
		QuickTimeModern::WiredEngine *engine;
		QuickTimeModern::ModernTrack *track;
		QuickTimeModern::ModernTrack *other;
		Handler *sprites;
		QuickTimeModern::WiredTarget target;

		explicit SpriteMovie(QuickTime::Version version, bool withOtherTrack = false) : rig(version), movie(nullptr), engine(nullptr), track(nullptr), other(nullptr),
				sprites(nullptr) {
			using namespace QuickTimeTestAtoms;
			const Bytes sample = keySample();

			TrackSpec spec;
			spec.id = 1;
			spec.mediaType = "sprt";
			spec.mediaTimeScale = 600;
			spec.mediaDuration = 600;
			spec.duration = 600;
			spec.width = 160;
			spec.height = 120;
			spec.descriptions.push_back(otherDescription("sprt", 0));
			spec.times.push_back(RunSpec(1, 600));
			spec.chunks.push_back(ChunkSpec(1, 1, 1));
			spec.sizes.push_back(sample.size());
			spec.offsets.push_back(8);

			Common::Array<TrackSpec> tracks;
			tracks.push_back(spec);
			if (withOtherTrack)
				tracks.push_back(QuickTimeModernMovieTest::fakeTrack(2, 600));

			movie = rig.openFile(join(atom("mdat", sample), moov(600, 600, tracks)));
			if (!movie)
				return;

			movie->enableWiredActions(true);
			engine = movie->wired();
			movie->setActive(true);
			movie->taskMovie(0);
			track = movie->trackAt(0);
			other = withOtherTrack ? movie->trackAt(1) : nullptr;
			sprites = track ? static_cast<Handler *>(track->handler()) : nullptr;
			target.track = track;
			target.objectId = 1;
		}

		QuickTimeModern::WiredContext context() { return QuickTimeModern::WiredContext(*engine, nullptr, target); }

		QuickTimeModern::WiredActionList list(const Actions &actions) {
			QuickTimeModern::WiredActionList result;
			result.container = &actions.container;
			return result;
		}

		// Whether the engine finds the track of an action: until the targets of the engine are written it does not
		bool ready() {
			if (!movie || !engine || !sprites)
				return false;

			Actions actions;
			QuickTimeModern::WiredContext c = context();
			return c.resolveTrack(list(actions), 0) == track;
		}

		QuickTime::ComponentResult run(Actions &actions, Atom action) {
			QuickTimeModern::WiredContext c = context();
			return engine->runAction(c, list(actions), action);
		}

		QuickTime::ComponentResult run(Actions &actions, Atom action, int32 spriteId) {
			target.objectId = spriteId;
			QuickTimeModern::WiredContext c = context();
			return engine->runAction(c, list(actions), action);
		}

		// An expression of one operand, whose parameters the test adds to the atom that is answered
		Atom operand(Actions &actions, int32 code, Atom &codeAtom) {
			Atom expression = actions.expression(0);
			Atom holder = actions.add(expression, "oprn", 0);
			codeAtom = actions.add(holder, (uint32)code, 1);
			return expression;
		}

		QuickTime::ComponentResult evaluate(int32 code, float &value, int32 parameter = 0, bool hasParameter = false) {
			Actions actions;
			Atom codeAtom = 0;
			Atom expression = operand(actions, code, codeAtom);
			if (hasParameter)
				actions.parameterLong(codeAtom, (uint32)parameter);

			QuickTimeModern::WiredContext c = context();
			return c.evaluate(list(actions), expression, value);
		}
	};

#define SPRITE_MOVIE(name, release) \
	SpriteMovie name(release); \
	if (!name.ready()) { \
		TS_WARN("the targets of the engine are not written: the test is skipped"); \
		return; \
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	// The matrices of the stretch of 3.0

	void test_the_scale_factors_of_two_points_are_one_and_the_length_of_the_edge() {
		// (0, 0) and (3, 4): the edge is 5 long (the root of 9 + 16), and with two points the first factor stays 1
		const QuickTime::Fixed geometry[5] = {2, 0, 0, 3 * kOne, 4 * kOne};
		QuickTime::Fixed factors[2];
		QuickTimeModern::wiredGeometryScaleFactors(geometry, factors);
		TS_ASSERT_EQUALS(factors[0], kOne);
		TS_ASSERT_EQUALS(factors[1], 5 * kOne);
	}

	void test_the_first_scale_factor_of_three_points_is_the_dot_product_over_the_length() {
		// (0, 0), (4, 0) and (0, 3): the edge is 4 long; the vector of the edge, (4, 0), with (0 - 3, 0 - 0) = (-3, 0) has the
		// product -12, and -12 / 4 is -3
		const QuickTime::Fixed geometry[7] = {3, 0, 0, 4 * kOne, 0, 0, 3 * kOne};
		QuickTime::Fixed factors[2];
		QuickTimeModern::wiredGeometryScaleFactors(geometry, factors);
		TS_ASSERT_EQUALS(factors[0], -3 * kOne);
		TS_ASSERT_EQUALS(factors[1], 4 * kOne);

		// no point, and one point, leave the two factors at 1
		const QuickTime::Fixed none[1] = {0};
		QuickTimeModern::wiredGeometryScaleFactors(none, factors);
		TS_ASSERT_EQUALS(factors[0], kOne);
		TS_ASSERT_EQUALS(factors[1], kOne);
	}

	void test_a_translation_matrix_holds_the_point_in_its_last_row() {
		const QuickTime::Fixed point[2] = {3 * kOne, -2 * kOne};
		QuickTime::Matrix matrix;
		QuickTimeModern::wiredTranslationMatrix(point, matrix);
		TS_ASSERT_EQUALS(matrix.m[0][0], kOne);
		TS_ASSERT_EQUALS(matrix.m[1][1], kOne);
		TS_ASSERT_EQUALS(matrix.m[0][1], 0);
		TS_ASSERT_EQUALS(matrix.m[1][0], 0);
		TS_ASSERT_EQUALS(matrix.m[0][2], 0);
		TS_ASSERT_EQUALS(matrix.m[1][2], 0);
		TS_ASSERT_EQUALS(matrix.m[2][0], 3 * kOne);
		TS_ASSERT_EQUALS(matrix.m[2][1], -2 * kOne);
		TS_ASSERT_EQUALS(matrix.m[2][2], 0x40000000);
	}

	void test_the_matrix_of_two_points_turns_and_scales_by_their_difference() {
		// (0, 0) and (4, 2) with the scale 2: a = (2 - 0) / 2 = 1, b = (0 - 4) / 2 = -2, c = (4 - 0) / 2 = 2, d = 1
		const QuickTime::Fixed points[4] = {0, 0, 4 * kOne, 2 * kOne};
		QuickTime::Matrix matrix;
		QuickTimeModern::wiredScaleMatrixFromPointPair(points, matrix, 2 * kOne);
		TS_ASSERT_EQUALS(matrix.m[0][0], kOne);
		TS_ASSERT_EQUALS(matrix.m[0][1], -2 * kOne);
		TS_ASSERT_EQUALS(matrix.m[1][0], 2 * kOne);
		TS_ASSERT_EQUALS(matrix.m[1][1], kOne);
		TS_ASSERT_EQUALS(matrix.m[2][0], 0);
		TS_ASSERT_EQUALS(matrix.m[2][1], 0);
		TS_ASSERT_EQUALS(matrix.m[2][2], 0x40000000);
	}

	void test_the_matrix_of_three_points_is_made_of_their_two_edges() {
		// (0, 0), (4, 0) and (0, 4) with the scales -4 and 4 (what the three points give): the turn by a quarter
		const QuickTime::Fixed points[6] = {0, 0, 4 * kOne, 0, 0, 4 * kOne};
		QuickTime::Matrix matrix;
		QuickTimeModern::wiredAffineMatrixFromThreePoints(points, matrix, -4 * kOne, 4 * kOne);
		TS_ASSERT_EQUALS(matrix.m[0][0], 0);
		TS_ASSERT_EQUALS(matrix.m[0][1], -kOne);
		TS_ASSERT_EQUALS(matrix.m[1][0], kOne);
		TS_ASSERT_EQUALS(matrix.m[1][1], 0);
	}

	void test_four_points_of_a_rectangle_make_a_matrix_with_no_perspective() {
		// (0, 0), (3, 0), (3, 2), (0, 2): the differences are dx0 = 3, dy0 = 2, dy1 = 2, dy2 = 0, dx1 = 0, dx2 = 3. The first
		// perspective is 0 / -2 and the second 0 / -3, both 0; the matrix has (p7 - p1) / 1 = 2 in its first row and (p2 - p0) / 1 = 3 in the second
		const QuickTime::Fixed points[8] = {0, 0, 3 * kOne, 0, 3 * kOne, 2 * kOne, 0, 2 * kOne};
		QuickTime::Matrix matrix;
		QuickTimeModern::wiredPerspectiveMatrixFromFourPoints(points, matrix, kOne, kOne);
		TS_ASSERT_EQUALS(matrix.m[0][0], 0);
		TS_ASSERT_EQUALS(matrix.m[0][1], 2 * kOne);
		TS_ASSERT_EQUALS(matrix.m[0][2], 0);
		TS_ASSERT_EQUALS(matrix.m[1][0], 3 * kOne);
		TS_ASSERT_EQUALS(matrix.m[1][1], 0);
		TS_ASSERT_EQUALS(matrix.m[1][2], 0);
		TS_ASSERT_EQUALS(matrix.m[2][0], 0);
		TS_ASSERT_EQUALS(matrix.m[2][1], 0);
		TS_ASSERT_EQUALS(matrix.m[2][2], 0x40000000);
	}

	void test_a_shape_of_one_point_gives_the_move_from_the_one_point_to_the_other() {
		// the inverse of the move by (10, 20), and then the move by (13, 18): the move by (3, -2)
		const QuickTime::Fixed source[3] = {1, 10 * kOne, 20 * kOne};
		const QuickTime::Fixed target[3] = {1, 13 * kOne, 18 * kOne};
		QuickTime::Matrix matrix;
		QuickTimeModern::wiredMatrixFromGeometry(source, target, matrix);
		TS_ASSERT(QuickTime::matrixEqual(matrix, moved(3, -2)));
	}

	void test_a_shape_of_no_point_is_the_identity() {
		const QuickTime::Fixed none[1] = {0};
		QuickTime::Matrix matrix = moved(5, 5);
		QuickTimeModern::wiredMatrixFromGeometry(none, none, matrix);
		TS_ASSERT_EQUALS(QuickTime::matrixType(matrix), QuickTime::kMatrixIdentity);
	}

	void test_a_rotation_by_a_quarter_turn_swaps_the_columns() {
		// 90 degrees are 0x19220 radians: the sine is 1 and the cosine 0, so the row (1, 0) becomes (0, 1), and (0, 1) becomes (-1, 0)
		QuickTime::Matrix matrix;
		QuickTime::matrixIdentity(matrix);
		QuickTimeModern::wiredRotateMatrix(matrix, 90 * kOne);
		TS_ASSERT_EQUALS(matrix.m[0][0], 0);
		TS_ASSERT_EQUALS(matrix.m[0][1], kOne);
		TS_ASSERT_EQUALS(matrix.m[1][0], -kOne);
		TS_ASSERT_EQUALS(matrix.m[1][1], 0);
		TS_ASSERT_EQUALS(matrix.m[2][0], 0);
		TS_ASSERT_EQUALS(matrix.m[2][1], 0);
		TS_ASSERT_EQUALS(matrix.m[2][2], 0x40000000);

		// a full turn and a turn of 0 leave a matrix as it was: 360 degrees count as 0
		QuickTime::matrixIdentity(matrix);
		QuickTimeModern::wiredRotateMatrix(matrix, 360 * kOne);
		TS_ASSERT_EQUALS(QuickTime::matrixType(matrix), QuickTime::kMatrixIdentity);
	}

	// The variables and the sprites of the handler

	void test_a_variable_is_a_number_that_the_handler_keeps() {
		for (uint i = 0; i < kVersions; i++) {
			Common::Array<Bytes> samples;
			samples.push_back(keySample());
			Common::Array<uint32> keys;
			keys.push_back(0);
			QuickTimeModernSpriteTest::HandlerRig rig(version(i), samples, keys);
			rig.task(0);

			float value = 9;
			// no variable was ever set: any number asked is 0, and no error
			TS_ASSERT_EQUALS(rig.handler->actionVariable(5, value), kOk);
			TS_ASSERT_EQUALS(value, 0.0f);

			TS_ASSERT_EQUALS(rig.handler->setActionVariable(5, 2.5f), kOk);
			TS_ASSERT_EQUALS(rig.handler->actionVariable(5, value), kOk);
			TS_ASSERT_EQUALS(value, 2.5f);

			// once one is set, a number that was not set is an error and reads 0
			value = 9;
			TS_ASSERT_EQUALS(rig.handler->actionVariable(6, value), kCannotFind);
			TS_ASSERT_EQUALS(value, 0.0f);

			// the number 0 is not a variable
			TS_ASSERT_EQUALS(rig.handler->actionVariable(0, value), kParamErr);
			TS_ASSERT_EQUALS(rig.handler->setActionVariable(0, 1.0f), kParamErr);
		}
	}

	void test_a_variable_as_a_text_is_the_text_or_the_number_as_the_actions_write_it() {
		Common::Array<Bytes> samples;
		samples.push_back(keySample());
		Common::Array<uint32> keys;
		keys.push_back(0);

		// 4.1.2 writes a whole number as an integer and the others with three decimals; 3.0 writes three decimals always
		QuickTimeModernSpriteTest::HandlerRig old(QuickTime::kVersion3_0, samples, keys);
		old.task(0);
		old.handler->setActionVariable(1, 7.0f);
		bool isText = true;
		Common::String text;
		TS_ASSERT_EQUALS(old.handler->actionVariableText(1, isText, text), kOk);
		TS_ASSERT(!isText);
		TS_ASSERT_EQUALS(text, "7.000");

		QuickTimeModernSpriteTest::HandlerRig rig(QuickTime::kVersion4_12, samples, keys);
		rig.task(0);
		TS_ASSERT_EQUALS(rig.handler->actionVariableText(1, isText, text), kCannotFind);
		rig.handler->setActionVariable(1, 7.0f);
		rig.handler->setActionVariable(2, 2.5f);
		TS_ASSERT_EQUALS(rig.handler->actionVariableText(1, isText, text), kOk);
		TS_ASSERT_EQUALS(text, "7");
		TS_ASSERT_EQUALS(rig.handler->actionVariableText(2, isText, text), kOk);
		TS_ASSERT_EQUALS(text, "2.500");

		// a text replaces the number, is a text, and as a number is what atof makes of it
		TS_ASSERT_EQUALS(rig.handler->setActionVariableToText(1, "12abc"), kOk);
		TS_ASSERT_EQUALS(rig.handler->actionVariableText(1, isText, text), kOk);
		TS_ASSERT(isText);
		TS_ASSERT_EQUALS(text, "12abc");
		float value = 0;
		TS_ASSERT_EQUALS(rig.handler->actionVariable(1, value), kOk);
		TS_ASSERT_EQUALS(value, 12.0f);

		// and a number replaces the text
		rig.handler->setActionVariable(1, 3.0f);
		TS_ASSERT_EQUALS(rig.handler->actionVariableText(1, isText, text), kOk);
		TS_ASSERT(!isText);
		TS_ASSERT_EQUALS(rig.handler->setActionVariableToText(0, "x"), kParamErr);
		TS_ASSERT_EQUALS(rig.handler->actionVariableText(0, isText, text), kParamErr);
	}

	void test_a_new_sprite_takes_the_number_after_the_sprites_when_it_has_none() {
		Common::Array<Bytes> samples;
		samples.push_back(keySample());
		Common::Array<uint32> keys;
		keys.push_back(0);
		QuickTimeModernSpriteTest::HandlerRig rig(QuickTime::kVersion4_12, samples, keys);
		rig.task(0);
		TS_ASSERT_EQUALS(rig.handler->spriteCount(), 2u);

		Handler::NewSprite sprite;
		sprite.imageIndex = 2;
		sprite.matrix = moved(60, 70);
		sprite.visible = 1;
		sprite.layer = 3;
		sprite.mode.mode = 64;
		sprite.mode.opColor[0] = 0x1111;
		sprite.mode.opColor[1] = 0x2222;
		sprite.mode.opColor[2] = 0x3333;
		sprite.actionHandlerId = 2;

		// the track has the sprites 1 and 2: the new one is the third, and its number is 3
		TS_ASSERT_EQUALS(rig.handler->newSprite(sprite), kOk);
		TS_ASSERT_EQUALS(rig.handler->spriteCount(), 3u);
		TS_ASSERT_EQUALS(rig.handler->spriteIdAt(2), 3);

		QuickTime::Matrix matrix;
		TS_ASSERT_EQUALS(rig.handler->spriteMatrix(3, matrix), kOk);
		TS_ASSERT(QuickTime::matrixEqual(matrix, moved(60, 70)));
		int16 image = 0;
		int16 layer = 0;
		bool visible = false;
		QuickTimeModern::GraphicsMode mode;
		TS_ASSERT_EQUALS(rig.handler->spriteImageIndex(3, image), kOk);
		TS_ASSERT_EQUALS(image, 2);
		TS_ASSERT_EQUALS(rig.handler->spriteLayer(3, layer), kOk);
		TS_ASSERT_EQUALS(layer, 3);
		TS_ASSERT_EQUALS(rig.handler->spriteVisible(3, visible), kOk);
		TS_ASSERT(visible);
		TS_ASSERT_EQUALS(rig.handler->spriteGraphicsMode(3, mode), kOk);
		TS_ASSERT_EQUALS(mode.mode, 64);
		TS_ASSERT_EQUALS(mode.opColor[0], 0x1111);
		TS_ASSERT_EQUALS(mode.opColor[1], 0x2222);
		TS_ASSERT_EQUALS(mode.opColor[2], 0x3333);
		int32 handlerId = 0;
		TS_ASSERT_EQUALS(rig.handler->spriteActionHandler(3, handlerId), kOk);
		TS_ASSERT_EQUALS(handlerId, 2);

		// it shows the image 2, which is 10 by 10
		int16 width = 0;
		int16 height = 0;
		TS_ASSERT_EQUALS(rig.handler->spriteImageSize(3, width, height), kOk);
		TS_ASSERT_EQUALS(width, 10);
		TS_ASSERT_EQUALS(height, 10);
	}

	void test_a_new_sprite_with_a_number_that_a_sprite_has_is_refused() {
		Common::Array<Bytes> samples;
		samples.push_back(keySample());
		Common::Array<uint32> keys;
		keys.push_back(0);
		QuickTimeModernSpriteTest::HandlerRig rig(QuickTime::kVersion4_12, samples, keys);
		rig.task(0);

		Handler::NewSprite sprite;
		sprite.spriteId = 2;
		TS_ASSERT_EQUALS(rig.handler->newSprite(sprite), kDuplicate);
		TS_ASSERT_EQUALS(rig.handler->spriteCount(), 2u);

		sprite.spriteId = 8;
		TS_ASSERT_EQUALS(rig.handler->newSprite(sprite), kOk);
		TS_ASSERT_EQUALS(rig.handler->spriteIdAt(2), 8);
	}

	void test_a_new_sprite_that_asks_for_a_number_finds_it_taken_and_does_not_wait_for_ever() {
		// Three sprites with the numbers 1, 2 and 4... the next number, count + 1, is the 3: free. With the sprites 2 and 3 (two
		// sprites) the next number is 3, which is taken, and the original asks again for ever; here the answer is the error of a taken number
		using namespace QuickTimeModernSpriteTest;
		Common::Array<Bytes> root;
		Common::Array<Bytes> images;
		images.push_back(Image(20, 20, 255, 0, 0).atom());
		Common::Array<Bytes> shared;
		shared.push_back(node(MKTAG('i', 'm', 'c', 't'), 1, images));
		root.push_back(node(MKTAG('d', 'f', 'l', 't'), 1, shared));
		root.push_back(spriteAtom(2, 1, 0, 0, 0, nullptr));
		root.push_back(spriteAtom(3, 1, 0, 0, 0, nullptr));

		Common::Array<Bytes> samples;
		samples.push_back(container(node(MKTAG('s', 'e', 'a', 'n'), 1, root)));
		Common::Array<uint32> keys;
		keys.push_back(0);
		HandlerRig rig(QuickTime::kVersion4_12, samples, keys);
		rig.task(0);
		TS_ASSERT_EQUALS(rig.handler->spriteCount(), 2u);

		Handler::NewSprite sprite;
		TS_ASSERT_EQUALS(rig.handler->newSprite(sprite), kDuplicate);
		TS_ASSERT_EQUALS(rig.handler->spriteCount(), 2u);
	}

	void test_a_sprite_that_is_taken_out_is_no_longer_there() {
		Common::Array<Bytes> samples;
		samples.push_back(keySample());
		Common::Array<uint32> keys;
		keys.push_back(0);
		QuickTimeModernSpriteTest::HandlerRig rig(QuickTime::kVersion4_12, samples, keys);
		rig.task(0);

		TS_ASSERT_EQUALS(rig.handler->disposeSprite(1), kOk);
		TS_ASSERT_EQUALS(rig.handler->spriteCount(), 1u);
		TS_ASSERT_EQUALS(rig.handler->spriteIdAt(0), 2);
		bool visible = false;
		TS_ASSERT_EQUALS(rig.handler->spriteVisible(1, visible), kInvalidSpriteId);
		TS_ASSERT_EQUALS(rig.handler->disposeSprite(1), kInvalidSpriteIndex);
		TS_ASSERT_EQUALS(rig.handler->disposeSprite(0), kInvalidSpriteIndex);
	}

	void test_the_visibility_keeps_the_low_byte_of_what_was_set() {
		Common::Array<Bytes> samples;
		samples.push_back(keySample());
		Common::Array<uint32> keys;
		keys.push_back(0);
		QuickTimeModernSpriteTest::HandlerRig rig(QuickTime::kVersion3_0, samples, keys);
		rig.task(0);

		byte visible = 0;
		bool shown = false;
		TS_ASSERT_EQUALS(rig.handler->spriteVisibleByte(1, visible), kOk);
		TS_ASSERT_EQUALS(visible, 1);

		// 0x0102 has the low byte 2: it is shown, and reads 2
		TS_ASSERT_EQUALS(rig.handler->setSpriteVisibleValue(1, 0x0102), kOk);
		TS_ASSERT_EQUALS(rig.handler->spriteVisibleByte(1, visible), kOk);
		TS_ASSERT_EQUALS(visible, 2);
		TS_ASSERT_EQUALS(rig.handler->spriteVisible(1, shown), kOk);
		TS_ASSERT(shown);

		// 0x0100 has the low byte 0: it is not shown
		TS_ASSERT_EQUALS(rig.handler->setSpriteVisibleValue(1, 0x0100), kOk);
		TS_ASSERT_EQUALS(rig.handler->spriteVisibleByte(1, visible), kOk);
		TS_ASSERT_EQUALS(visible, 0);
		TS_ASSERT_EQUALS(rig.handler->spriteVisible(1, shown), kOk);
		TS_ASSERT(!shown);
		TS_ASSERT_EQUALS(rig.handler->spriteVisibleByte(9, visible), kInvalidSpriteId);
	}

	void test_the_size_of_the_image_of_a_sprite_is_that_of_its_description() {
		Common::Array<Bytes> samples;
		samples.push_back(keySample());
		Common::Array<uint32> keys;
		keys.push_back(0);
		QuickTimeModernSpriteTest::HandlerRig rig(QuickTime::kVersion3_0, samples, keys);
		rig.task(0);

		int16 width = 0;
		int16 height = 0;
		TS_ASSERT_EQUALS(rig.handler->spriteImageSize(1, width, height), kOk);
		TS_ASSERT_EQUALS(width, 20);
		TS_ASSERT_EQUALS(height, 20);
		TS_ASSERT_EQUALS(rig.handler->spriteImageSize(2, width, height), kOk);
		TS_ASSERT_EQUALS(width, 10);
		TS_ASSERT_EQUALS(rig.handler->spriteImageSize(7, width, height), kInvalidSpriteId);

		// a sprite that shows no image has no size
		TS_ASSERT_EQUALS(rig.handler->setSpriteImageIndex(1, 0), kParamErr);
	}

	void test_a_point_of_the_track_is_tested_without_the_matrix_of_the_track() {
		Common::Array<Bytes> samples;
		samples.push_back(keySample());
		Common::Array<uint32> keys;
		keys.push_back(0);
		QuickTimeModernSpriteTest::HandlerRig rig(QuickTime::kVersion4_12, samples, keys);
		rig.task(0);

		// the sprite 1 covers 10 to 30, and the sprite 2 (registered at 5, 5, at 40, 40) covers 35 to 45
		int32 spriteId = -1;
		TS_ASSERT_EQUALS(rig.handler->hitTestSpritesInTrack(12, 12, QuickTimeModern::kSpriteHitBounds, spriteId), kOk);
		TS_ASSERT_EQUALS(spriteId, 1);
		TS_ASSERT_EQUALS(rig.handler->hitTestSpritesInTrack(40, 40, QuickTimeModern::kSpriteHitBounds, spriteId), kOk);
		TS_ASSERT_EQUALS(spriteId, 2);
		TS_ASSERT_EQUALS(rig.handler->hitTestSpritesInTrack(100, 100, QuickTimeModern::kSpriteHitBounds, spriteId), kOk);
		TS_ASSERT_EQUALS(spriteId, 0);
	}

	// The actions

	void test_the_matrix_of_a_sprite_is_set_and_moved_by_the_delta_flag() {
		for (uint i = 0; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			Actions a;
			Atom action = a.action(3072);
			a.parameter(action, matrixData(moved(30, 40)));
			TS_ASSERT_EQUALS(m.run(a, action), kOk);

			QuickTime::Matrix matrix;
			TS_ASSERT_EQUALS(m.sprites->spriteMatrix(1, matrix), kOk);
			TS_ASSERT(QuickTime::matrixEqual(matrix, moved(30, 40)));

			// with the delta flag (2) the matrix follows the one of the sprite: the moves add up to (30 + 5, 40 + 6)
			Actions b;
			Atom delta = b.action(3072);
			b.parameter(delta, matrixData(moved(5, 6)));
			b.flags(delta, 1, 2);
			TS_ASSERT_EQUALS(m.run(b, delta), kOk);
			TS_ASSERT_EQUALS(m.sprites->spriteMatrix(1, matrix), kOk);
			TS_ASSERT(QuickTime::matrixEqual(matrix, moved(35, 46)));
		}
	}

	void test_the_image_of_a_sprite_is_kept_between_the_first_and_the_last_image() {
		for (uint i = 0; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			int16 image = 0;

			Actions a;
			Atom action = a.action(3073);
			a.parameterShort(action, 2);
			TS_ASSERT_EQUALS(m.run(a, action), kOk);
			TS_ASSERT_EQUALS(m.sprites->spriteImageIndex(1, image), kOk);
			TS_ASSERT_EQUALS(image, 2);

			// the track has two images: 9 is kept at 2
			Actions b;
			Atom high = b.action(3073);
			b.parameterShort(high, 9);
			TS_ASSERT_EQUALS(m.run(b, high), kOk);
			TS_ASSERT_EQUALS(m.sprites->spriteImageIndex(1, image), kOk);
			TS_ASSERT_EQUALS(image, 2);

			// the first image is 1 in 3.0, and 0 (no image) after
			Actions c;
			Atom none = c.action(3073);
			c.parameterShort(none, 0);
			TS_ASSERT_EQUALS(m.run(c, none), kOk);
			TS_ASSERT_EQUALS(m.sprites->spriteImageIndex(1, image), kOk);
			TS_ASSERT_EQUALS(image, version(i) >= QuickTime::kVersion4_12 ? 0 : 1);
		}
	}

	void test_the_visibility_of_a_sprite_is_set_and_toggled() {
		for (uint i = 0; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			byte visible = 7;

			Actions a;
			Atom off = a.action(3074);
			a.parameterShort(off, 0);
			TS_ASSERT_EQUALS(m.run(a, off), kOk);
			TS_ASSERT_EQUALS(m.sprites->spriteVisibleByte(1, visible), kOk);
			TS_ASSERT_EQUALS(visible, 0);

			// the toggle flag (8): the sprite is not shown, so it is shown
			Actions b;
			Atom toggle = b.action(3074);
			b.parameterShort(toggle, 0);
			b.flags(toggle, 1, 8);
			TS_ASSERT_EQUALS(m.run(b, toggle), kOk);
			TS_ASSERT_EQUALS(m.sprites->spriteVisibleByte(1, visible), kOk);
			TS_ASSERT_EQUALS(visible, 1);

			// and shown, so not
			TS_ASSERT_EQUALS(m.run(b, toggle), kOk);
			TS_ASSERT_EQUALS(m.sprites->spriteVisibleByte(1, visible), kOk);
			TS_ASSERT_EQUALS(visible, 0);

			// a number is kept by its low byte
			Actions c;
			Atom number = c.action(3074);
			c.parameterShort(number, 0x0203);
			TS_ASSERT_EQUALS(m.run(c, number), kOk);
			TS_ASSERT_EQUALS(m.sprites->spriteVisibleByte(1, visible), kOk);
			TS_ASSERT_EQUALS(visible, 3);
		}
	}

	void test_the_layer_of_a_sprite_is_set_and_moved_by_the_delta_flag() {
		for (uint i = 0; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			int16 layer = 0;

			Actions a;
			Atom action = a.action(3075);
			a.parameterShort(action, (uint32)(uint16)-3);
			TS_ASSERT_EQUALS(m.run(a, action), kOk);
			TS_ASSERT_EQUALS(m.sprites->spriteLayer(1, layer), kOk);
			TS_ASSERT_EQUALS(layer, -3);

			Actions b;
			Atom delta = b.action(3075);
			b.parameterShort(delta, 5);
			b.flags(delta, 1, 2);
			TS_ASSERT_EQUALS(m.run(b, delta), kOk);
			TS_ASSERT_EQUALS(m.sprites->spriteLayer(1, layer), kOk);
			TS_ASSERT_EQUALS(layer, 2);
		}
	}

	void test_the_graphics_mode_of_a_sprite_is_set_with_its_opcolor() {
		for (uint i = 0; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			Actions a;
			Atom action = a.action(3076);
			a.parameter(action, modeData(64, 0x1111, 0x2222, 0x3333));
			TS_ASSERT_EQUALS(m.run(a, action), kOk);

			QuickTimeModern::GraphicsMode mode;
			TS_ASSERT_EQUALS(m.sprites->spriteGraphicsMode(1, mode), kOk);
			TS_ASSERT_EQUALS(mode.mode, 64);
			TS_ASSERT_EQUALS(mode.opColor[0], 0x1111);
			TS_ASSERT_EQUALS(mode.opColor[1], 0x2222);
			TS_ASSERT_EQUALS(mode.opColor[2], 0x3333);
		}
	}

	void test_a_sprite_is_moved_by_the_numbers_of_the_action() {
		for (uint i = 0; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			// the sprite 1 is at 10, 10: moved by 5, 7 it is at 15, 17
			Actions a;
			Atom action = a.action(3080);
			a.parameterLong(action, 5 * kOne);
			a.parameterLong(action, 7 * kOne);
			a.parameterByte(action, 0);
			TS_ASSERT_EQUALS(m.run(a, action), kOk);
			QuickTime::Matrix matrix;
			TS_ASSERT_EQUALS(m.sprites->spriteMatrix(1, matrix), kOk);
			TS_ASSERT(QuickTime::matrixEqual(matrix, moved(15, 17)));

			// with the reset byte the translation is 0 before the move
			Actions b;
			Atom reset = b.action(3080);
			b.parameterLong(reset, 5 * kOne);
			b.parameterLong(reset, 7 * kOne);
			b.parameterByte(reset, 1);
			TS_ASSERT_EQUALS(m.run(b, reset), kOk);
			TS_ASSERT_EQUALS(m.sprites->spriteMatrix(1, matrix), kOk);
			TS_ASSERT(QuickTime::matrixEqual(matrix, moved(5, 7)));
		}
	}

	// A matrix with a perspective part: the first row has the fraction 0.5 in its last column, and the place is (4, 8)
	static QuickTime::Matrix perspectiveMatrix() {
		QuickTime::Matrix matrix;
		QuickTime::matrixIdentity(matrix);
		matrix.m[0][2] = 0x20000000;
		matrix.m[2][0] = 4 * kOne;
		matrix.m[2][1] = 8 * kOne;
		return matrix;
	}

	void test_a_move_of_5_02_goes_through_the_projective_column_of_a_perspective_matrix() {
		SPRITE_MOVIE(m, QuickTime::kVersion5_02);
		TS_ASSERT_EQUALS(m.sprites->setSpriteMatrix(1, perspectiveMatrix()), kOk);

		// x = 2, y = 3, and the column (0.5, 0, 1): the first column becomes (1 + 2 * 0.5, 0 + 2 * 0, 4 + 2 * 1) = (2, 0, 6) and the
		// second (0 + 3 * 0.5, 1 + 3 * 0, 8 + 3 * 1) = (1.5, 1, 11)
		Actions a;
		Atom action = a.action(3080);
		a.parameterLong(action, 2 * kOne);
		a.parameterLong(action, 3 * kOne);
		a.parameterByte(action, 0);
		TS_ASSERT_EQUALS(m.run(a, action), kOk);

		QuickTime::Matrix matrix;
		TS_ASSERT_EQUALS(m.sprites->spriteMatrix(1, matrix), kOk);
		TS_ASSERT_EQUALS(matrix.m[0][0], 2 * kOne);
		TS_ASSERT_EQUALS(matrix.m[1][0], 0);
		TS_ASSERT_EQUALS(matrix.m[2][0], 6 * kOne);
		TS_ASSERT_EQUALS(matrix.m[0][1], 0x18000);
		TS_ASSERT_EQUALS(matrix.m[1][1], kOne);
		TS_ASSERT_EQUALS(matrix.m[2][1], 11 * kOne);
		TS_ASSERT_EQUALS(matrix.m[0][2], 0x20000000);

		// with the reset byte the move is taken from the place that the origin has on the picture: x = 2 - 4 / 1 = -2 and
		// y = 3 - 8 / 1 = -5, so the first column is (-2 * 0.5 + 1, 0, -2 + 4) = (0, 0, 2) and the second (-2.5, 1, 3)
		TS_ASSERT_EQUALS(m.sprites->setSpriteMatrix(1, perspectiveMatrix()), kOk);
		Actions b;
		Atom reset = b.action(3080);
		b.parameterLong(reset, 2 * kOne);
		b.parameterLong(reset, 3 * kOne);
		b.parameterByte(reset, 1);
		TS_ASSERT_EQUALS(m.run(b, reset), kOk);
		TS_ASSERT_EQUALS(m.sprites->spriteMatrix(1, matrix), kOk);
		TS_ASSERT_EQUALS(matrix.m[0][0], 0);
		TS_ASSERT_EQUALS(matrix.m[2][0], 2 * kOne);
		TS_ASSERT_EQUALS(matrix.m[0][1], (int32)0xFFFD8000);
		TS_ASSERT_EQUALS(matrix.m[1][1], kOne);
		TS_ASSERT_EQUALS(matrix.m[2][1], 3 * kOne);
	}

	void test_a_scale_of_5_02_is_put_after_a_perspective_matrix() {
		SPRITE_MOVIE(m, QuickTime::kVersion5_02);
		TS_ASSERT_EQUALS(m.sprites->setSpriteMatrix(1, perspectiveMatrix()), kOk);

		// The place is (4, 8) over the projective term 1. The scale by (2, 3) is the matrix (2, 0; 0, 3) with the place
		// ((1 - 2) * 4 / 1, (1 - 3) * 8 / 1) = (-4, -16), and it comes after the matrix: the first row (1, 0, 0.5) becomes
		// (2 - 2, -8, 0.5) = (0, -8, 0.5), the second (0, 3, 0), and the last (8 - 4, 24 - 16, 1) = (4, 8, 1)
		Actions a;
		Atom action = a.action(3081);
		a.parameterLong(action, 2 * kOne);
		a.parameterLong(action, 3 * kOne);
		TS_ASSERT_EQUALS(m.run(a, action), kOk);

		QuickTime::Matrix matrix;
		TS_ASSERT_EQUALS(m.sprites->spriteMatrix(1, matrix), kOk);
		TS_ASSERT_EQUALS(matrix.m[0][0], 0);
		TS_ASSERT_EQUALS(matrix.m[0][1], -8 * kOne);
		TS_ASSERT_EQUALS(matrix.m[0][2], 0x20000000);
		TS_ASSERT_EQUALS(matrix.m[1][0], 0);
		TS_ASSERT_EQUALS(matrix.m[1][1], 3 * kOne);
		TS_ASSERT_EQUALS(matrix.m[2][0], 4 * kOne);
		TS_ASSERT_EQUALS(matrix.m[2][1], 8 * kOne);
		TS_ASSERT_EQUALS(matrix.m[2][2], 0x40000000);
	}

	void test_a_turn_of_5_02_is_put_after_a_perspective_matrix() {
		SPRITE_MOVIE(m, QuickTime::kVersion5_02);
		TS_ASSERT_EQUALS(m.sprites->setSpriteMatrix(1, perspectiveMatrix()), kOk);

		// The place (4, 8) over the projective term 1 is the centre. The quarter turn is (0, 1; -1, 0) with the place
		// ((1 - 0) * 4 + 8, (1 - 0) * 8 - 4) = (12, 4), and it comes after the matrix: the first row (1, 0, 0.5) becomes
		// (0 + 6, 1 + 2, 0.5) = (6, 3, 0.5), the second (0, 1, 0) becomes (-1, 0, 0), and the last (4, 8, 1) becomes (-8 + 12, 4 + 4, 1)
		Actions a;
		Atom action = a.action(3082);
		a.parameterLong(action, 90 * kOne);
		TS_ASSERT_EQUALS(m.run(a, action), kOk);

		QuickTime::Matrix matrix;
		TS_ASSERT_EQUALS(m.sprites->spriteMatrix(1, matrix), kOk);
		TS_ASSERT_EQUALS(matrix.m[0][0], 6 * kOne);
		TS_ASSERT_EQUALS(matrix.m[0][1], 3 * kOne);
		TS_ASSERT_EQUALS(matrix.m[0][2], 0x20000000);
		TS_ASSERT_EQUALS(matrix.m[1][0], -kOne);
		TS_ASSERT_EQUALS(matrix.m[1][1], 0);
		TS_ASSERT_EQUALS(matrix.m[2][0], 4 * kOne);
		TS_ASSERT_EQUALS(matrix.m[2][1], 8 * kOne);
	}

	void test_a_sprite_is_scaled_about_the_place_that_it_is_at() {
		for (uint i = 0; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			// The matrix moves by 10, 10: the move is taken out, the scale is 2 by 3, and the move is put back
			Actions a;
			Atom action = a.action(3081);
			a.parameterLong(action, 2 * kOne);
			a.parameterLong(action, 3 * kOne);
			TS_ASSERT_EQUALS(m.run(a, action), kOk);

			QuickTime::Matrix matrix;
			TS_ASSERT_EQUALS(m.sprites->spriteMatrix(1, matrix), kOk);
			TS_ASSERT_EQUALS(matrix.m[0][0], 2 * kOne);
			TS_ASSERT_EQUALS(matrix.m[1][1], 3 * kOne);
			TS_ASSERT_EQUALS(matrix.m[0][1], 0);
			TS_ASSERT_EQUALS(matrix.m[1][0], 0);
			TS_ASSERT_EQUALS(matrix.m[2][0], 10 * kOne);
			TS_ASSERT_EQUALS(matrix.m[2][1], 10 * kOne);
		}
	}

	void test_a_sprite_is_turned_about_the_place_that_it_is_at() {
		for (uint i = 0; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			// a quarter turn: the identity part becomes the turn (0, 1; -1, 0) and the place stays at 10, 10
			Actions a;
			Atom action = a.action(3082);
			a.parameterLong(action, 90 * kOne);
			TS_ASSERT_EQUALS(m.run(a, action), kOk);

			QuickTime::Matrix matrix;
			TS_ASSERT_EQUALS(m.sprites->spriteMatrix(1, matrix), kOk);
			TS_ASSERT_EQUALS(matrix.m[0][0], 0);
			TS_ASSERT_EQUALS(matrix.m[0][1], kOne);
			TS_ASSERT_EQUALS(matrix.m[1][0], -kOne);
			TS_ASSERT_EQUALS(matrix.m[1][1], 0);
			TS_ASSERT_EQUALS(matrix.m[2][0], 10 * kOne);
			TS_ASSERT_EQUALS(matrix.m[2][1], 10 * kOne);
		}
	}

	void test_a_sprite_is_stretched_over_four_points() {
		for (uint i = 0; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			// The image 1 is 20 by 20 and its registration point is 0, 0: its corners (0, 0), (20, 0), (20, 20), (0, 20) go
			// to (10, 10), (30, 10), (30, 30), (10, 30): the move by 10, 10
			Actions a;
			Atom action = a.action(3083);
			const int corners[8] = {10, 10, 30, 10, 30, 30, 10, 30};
			for (uint k = 0; k < 8; k++)
				a.parameterLong(action, (uint32)(corners[k] * kOne));

			TS_ASSERT_EQUALS(m.run(a, action), kOk);
			QuickTime::Matrix matrix;
			TS_ASSERT_EQUALS(m.sprites->spriteMatrix(1, matrix), kOk);
			TS_ASSERT(QuickTime::matrixEqual(matrix, moved(10, 10)));
		}
	}

	void test_a_stretch_starts_at_the_registration_point_of_the_image() {
		for (uint i = 0; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			// The sprite 2 shows the image 2, 10 by 10, registered at 5, 5: its corners are (-5, -5), (5, -5), (5, 5), (-5, 5)
			// and they go to (10, 10), (20, 10), (20, 20), (10, 20): the move by 15, 15
			Actions a;
			Atom action = a.action(3083);
			const int corners[8] = {10, 10, 20, 10, 20, 20, 10, 20};
			for (uint k = 0; k < 8; k++)
				a.parameterLong(action, (uint32)(corners[k] * kOne));

			TS_ASSERT_EQUALS(m.run(a, action, 2), kOk);
			QuickTime::Matrix matrix;
			TS_ASSERT_EQUALS(m.sprites->spriteMatrix(2, matrix), kOk);
			TS_ASSERT(QuickTime::matrixEqual(matrix, moved(15, 15)));
		}
	}

	void test_an_action_for_a_sprite_that_is_not_there_answers_the_error_of_the_sprite() {
		for (uint i = 0; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			Actions a;
			Atom action = a.action(3072);
			a.parameter(action, matrixData(moved(1, 1)));
			TS_ASSERT_EQUALS(m.run(a, action, 99), kInvalidSpriteId);

			// no sprite at all is a parameter error, and the action does not read a parameter
			TS_ASSERT_EQUALS(m.run(a, action, 0), kParamErr);
		}
	}

	void test_an_action_for_a_track_that_has_no_sprites_is_refused() {
		SpriteMovie m(QuickTime::kVersion4_12, true);
		if (!m.ready() || !m.other) {
			TS_WARN("the targets of the engine are not written: the test is skipped");
			return;
		}

		// the track 2 is named by its number, and the sprite by the one of the event
		Actions a;
		Atom action = a.action(3074);
		a.parameterShort(action, 0);
		Atom target = a.add(action, "targ", 1);
		a.add(target, "trid", 1, QuickTimeModernWiredTest::bytesBE32(2));
		TS_ASSERT_EQUALS(m.run(a, action), kMediaTypesDontMatch);

		// and the sprite track actions too
		Actions b;
		Atom variable = b.action(7168);
		b.parameterLong(variable, 1);
		b.parameterFloat(variable, 1.0f);
		Atom variableTarget = b.add(variable, "targ", 1);
		b.add(variableTarget, "trid", 1, QuickTimeModernWiredTest::bytesBE32(2));
		TS_ASSERT_EQUALS(m.run(b, variable), kMediaTypesDontMatch);
	}

	void test_the_code_3077_is_not_an_action_of_the_sprite_handler() {
		SPRITE_MOVIE(m, QuickTime::kVersion4_12);
		QuickTimeModern::WiredActionHandler *handler = m.engine->findActionHandler(3077);
		TS_ASSERT(handler != nullptr);
		if (!handler)
			return;

		Actions a;
		Atom action = a.action(3077);
		QuickTimeModern::WiredContext c = m.context();
		TS_ASSERT_EQUALS(handler->execute(c, 3077, m.list(a), action), kParamErr);
	}

	void test_the_sprite_track_sets_a_variable_to_a_number() {
		for (uint i = 0; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			Actions a;
			Atom action = a.action(7168);
			a.parameterLong(action, 5);
			a.parameterFloat(action, 2.5f);
			TS_ASSERT_EQUALS(m.run(a, action), kOk);

			float value = 0;
			TS_ASSERT_EQUALS(m.sprites->actionVariable(5, value), kOk);
			TS_ASSERT_EQUALS(value, 2.5f);

			// the number 0 is not a variable
			Actions b;
			Atom none = b.action(7168);
			b.parameterLong(none, 0);
			b.parameterFloat(none, 1.0f);
			TS_ASSERT_EQUALS(m.run(b, none), kParamErr);
		}
	}

	void test_a_new_sprite_is_made_by_an_action_from_4_1_2() {
		for (uint i = 1; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			Actions a;
			Atom action = a.action(7169);
			a.parameterLong(action, 7);
			a.parameterShort(action, 1);
			a.parameter(action, matrixData(moved(5, 6)));
			a.parameterShort(action, 1);
			a.parameterShort(action, 2);
			a.parameter(action, modeData(64, 1, 2, 3));
			a.parameterLong(action, 2);
			TS_ASSERT_EQUALS(m.run(a, action), kOk);

			TS_ASSERT_EQUALS(m.sprites->spriteCount(), 3u);
			TS_ASSERT_EQUALS(m.sprites->spriteIdAt(2), 7);
			QuickTime::Matrix matrix;
			TS_ASSERT_EQUALS(m.sprites->spriteMatrix(7, matrix), kOk);
			TS_ASSERT(QuickTime::matrixEqual(matrix, moved(5, 6)));
			int16 layer = 0;
			TS_ASSERT_EQUALS(m.sprites->spriteLayer(7, layer), kOk);
			TS_ASSERT_EQUALS(layer, 2);
			QuickTimeModern::GraphicsMode mode;
			TS_ASSERT_EQUALS(m.sprites->spriteGraphicsMode(7, mode), kOk);
			TS_ASSERT_EQUALS(mode.mode, 64);
			TS_ASSERT_EQUALS(mode.opColor[2], 3);
			int32 handlerId = 0;
			TS_ASSERT_EQUALS(m.sprites->spriteActionHandler(7, handlerId), kOk);
			TS_ASSERT_EQUALS(handlerId, 2);

			// and taken out again
			Actions b;
			Atom dispose = b.action(7170);
			b.parameterLong(dispose, 7);
			TS_ASSERT_EQUALS(m.run(b, dispose), kOk);
			TS_ASSERT_EQUALS(m.sprites->spriteCount(), 2u);
			TS_ASSERT_EQUALS(m.run(b, dispose), kInvalidSpriteIndex);
		}
	}

	void test_the_actions_of_the_track_that_3_0_does_not_have_are_not_run() {
		SPRITE_MOVIE(m, QuickTime::kVersion3_0);
		Actions a;
		Atom action = a.action(7170);
		a.parameterLong(action, 1);
		m.run(a, action);
		// the sprite is still there
		TS_ASSERT_EQUALS(m.sprites->spriteCount(), 2u);
	}

	void test_a_variable_is_set_to_a_text_and_two_variables_are_put_together() {
		for (uint i = 1; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			Actions a;
			Atom text = a.action(7171);
			a.parameterLong(text, 1);
			a.parameter(text, QuickTimeModernWiredTest::join(QuickTimeModernWiredTest::bytesOf("ab"), Bytes(1, 0)));
			TS_ASSERT_EQUALS(m.run(a, text), kOk);

			bool isText = false;
			Common::String value;
			TS_ASSERT_EQUALS(m.sprites->actionVariableText(1, isText, value), kOk);
			TS_ASSERT(isText);
			TS_ASSERT_EQUALS(value, "ab");

			// the variable 2 is the number 3, which is written "3"; the variable 9 becomes "ab3"
			m.sprites->setActionVariable(2, 3.0f);
			Actions b;
			Atom put = b.action(7172);
			b.parameterLong(put, 1);
			b.parameterLong(put, 2);
			b.parameterLong(put, 9);
			TS_ASSERT_EQUALS(m.run(b, put), kOk);
			TS_ASSERT_EQUALS(m.sprites->actionVariableText(9, isText, value), kOk);
			TS_ASSERT(isText);
			TS_ASSERT_EQUALS(value, "ab3");

			// a variable that is not there is an empty text
			Actions c;
			Atom missing = c.action(7172);
			c.parameterLong(missing, 1);
			c.parameterLong(missing, 77);
			c.parameterLong(missing, 10);
			TS_ASSERT_EQUALS(m.run(c, missing), kOk);
			TS_ASSERT_EQUALS(m.sprites->actionVariableText(10, isText, value), kOk);
			TS_ASSERT_EQUALS(value, "ab");
		}
	}

	void test_the_address_of_the_movie_is_an_empty_text_for_a_movie_that_has_none() {
		for (uint i = 1; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			m.sprites->setActionVariable(4, 1.0f);

			Actions a;
			Atom url = a.action(7173);
			a.parameterLong(url, 4);
			TS_ASSERT_EQUALS(m.run(a, url), kOk);

			bool isText = false;
			Common::String value = "x";
			TS_ASSERT_EQUALS(m.sprites->actionVariableText(4, isText, value), kOk);
			TS_ASSERT(isText);
			TS_ASSERT_EQUALS(value, "");

			m.sprites->setActionVariable(4, 1.0f);
			Actions b;
			Atom base = b.action(7174);
			b.parameterLong(base, 4);
			TS_ASSERT_EQUALS(m.run(b, base), kOk);
			TS_ASSERT_EQUALS(m.sprites->actionVariableText(4, isText, value), kOk);
			TS_ASSERT(isText);
		}
	}

	// The operands

	void test_the_properties_of_a_sprite_are_operands() {
		for (uint i = 0; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			float value = -1;
			TS_ASSERT_EQUALS(m.evaluate(3076, value), kOk);
			TS_ASSERT_EQUALS(value, 1.0f);
			TS_ASSERT_EQUALS(m.evaluate(3077, value), kOk);
			TS_ASSERT_EQUALS(value, 1.0f);
			TS_ASSERT_EQUALS(m.evaluate(3078, value), kOk);
			TS_ASSERT_EQUALS(value, 1.0f);
			TS_ASSERT_EQUALS(m.evaluate(3082, value), kOk);
			TS_ASSERT_EQUALS(value, 1.0f);
			TS_ASSERT_EQUALS(m.evaluate(3083, value), kOk);
			TS_ASSERT_EQUALS(value, 1.0f);

			// the sprite of the event is the second one
			m.target.objectId = 2;
			TS_ASSERT_EQUALS(m.evaluate(3076, value), kOk);
			TS_ASSERT_EQUALS(value, 2.0f);
			TS_ASSERT_EQUALS(m.evaluate(3078, value), kOk);
			TS_ASSERT_EQUALS(value, 0.0f);
			TS_ASSERT_EQUALS(m.evaluate(3082, value), kOk);
			TS_ASSERT_EQUALS(value, 2.0f);
			TS_ASSERT_EQUALS(m.evaluate(3083, value), kOk);
			TS_ASSERT_EQUALS(value, 2.0f);

			// a sprite that is not there
			m.target.objectId = 9;
			TS_ASSERT_EQUALS(m.evaluate(3076, value), kInvalidSpriteId);
			m.target.objectId = 0;
			TS_ASSERT_EQUALS(m.evaluate(3076, value), kParamErr);
		}
	}

	void test_the_visibility_operand_is_the_byte_that_the_sprite_keeps() {
		for (uint i = 0; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			m.sprites->setSpriteVisibleValue(1, 0x0105);
			float value = -1;
			TS_ASSERT_EQUALS(m.evaluate(3077, value), kOk);
			TS_ASSERT_EQUALS(value, 5.0f);
		}
	}

	void test_the_counts_of_a_sprite_track_are_operands() {
		for (uint i = 0; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			float value = -1;
			TS_ASSERT_EQUALS(m.evaluate(3080, value), kOk);
			TS_ASSERT_EQUALS(value, 2.0f);
			TS_ASSERT_EQUALS(m.evaluate(3081, value), kOk);
			TS_ASSERT_EQUALS(value, 2.0f);
		}
	}

	void test_the_bounds_and_the_corners_of_a_sprite_are_operands() {
		for (uint i = 0; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			// the sprite 1 is the image of 20 by 20 at 10, 10
			const float expected[8] = {10, 10, 30, 30, 10, 10, 30, 10};
			const int32 bounds[4] = {3072, 3073, 3074, 3075};
			float value = -1;
			for (uint k = 0; k < 4; k++) {
				TS_ASSERT_EQUALS(m.evaluate(bounds[k], value), kOk);
				TS_ASSERT_EQUALS(value, expected[k]);
			}

			const float corners[8] = {10, 10, 30, 10, 30, 30, 10, 30};
			for (uint k = 0; k < 8; k++) {
				TS_ASSERT_EQUALS(m.evaluate(3084 + (int32)k, value), kOk);
				TS_ASSERT_EQUALS(value, corners[k]);
			}
		}
	}

	void test_the_bounds_of_a_sprite_count_the_registration_point_of_its_image() {
		for (uint i = 0; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			// the sprite 2 is at 40, 40 and its image, 10 by 10, is registered at 5, 5: it covers 35 to 45
			m.target.objectId = 2;
			float value = -1;
			TS_ASSERT_EQUALS(m.evaluate(3072, value), kOk);
			TS_ASSERT_EQUALS(value, 35.0f);
			TS_ASSERT_EQUALS(m.evaluate(3075, value), kOk);
			TS_ASSERT_EQUALS(value, 45.0f);
			TS_ASSERT_EQUALS(m.evaluate(3092, value), kOk);
			TS_ASSERT_EQUALS(value, 5.0f);
			TS_ASSERT_EQUALS(m.evaluate(3093, value), kOk);
			TS_ASSERT_EQUALS(value, 5.0f);
		}
	}

	void test_a_variable_is_an_operand_and_a_missing_one_is_0() {
		for (uint i = 0; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			float value = -1;
			// no variable was set yet
			TS_ASSERT_EQUALS(m.evaluate(3079, value, 3, true), kOk);
			TS_ASSERT_EQUALS(value, 0.0f);

			m.sprites->setActionVariable(3, 4.5f);
			TS_ASSERT_EQUALS(m.evaluate(3079, value, 3, true), kOk);
			TS_ASSERT_EQUALS(value, 4.5f);

			// one that is not set is 0, whatever the handler says
			TS_ASSERT_EQUALS(m.evaluate(3079, value, 8, true), kOk);
			TS_ASSERT_EQUALS(value, 0.0f);
		}
	}

	void test_a_variable_that_holds_a_text_is_a_number_as_an_operand_from_4_1_2() {
		for (uint i = 1; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			m.sprites->setActionVariableToText(3, "12.5xyz");
			float value = -1;
			TS_ASSERT_EQUALS(m.evaluate(3079, value, 3, true), kOk);
			TS_ASSERT_EQUALS(value, 12.5f);
		}
	}

	void test_a_parameter_can_be_the_text_of_a_variable() {
		for (uint i = 1; i < kVersions; i++) {
			SPRITE_MOVIE(m, version(i));
			m.sprites->setActionVariableToText(1, "hello");

			// the variable 2 is set to the text that the variable 1 holds: the second parameter holds the atom of the variable
			Actions a;
			Atom action = a.action(7171);
			a.parameterLong(action, 2);
			Atom holder = a.parameterHolder(action);
			Atom variable = a.add(holder, 0x00000C07u, 1);
			a.parameterLong(variable, 1);
			TS_ASSERT_EQUALS(m.run(a, action), kOk);

			bool isText = false;
			Common::String value;
			TS_ASSERT_EQUALS(m.sprites->actionVariableText(2, isText, value), kOk);
			TS_ASSERT_EQUALS(value, "hello");
		}
	}

	void test_the_sprite_at_a_point_and_the_name_of_a_sprite_are_operands_of_5_02() {
		SPRITE_MOVIE(m, QuickTime::kVersion5_02);
		// the sprite 1 covers 10 to 30, the sprite 2 35 to 45
		Actions a;
		Atom codeAtom = 0;
		Atom expression = m.operand(a, 3094, codeAtom);
		a.parameterShort(codeAtom, 12);
		a.parameterShort(codeAtom, 12);
		QuickTimeModern::WiredContext c = m.context();
		float value = -1;
		TS_ASSERT_EQUALS(c.evaluate(m.list(a), expression, value), kOk);
		TS_ASSERT_EQUALS(value, 1.0f);

		Actions b;
		Atom bCode = 0;
		Atom second = m.operand(b, 3094, bCode);
		b.parameterShort(bCode, 40);
		b.parameterShort(bCode, 40);
		TS_ASSERT_EQUALS(c.evaluate(m.list(b), second, value), kOk);
		TS_ASSERT_EQUALS(value, 2.0f);

		Actions d;
		Atom dCode = 0;
		Atom outside = m.operand(d, 3094, dCode);
		d.parameterShort(dCode, 100);
		d.parameterShort(dCode, 100);
		TS_ASSERT_EQUALS(c.evaluate(m.list(d), outside, value), kOk);
		TS_ASSERT_EQUALS(value, 0.0f);

		// the name of the sprite 2, as a text
		m.target.objectId = 2;
		Actions e;
		Atom eCode = 0;
		Atom named = m.operand(e, 3095, eCode);
		QuickTimeModern::WiredContext named2 = m.context();
		QuickTimeModern::WiredValue text;
		TS_ASSERT_EQUALS(named2.evaluate(m.list(e), named, text), kOk);
		TS_ASSERT(text.isText);
		TS_ASSERT_EQUALS(text.text, "two");
	}

	void test_an_operand_of_a_track_that_is_not_in_the_movie_is_an_error() {
		SpriteMovie m(QuickTime::kVersion4_12, true);
		if (!m.ready() || !m.other) {
			TS_WARN("the targets of the engine are not written: the test is skipped");
			return;
		}

		Actions a;
		Atom codeAtom = 0;
		Atom expression = m.operand(a, 3080, codeAtom);
		Atom target = a.add(codeAtom, "targ", 1);
		a.add(target, "trid", 1, QuickTimeModernWiredTest::bytesBE32(99));
		QuickTimeModern::WiredContext c = m.context();
		float value = -1;
		TS_ASSERT_EQUALS(c.evaluate(m.list(a), expression, value), kTrackNotInMovie);

		// a track of another kind answers 0 sprites: the answer of the handler is not looked at
		Actions b;
		Atom bCode = 0;
		Atom other = m.operand(b, 3080, bCode);
		Atom otherTarget = b.add(bCode, "targ", 1);
		b.add(otherTarget, "trid", 1, QuickTimeModernWiredTest::bytesBE32(2));
		value = -1;
		TS_ASSERT_EQUALS(c.evaluate(m.list(b), other, value), kOk);
		TS_ASSERT_EQUALS(value, 0.0f);
	}
};
