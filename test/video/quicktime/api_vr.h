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

#ifndef TEST_VIDEO_QUICKTIME_API_VR_H
#define TEST_VIDEO_QUICKTIME_API_VR_H

#include <cxxtest/TestSuite.h>

#include "test/video/quicktime/vr_glue_support.h"
#include "video/quicktime/api.h"
#include "video/quicktime/vr/player.h"

// The calls of QuickTimeVR.h that start from a movie: the track that holds QuickTime VR and the
// instance that the calls of the rest of the header take.
class QuickTimeApiVrMovieTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrGlueTest::Rig Rig;

	QuickTimeVrGlueTest::GlueWorld *_world;

public:
	void setUp() { _world = new QuickTimeVrGlueTest::GlueWorld(); }
	void tearDown() { delete _world; }

	// A movie of the second format has a track of its own; one of the first format names its
	// controller, and the call finds the video track.
	void test_the_track_of_a_movie_of_every_modern_release() {
		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i]);
			QuickTime::Api &api = rig.runtime()->api();

			QuickTime::Movie *cube = rig.open(QuickTimeVrGlueTest::syntheticCube());
			TS_ASSERT(cube != nullptr);
			if (!cube)
				return;

			QuickTime::Track *track = api.qtvrGetQTVRTrack(cube, 1);
			TS_ASSERT(track != nullptr);
			if (track)
				TS_ASSERT_EQUALS(track->id(), 1u);

			TS_ASSERT(api.qtvrGetQTVRTrack(cube, 2) == nullptr);
			TS_ASSERT(api.qtvrGetQTVRTrack(nullptr, 1) == nullptr);

			QuickTime::Movie *object = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectNamed));
			TS_ASSERT(object != nullptr);
			if (!object)
				return;

			track = api.qtvrGetQTVRTrack(object, 1);
			TS_ASSERT(track != nullptr);
			if (track)
				TS_ASSERT_EQUALS((uint32)track->mediaType(), (uint32)MKTAG('v', 'i', 'd', 'e'));

			QuickTime::Movie *plain = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectPlain));
			TS_ASSERT(plain != nullptr);
			if (plain)
				TS_ASSERT(api.qtvrGetQTVRTrack(plain, 1) == nullptr);
		}
	}

	void test_the_instance_of_a_movie_is_its_player() {
		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i]);
			QuickTime::Api &api = rig.runtime()->api();
			QuickTime::Movie *cube = rig.open(QuickTimeVrGlueTest::syntheticCube());
			TS_ASSERT(cube != nullptr);
			if (!cube)
				return;

			QuickTimeVr::Player *qtvr = nullptr;
			QuickTime::Track *track = api.qtvrGetQTVRTrack(cube, 1);
			TS_ASSERT(track != nullptr);

			TS_ASSERT_EQUALS(api.qtvrGetQTVRInstance(&qtvr, track, cube), QuickTime::kNoErr);
			TS_ASSERT(qtvr != nullptr);
			TS_ASSERT(qtvr == cube->vr());
			TS_ASSERT_EQUALS(api.qtvrGetNodeType(qtvr, 0), (uint32)QuickTimeVr::kNodePanorama);

			// Without a track, a movie or a place to put the instance, there is none
			qtvr = cube->vr();
			TS_ASSERT_EQUALS(api.qtvrGetQTVRInstance(&qtvr, nullptr, cube), (QuickTime::OSErr)-2202);
			TS_ASSERT(qtvr == nullptr);
			TS_ASSERT_EQUALS(api.qtvrGetQTVRInstance(&qtvr, track, nullptr), (QuickTime::OSErr)-2202);
			TS_ASSERT_EQUALS(api.qtvrGetQTVRInstance(nullptr, track, cube), (QuickTime::OSErr)-2202);

			// A movie that has no QuickTime VR does not answer
			QuickTime::Movie *plain = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectPlain));
			TS_ASSERT(plain != nullptr);
			if (!plain)
				return;

			TS_ASSERT_EQUALS(api.qtvrGetQTVRInstance(&qtvr, plain->track(0), plain), (QuickTime::OSErr)-30540);
			TS_ASSERT(qtvr == nullptr);
		}
	}

	// The objects of the first format are played by the modern releases and by 2.12 alike.
	void test_the_instance_of_an_object_of_the_first_format() {
		static const QuickTime::Version kReleases[] = {QuickTime::kVersion2_12, QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

		for (uint i = 0; i < 4; i++) {
			Rig rig(kReleases[i]);
			QuickTime::Api &api = rig.runtime()->api();
			QuickTime::Movie *object = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectNamed));
			TS_ASSERT(object != nullptr);
			if (!object)
				return;

			QuickTimeVr::Player *qtvr = nullptr;
			TS_ASSERT_EQUALS(api.qtvrGetQTVRInstance(&qtvr, object->track(0), object), QuickTime::kNoErr);
			TS_ASSERT(qtvr != nullptr);
			TS_ASSERT(qtvr == object->vr());
			TS_ASSERT_EQUALS(api.qtvrGetCurrentNodeID(qtvr), qtvr->nodeId());
		}
	}
};

#endif
