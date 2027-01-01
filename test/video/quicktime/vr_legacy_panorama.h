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

// The panorama player of the first generation on the panoramas of the first file format.
// QUICKTIME_VR_MOVIES names the folder of the movies; QUICKTIME_VR_REFS the folder with
// legacy_frames.tsv, which lists what the original engine draws for them (an md5 of the red, green
// and blue bytes of every frame of a scripted run). The other expected pictures are in the tests.
// Without the variables the tests that need the movies pass at once.

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/md5.h"
#include "common/memstream.h"

#include "test/video/quicktime/vr_legacy_movies.h"
#include "test/video/quicktime/vr_legacy_support.h"

#include "video/quicktime/vr/legacy.h"
#include "video/quicktime/vr/player.h"

class QuickTimeVrLegacyPanoramaTestSuite : public CxxTest::TestSuite {
	// A host whose clock the test sets and that remembers what the player told it.
	class ScriptedHost : public QuickTimeVr::PlayerHost {
	public:
		ScriptedHost() : lastNode(0), nodes(0), refuse(false), lastHotSpot(0), lastHotSpotEvent(QuickTimeVr::kHotSpotLeave), cursors(0),
				_microseconds(0), _modifiers(0) {}

		uint32 ticks() const override { return (uint32)(_microseconds * 60 / 1000000); }
		uint64 microseconds() const override { return _microseconds; }
		int modifiers() const override { return _modifiers; }

		bool leavingNode(uint32 fromId, uint32 toId) override { return !refuse; }
		void enteringNode(uint32 nodeId) override {
			nodes++;
			lastNode = nodeId;
		}
		void mouseOverHotSpot(uint32 id, QuickTimeVr::HotSpotEvent event) override {
			lastHotSpot = id;
			lastHotSpotEvent = event;
		}
		void statusText(const Common::String &text) override { status = text; }
		void cursorChanged(const QuickTimeVr::CursorRef &cursor) override {
			cursors++;
			lastCursor = cursor;
		}

		void advance(uint32 milliseconds) { _microseconds += (uint64)milliseconds * 1000; }
		void setModifiers(int modifiers) { _modifiers = modifiers; }

		uint32 lastNode;
		uint nodes;
		bool refuse;
		uint32 lastHotSpot;
		QuickTimeVr::HotSpotEvent lastHotSpotEvent;
		Common::String status;
		QuickTimeVr::CursorRef lastCursor;
		uint cursors;

	private:
		uint64 _microseconds;
		int _modifiers;
	};

	class Rig {
	public:
		Rig(const Common::String &path, uint depth, uint8 resolution = 0, uint32 maxCacheRows = 0) : file(path, QuickTime::kVersion2_12),
				version(QuickTime::kVersion2_12), display(QuickTime::DisplayModel::forDepth(depth)), decoder(file),
				surface(320, 240, display.frameFormat()) {
			memset(surface.getPixels(), 0, (size_t)surface.pitch * surface.h);
			if (!file.ok())
				return;

			QuickTimeVr::PlayerOptions options;
			options.version = version;
			options.source = &file.source();
			options.tiles = &decoder;
			options.host = &host;
			options.display = &display;
			options.viewRect = Common::Rect(320, 240);
			options.ini.vrResolution = resolution;
			options.ini.vrMaxCacheRows = maxCacheRows;
			player.reset(QuickTimeVr::createLegacyPlayer(options, QuickTimeVr::kPlayerLegacyPanorama));
		}

		bool ok() const { return file.ok() && player; }

		QuickTimeVrLegacyTest::LoadedFile file;
		QuickTime::Version version;
		QuickTime::DisplayModel display;
		QuickTimeVrLegacyTest::MovieTileDecoder decoder;
		ScriptedHost host;
		Graphics::ManagedSurface surface;
		Common::ScopedPtr<QuickTimeVr::Player> player;
	};

	// How a picture is hashed. The tool of the original hashes the bytes of the surface of its
	// screen: the first 640 bytes of every row for a display of 5-5-5 words, and at 256 colours the
	// first 320 bytes of rows of four-byte pixels of the colours of the indices, which are 80
	// pixels of every row.
	enum Hash {
		kMd5Rgb,
		kFnvWords,
		kFnvColors
	};

	static Common::String digestOf(const Rig &rig, Hash kind) {
		const Graphics::ManagedSurface &surface = rig.surface;

		if (kind == kMd5Rgb) {
			Common::Array<byte> rgb;
			for (int y = 0; y < surface.h; y++) {
				for (int x = 0; x < surface.w; x++) {
					byte red, green, blue;
					colorAt(surface, x, y, red, green, blue);
					rgb.push_back(red);
					rgb.push_back(green);
					rgb.push_back(blue);
				}
			}

			Common::MemoryReadStream stream(rgb.data(), rgb.size());
			return Common::computeStreamMD5AsString(stream);
		}

		uint32 hash = 2166136261u;
		if (kind == kFnvWords) {
			for (int y = 0; y < surface.h; y++) {
				const byte *row = (const byte *)surface.getBasePtr(0, y);
				for (int x = 0; x < surface.w * 2; x++)
					hash = (hash ^ row[x]) * 16777619u;
			}
		} else {
			for (int y = 0; y < surface.h; y++) {
				const byte *row = (const byte *)surface.getBasePtr(0, y);
				for (int x = 0; x < 80; x++) {
					const byte *color = rig.display.palette + row[x] * 3;
					const byte bytes[4] = {color[2], color[1], color[0], 0};
					for (int k = 0; k < 4; k++)
						hash = (hash ^ bytes[k]) * 16777619u;
				}
			}
		}

		return Common::String::format("%08x", (unsigned)hash);
	}

	static void colorAt(const Graphics::ManagedSurface &surface, int x, int y, byte &red, byte &green, byte &blue) {
		const byte *pixel = (const byte *)surface.getBasePtr(x, y);
		uint32 value;

		if (surface.format.bytesPerPixel == 4)
			value = READ_UINT32(pixel);
		else if (surface.format.bytesPerPixel == 2)
			value = READ_UINT16(pixel);
		else
			value = (uint32)pixel[0] | ((uint32)pixel[1] << 8) | ((uint32)pixel[2] << 16);

		surface.format.colorToRGB(value, red, green, blue);
	}

	static int readNumber(const char *&text) {
		int value = 0;
		bool negative = *text == '-';
		if (negative)
			text++;

		while (*text >= '0' && *text <= '9')
			value = value * 10 + (*text++ - '0');

		return negative ? -value : value;
	}

	// Run the operations of a script, as the tool of the original takes them: f draws and keeps the
	// digest of the picture, i<n> lets the player run n times, k<key> presses an arrow key of
	// Windows and lets it run once, and d x1:y1:x2:y2 presses the pointer, moves it, lets the
	// player run, releases it and lets it run once more.
	static void runScript(Rig &rig, const char *ops, Hash kind, Common::Array<Common::String> &digests) {
		QuickTimeVr::Player &player = *rig.player;
		player.setKeysEnabled(true);

		for (const char *p = ops; *p;) {
			char op = *p++;

			if (op == 'f') {
				player.draw(rig.surface);
				digests.push_back(digestOf(rig, kind));
			} else if (op == 'i') {
				int count = readNumber(p);
				for (int n = 0; n < (count > 0 ? count : 1); n++)
					player.idle();
			} else if (op == 'k') {
				int key = readNumber(p);
				player.handleEvent(QuickTimeVrLegacyTest::keyEvent(QuickTimeVrLegacyTest::arrowKey(key)));
				player.idle();
			} else if (op == 'd') {
				int v[4];
				for (int n = 0; n < 4; n++) {
					v[n] = readNumber(p);
					if (*p == ':')
						p++;
				}

				player.handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONDOWN, v[0], v[1]));
				player.handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, v[2], v[3]));
				player.idle();
				player.handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONUP, v[2], v[3]));
				player.idle();
			}

			if (*p == ',')
				p++;
		}
	}

	// The lines of a tab separated file.
	static void readLines(const Common::String &path, Common::Array<Common::Array<Common::String> > &rows) {
		Common::Array<byte> bytes;
		if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
			return;

		Common::Array<Common::String> row;
		Common::String field;
		for (uint i = 0; i < bytes.size(); i++) {
			if (bytes[i] == '\t' || bytes[i] == '\n') {
				row.push_back(field);
				field.clear();

				if (bytes[i] == '\n') {
					rows.push_back(row);
					row.clear();
				}
			} else {
				field += (char)bytes[i];
			}
		}
	}

	static Common::String moviePath(const char *movie) {
		return QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES") + "/qt2.12_qtvr32/" + movie;
	}

public:
	// The scripted run of the original on every panorama: the first picture, a drag with the
	// pointer pressed at the middle of the view and moved up and to the right, and a step to the
	// right of the arrow key.
	void testFramesAgainstTheOriginal() {
		Common::String refs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_REFS");
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty() || refs.empty())
			return;

		QuickTimeLegacyVideoTest::World world;
		Common::Array<Common::Array<Common::String> > rows;
		readLines(refs + "/legacy_frames.tsv", rows);

		uint compared = 0;
		uint different = 0;
		for (uint i = 1; i + 2 < rows.size(); i++) {
			const Common::Array<Common::String> &row = rows[i];
			if (row.size() < 8 || row[2] != "320" || row[5] != "0")
				continue;

			// The objects are not panoramas: their frames belong to the movie.
			if (row[1] == "KEYW_ITA.MOV" || row[1].hasPrefix("Crane") || row[1].hasPrefix("Leveled"))
				continue;

			Rig rig(moviePath(row[1].c_str()), 32);
			TSM_ASSERT(row[1].c_str(), rig.ok());
			if (!rig.ok())
				continue;

			Common::Array<Common::String> digests;
			runScript(rig, row[4].c_str(), kMd5Rgb, digests);
			TSM_ASSERT_EQUALS(row[1].c_str(), digests.size(), 3u);

			for (uint k = 0; k < digests.size() && k < 3; k++) {
				compared++;
				if (digests[k] != rows[i + k][7]) {
					different++;
					TS_WARN(Common::String::format("%s frame %u: %s instead of %s", row[1].c_str(), k, digests[k].c_str(), rows[i + k][7].c_str()).c_str());
				}
			}
		}

		TS_ASSERT(compared >= 60);
		TS_ASSERT_EQUALS(different, 0u);
	}

	// The same script at a display of 5-5-5 words, at 256 colours and at 24 bits, for ten movies;
	// the expected hashes of the first two are the ones that the tool of the original prints, those
	// of the last the md5 of the bytes of its pictures.
	void testDepthsAgainstTheOriginal() {
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty())
			return;

		struct DepthCase {
			const char *movie;
			const char *words[3];
			const char *colors[3];
			const char *rgb[3];
		};

		static const DepthCase cases[] = {
			{"QTVR/ARCHIVE.MOV",
				{"a20e0326", "8306185f", "bf54a226"},
				{"4d8a53f8", "a622e58f", "0d640cca"},
				{"124a8f055d5030283adfbb05f0fe6a97", "b72b5f006ba4acb1a336b10b5e0f0edd", "ef72a12781344f328639bbbb464cfa08"}},
			{"QTVR/CORRIDOR.MOV",
				{"c1a5b866", "06a9315f", "5aebbe16"},
				{"16082f91", "f96adcc7", "9bcdaf60"},
				{"31881a94849782ac742e2d630b7d25df", "505e893e3480f687080b53841f3e9186", "211425603bb92a286d99f3c0f4d297f4"}},
			{"QTVR/DEEPPIT.MOV",
				{"a20df1dd", "55a9e6c5", "70a9ec6d"},
				{"a0be1a54", "b3f0ddf1", "d4473834"},
				{"97861357d03408956a283e34b45d5112", "c54072dabb31ea3a7c33ddf4994843e8", "65e8ad237ae86d85b59d08bf74e31758"}},
			{"QTVR/DOMESUN.MOV",
				{"20d24915", "9147ee67", "c54549d2"},
				{"e19a9326", "a8c8089b", "8a91db97"},
				{"02d389271dfe55cafb4ed64fed509c40", "ba7d52d02aacbcc3fed3ae1d747908e9", "1579485b9311f5b91e54eabb94981a7c"}},
			{"QTVR/ELEVATOR.MOV",
				{"83666d24", "6db6a62d", "918a6773"},
				{"09592ae1", "322873af", "36eb8d8b"},
				{"f0f0a5c78ad019d9cee0de80242af3bf", "e72b0efcaf4829dc4464bb5df1095afe", "34279f871bee7546ea636bce8b5b2c1e"}},
			{"QTVR/FNLREST.MOV",
				{"a5c96a14", "f3394423", "24f11d0b"},
				{"691221a4", "79c07507", "80b7e09c"},
				{"3e28c578dbfb900ecfa3959dc2ce11d3", "7028b06dcb0c74229564a031971392d9", "de13cee639b5b7183fd1a839216c9c24"}},
			{"QTVR/KING.MOV",
				{"199e5dfb", "d43b73f4", "75ef3f22"},
				{"71135305", "a7dacff7", "8e36ca95"},
				{"e85bbd2af423bfdd718f6a7df6e55211", "c31357ecf63ceb109718738a2faf4ce3", "425afe6b58e1b27f2993d66a158aff23"}},
			{"QTVR/SPIKE.MOV",
				{"0dc4f957", "6c1012b9", "87ea52b6"},
				{"2b47f520", "ff50dd59", "dd94e740"},
				{"41f138f9735511bbebd5a7544a11b3b9", "6a60ae3a184e513cd380401d083b62fa", "97938b0dd61b6b8a750343235977cf82"}},
			{"QTVR/WATER.MOV",
				{"a9809f21", "1cd7a105", "a1e32348"},
				{"d9304bba", "0916bd39", "6d50a9e7"},
				{"036e650068e4f58c223248a6a8fba6ad", "ae80ab53ee62101fa780fcf63ea0819e", "ddc472bf156441573829d54af2af7dcd"}},
			{"R37.MOV",
				{"be85771a", "f9f82b5a", "58264fd7"},
				{"fea24eaf", "78f05506", "0bb4c0ef"},
				{"6b408012b2fb1102b7fab07f615d6acd", "67250fa971dac9d342b841827aa7f520", "ebbcc5bf0a9392e1da045d246805abd0"}}
		};

		QuickTimeLegacyVideoTest::World world;
		for (uint c = 0; c < ARRAYSIZE(cases); c++) {
			for (int mode = 0; mode < 3; mode++) {
				Rig rig(moviePath(cases[c].movie), mode == 0 ? 15 : (mode == 1 ? 8 : 24));
				TSM_ASSERT(cases[c].movie, rig.ok());
				if (!rig.ok())
					continue;

				Common::Array<Common::String> digests;
				runScript(rig, "f,d160:120:230:90,i3,f,k39,i2,f", mode == 0 ? kFnvWords : (mode == 1 ? kFnvColors : kMd5Rgb), digests);
				TSM_ASSERT_EQUALS(cases[c].movie, digests.size(), 3u);

				for (uint k = 0; k < digests.size() && k < 3; k++) {
					const char *expected = mode == 0 ? cases[c].words[k] : (mode == 1 ? cases[c].colors[k] : cases[c].rgb[k]);
					TSM_ASSERT_EQUALS(cases[c].movie, digests[k], Common::String(expected));
				}
			}
		}
	}

	// Drags in every direction, the arrow keys and a click on a link of R37, against what the
	// original draws. The scripts press the pointer more than once, which the tool of the original
	// does with the button of its host still held: the drags of the cases begin where there is no
	// hot spot.
	void testScriptsAgainstTheOriginal() {
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty())
			return;

		struct ScriptCase {
			const char *movie;
			const char *ops;
			const char *md5[8];
		};

		static const ScriptCase cases[] = {
			{"QTVR/CORRIDOR.MOV",
				"f,d160:120:300:230,i3,f,d160:120:20:10,i3,f,k37,k37,k38,k40,f,d100:200:100:20,i2,d100:200:100:20,i2,f,k38,k38,k38,k38,k38,f",
				{"b35e44567ef3a17da2b2980478f370e9", "9cda0b0624317d85db843f3fff8275cd", "9cda0b0624317d85db843f3fff8275cd",
				 "9e3edf4f173a857b326544e282487fa6", "c4580c2170566a61824f756c8cfb05ce", "c4580c2170566a61824f756c8cfb05ce"}},
			{"QTVR/DEEPPIT.MOV",
				"f,d160:120:300:230,i3,f,d160:120:20:10,i3,f,k37,k37,k38,k40,f,d100:200:100:20,i2,d100:200:100:20,i2,f,k38,k38,k38,k38,k38,f",
				{"9fb5d149fabb568954e08e8472a07a1b", "ed0693419db186e966075a07a131af89", "ed0693419db186e966075a07a131af89",
				 "296b670664b27161d765ed93be19b1ed", "bebbbf9dca126cb1e08517831b28bb42", "bebbbf9dca126cb1e08517831b28bb42"}},
			{"QTVR/SPIKE.MOV",
				"f,d160:120:300:230,i3,f,d160:120:20:10,i3,f,k37,k37,k38,k40,f,d100:200:100:20,i2,d100:200:100:20,i2,f,k38,k38,k38,k38,k38,f",
				{"45af303df188b88c2354502f90ee1638", "427a51d30ac41a8cf37f9f194595fc34", "427a51d30ac41a8cf37f9f194595fc34",
				 "b5b6fd4f776084da5e1f27a9bba58716", "bd7a7b312c07ca88ea7e10aa70d348bb", "bd7a7b312c07ca88ea7e10aa70d348bb"}},
			{"QTVR/ELEVATOR.MOV",
				"f,d160:120:300:230,i3,f,d160:120:20:10,i3,f,k37,k37,k38,k40,f,d100:200:100:20,i2,d100:200:100:20,i2,f,k38,k38,k38,k38,k38,f",
				{"cd70d3b9e299c190224fa8d17e292296", "2d972e4d60ed9ac35d7e62b95ac0dc66", "2d972e4d60ed9ac35d7e62b95ac0dc66",
				 "250a0692f4582568f65d957542563299", "ebc6197fb39e66c2520afcc7841a135b", "ebc6197fb39e66c2520afcc7841a135b"}},
			{"R37.MOV",
				"f,k37,k37,k37,k37,k37,k37,k37,k37,k37,k37,k37,k37,k37,k37,k37,k37,f,d56:144:56:144,i2,f",
				{"788c80ded547de1eeead021e17042efb", "67eaf61d1ae128a7354e255dc7f8b2e7", "3c94adcd67698acf59710b33a6c0743c"}}
		};

		QuickTimeLegacyVideoTest::World world;
		for (uint c = 0; c < ARRAYSIZE(cases); c++) {
			Rig rig(moviePath(cases[c].movie), 32);
			TSM_ASSERT(cases[c].movie, rig.ok());
			if (!rig.ok())
				continue;

			Common::Array<Common::String> digests;
			runScript(rig, cases[c].ops, kMd5Rgb, digests);

			uint expectedCount = 0;
			while (expectedCount < ARRAYSIZE(cases[c].md5) && cases[c].md5[expectedCount])
				expectedCount++;

			TSM_ASSERT_EQUALS(cases[c].movie, digests.size(), expectedCount);
			for (uint k = 0; k < digests.size() && k < expectedCount; k++)
				TSM_ASSERT_EQUALS(cases[c].movie, digests[k], Common::String(cases[c].md5[k]));
		}
	}

	// The picture at 16 bits has the colours of the one at 32 to 5-6-5 bits: nothing of the
	// original draws it, so it is held to the colours of the other (the bytes of a 24-bit picture
	// are in another order than those of the 32-bit one, which the averaging of the original rounds
	// in another way).
	void testSixteenBitColors() {
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty())
			return;

		QuickTimeLegacyVideoTest::World world;
		Rig full(moviePath("QTVR/CORRIDOR.MOV"), 32);
		Rig words(moviePath("QTVR/CORRIDOR.MOV"), 16);
		TS_ASSERT(full.ok() && words.ok());
		if (!full.ok() || !words.ok())
			return;

		full.player->draw(full.surface);
		words.player->draw(words.surface);

		uint64 sum = 0;
		for (int y = 0; y < 240; y++) {
			for (int x = 0; x < 320; x++) {
				byte r32, g32, b32, r16, g16, b16;
				colorAt(full.surface, x, y, r32, g32, b32);
				colorAt(words.surface, x, y, r16, g16, b16);
				sum += (uint)ABS((int)r32 - (int)r16) + (uint)ABS((int)g32 - (int)g16) + (uint)ABS((int)b32 - (int)b16);
			}
		}

		TS_ASSERT(sum < 76800ull * 3 * 3);
		TS_ASSERT(sum > 0);
	}

	// The original draws the picture as a bitmap of true colour and leaves the reduction to the
	// colours of the display to the device, so a display of 1, 2 or 4 bits has a player too
	void testDisplaysOfTheLowDepths() {
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty())
			return;

		QuickTimeLegacyVideoTest::World world;
		for (uint depth = 1; depth <= 4; depth *= 2) {
			Rig rig(moviePath("QTVR/CORRIDOR.MOV"), depth);
			TS_ASSERT(rig.file.ok());
			TS_ASSERT(rig.ok());
			if (rig.ok())
				TS_ASSERT(rig.player->draw(rig.surface));
		}
	}

	// The nodes of R37 and the hot spots of the first one.
	void testNodesAndHotSpots() {
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty())
			return;

		QuickTimeLegacyVideoTest::World world;
		Rig rig(moviePath("R37.MOV"), 32);
		TS_ASSERT(rig.ok());
		if (!rig.ok())
			return;

		QuickTimeVr::Player &player = *rig.player;
		TS_ASSERT_EQUALS(player.format(), QuickTimeVr::kFormatPanorama1);
		TS_ASSERT_EQUALS(player.nodeCount(), 24u);
		TS_ASSERT_EQUALS(player.nodeIdAt(0), 1u);
		TS_ASSERT_EQUALS(player.nodeIdAt(23), 24u);
		TS_ASSERT_EQUALS(player.nodeIdAt(24), 0u);
		TS_ASSERT_EQUALS(player.nodeId(), 1u);
		TS_ASSERT_EQUALS(player.nodeType(2), QuickTimeVr::kNodePanorama);
		TS_ASSERT_EQUALS(player.nodeType(99), (QuickTime::OSType)0);
		TS_ASSERT_EQUALS(rig.host.nodes, 1u);
		TS_ASSERT_EQUALS(rig.host.lastNode, 1u);

		const QuickTimeVr::NodeData *node = player.node();
		TS_ASSERT_EQUALS(node->name, Common::String("node1"));
		TS_ASSERT_EQUALS(node->hotSpots.size(), 5u);
		if (node->hotSpots.size() == 5) {
			TS_ASSERT_EQUALS(node->hotSpots[0].id, 150u);
			TS_ASSERT_EQUALS(node->hotSpots[0].name, Common::String("Open door R52"));
			TS_ASSERT_EQUALS(node->hotSpots[2].id, 211u);
			TS_ASSERT_EQUALS(node->hotSpots[2].type, QuickTimeVr::kHotSpotLink);
			TS_ASSERT_EQUALS(node->hotSpots[2].link.nodeId, 2u);
			TS_ASSERT_EQUALS(node->hotSpots[2].bounds.left, 565);
			TS_ASSERT_EQUALS(node->hotSpots[2].bounds.top, 328);
		}

		TS_ASSERT_EQUALS(player.hotSpotAt(Common::Point(160, 120)), 150u);
		TS_ASSERT_EQUALS(player.hotSpotAt(Common::Point(300, 230)), 0u);
		TS_ASSERT_EQUALS(player.hotSpotType(211), QuickTimeVr::kHotSpotLink);
		TS_ASSERT_EQUALS(player.hotSpotType(99), (QuickTime::OSType)0);
	}

	// Going to a node, with the host that may refuse it, and by a link.
	void testGoingToNodes() {
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty())
			return;

		QuickTimeLegacyVideoTest::World world;
		Rig rig(moviePath("R37.MOV"), 32);
		TS_ASSERT(rig.ok());
		if (!rig.ok())
			return;

		QuickTimeVr::Player &player = *rig.player;
		TS_ASSERT_EQUALS(player.goToNode(2, 0, nullptr), QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(player.nodeId(), 2u);
		TS_ASSERT_EQUALS(rig.host.lastNode, 2u);
		TS_ASSERT_EQUALS(rig.host.nodes, 2u);

		TS_ASSERT_EQUALS(player.goToNode(QuickTimeVr::kNodeIdBack, 0, nullptr), QuickTimeVr::kErrNodeNotFound);
		TS_ASSERT_EQUALS(player.goToNode(99, 0, nullptr), QuickTimeVr::kErrNodeNotFound);

		rig.host.refuse = true;
		TS_ASSERT_EQUALS(player.goToNode(3, 0, nullptr), QuickTimeVr::kErrUserCanceled);
		TS_ASSERT_EQUALS(player.nodeId(), 2u);

		rig.host.refuse = false;
		TS_ASSERT_EQUALS(player.goToNode(QuickTimeVr::kNodeIdDefault, 0, nullptr), QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(player.nodeId(), 1u);

		// The view that is asked for is the one that the node is entered with.
		QuickTimeVr::ViewState view;
		view.pan = 1.0f;
		view.tilt = 0.1f;
		view.fieldOfView = 0.8f;
		TS_ASSERT_EQUALS(player.goToNode(4, 7, &view), QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(player.nodeId(), 4u);
		TS_ASSERT(ABS(player.pan() - 57.29578f) < 0.01f);
		TS_ASSERT(ABS(player.tilt() - 5.72958f) < 0.01f);
		TS_ASSERT(ABS(player.fieldOfView() - 45.83662f) < 0.01f);

		// A link takes the view to its node; a number that is not a hot spot does nothing.
		TS_ASSERT_EQUALS(player.goToNode(1, 0, nullptr), QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(player.triggerHotSpot(99), QuickTimeVr::kErrBadHotSpot);
		rig.host.refuse = true;
		TS_ASSERT_EQUALS(player.triggerHotSpot(211), QuickTimeVr::kErrUserCanceled);
		TS_ASSERT_EQUALS(player.nodeId(), 1u);

		rig.host.refuse = false;
		TS_ASSERT_EQUALS(player.triggerHotSpot(211), QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(player.nodeId(), 2u);
	}

	// The angles of a view, in degrees and in radians, and what limits them.
	void testViewAngles() {
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty())
			return;

		QuickTimeLegacyVideoTest::World world;
		Rig rig(moviePath("QTVR/CORRIDOR.MOV"), 32);
		TS_ASSERT(rig.ok());
		if (!rig.ok())
			return;

		QuickTimeVr::Player &player = *rig.player;
		TS_ASSERT_EQUALS(player.angularUnits(), QuickTimeVr::kUnitsDegrees);
		TS_ASSERT_EQUALS(player.pan(), 0.0f);
		TS_ASSERT_EQUALS(player.tilt(), 0.0f);
		TS_ASSERT_EQUALS(player.fieldOfView(), 50.0f);

		float minimum, maximum;
		TS_ASSERT_EQUALS(player.getLimits(QuickTimeVr::kViewPan, minimum, maximum), QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(minimum, 0.0f);
		TS_ASSERT_EQUALS(maximum, 360.0f);
		TS_ASSERT_EQUALS(player.getLimits(QuickTimeVr::kViewTilt, minimum, maximum), QuickTimeVr::kErrNone);
		TS_ASSERT(ABS(minimum + 44.0226f) < 0.001f);
		TS_ASSERT(ABS(maximum - 44.0226f) < 0.001f);
		TS_ASSERT_EQUALS(player.getLimits(QuickTimeVr::kViewFieldOfView, minimum, maximum), QuickTimeVr::kErrNone);
		TS_ASSERT(ABS(minimum - 2.0f) < 0.001f);
		TS_ASSERT(ABS(maximum - 88.0452f) < 0.001f);
		TS_ASSERT_EQUALS(player.getLimits(QuickTimeVr::kViewCenterH, minimum, maximum), QuickTimeVr::kErrUnimplemented);

		// A value that is read back is rounded down to 1/65536 of a degree.
		TS_ASSERT_EQUALS(player.setPan(30.0f), QuickTimeVr::kErrNone);
		TS_ASSERT(ABS(player.pan() - 30.0f) < 0.0001f);
		TS_ASSERT(player.pan() <= 30.0f);
		TS_ASSERT_EQUALS(player.setTilt(10.0f), QuickTimeVr::kErrNone);
		TS_ASSERT(ABS(player.tilt() - 10.0f) < 0.0001f);
		TS_ASSERT_EQUALS(player.setFieldOfView(60.0f), QuickTimeVr::kErrNone);
		TS_ASSERT(ABS(player.fieldOfView() - 60.0f) < 0.001f);

		// A tilt that the picture cannot show is brought back, and the pan that turns all the way
		// round wraps.
		player.setTilt(80.0f);
		TS_ASSERT(player.tilt() < 45.0f);
		player.setPan(400.0f);
		TS_ASSERT(ABS(player.pan() - 40.0f) < 0.001f);

		player.setAngularUnits(QuickTimeVr::kUnitsRadians);
		TS_ASSERT_EQUALS(player.angularUnits(), QuickTimeVr::kUnitsRadians);
		player.setPan(0.5f);
		TS_ASSERT(ABS(player.pan() - 0.5f) < 0.0001f);
		TS_ASSERT_EQUALS(player.getLimits(QuickTimeVr::kViewPan, minimum, maximum), QuickTimeVr::kErrNone);
		TS_ASSERT(ABS(maximum - 6.2831855f) < 0.0001f);

		// A panorama has no centre of its view and no frame of an object.
		TS_ASSERT_EQUALS(player.setViewCenter(0.0f, 0.0f), QuickTimeVr::kErrUnimplemented);

		QuickTimeVr::ObjectFrame frame;
		TS_ASSERT(!player.objectFrame(frame));
	}

	// The pointer over a hot spot: the host is told, the name shows and the cursor of the kind of
	// hot spot is the one.
	void testHotSpotCallbacks() {
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty())
			return;

		QuickTimeLegacyVideoTest::World world;
		Rig rig(moviePath("R37.MOV"), 32);
		TS_ASSERT(rig.ok());
		if (!rig.ok())
			return;

		QuickTimeVr::Player &player = *rig.player;
		player.handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, 160, 120));
		player.idle();
		TS_ASSERT_EQUALS(rig.host.lastHotSpot, 150u);
		TS_ASSERT_EQUALS(rig.host.lastHotSpotEvent, QuickTimeVr::kHotSpotEnter);
		TS_ASSERT_EQUALS(rig.host.status, Common::String("Open door R52"));
		TS_ASSERT_EQUALS(rig.host.lastCursor.resourceId, 493);
		TS_ASSERT_EQUALS(player.cursor().resourceId, 493);

		player.handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, 300, 230));
		player.idle();
		TS_ASSERT_EQUALS(rig.host.lastHotSpot, 150u);
		TS_ASSERT_EQUALS(rig.host.lastHotSpotEvent, QuickTimeVr::kHotSpotLeave);
		TS_ASSERT(rig.host.status.empty());
		TS_ASSERT_EQUALS(rig.host.lastCursor.resourceId, 480);
	}

	// The arrow keys turn the view only when the keys are on, and a drag shows the cursor of its
	// direction.
	void testKeysAndDrag() {
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty())
			return;

		QuickTimeLegacyVideoTest::World world;
		Rig rig(moviePath("QTVR/CORRIDOR.MOV"), 32);
		TS_ASSERT(rig.ok());
		if (!rig.ok())
			return;

		QuickTimeVr::Player &player = *rig.player;
		TS_ASSERT(!player.handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_LEFT)));
		TS_ASSERT_EQUALS(player.pan(), 0.0f);

		player.setKeysEnabled(true);
		TS_ASSERT(player.handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_LEFT)));
		TS_ASSERT(player.pan() > 1.0f);
		TS_ASSERT(player.pan() < 10.0f);
		TS_ASSERT(player.needsDraw());

		float panAfterLeft = player.pan();
		TS_ASSERT(player.handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_RIGHT)));
		TS_ASSERT(ABS(player.pan()) < 0.01f);
		TS_ASSERT(panAfterLeft > 0.0f);

		TS_ASSERT(!player.handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_a)));

		// The pointer pressed and moved to the right turns the view, step by step as the player
		// runs.
		player.handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, 160, 120));
		player.handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 160, 120));
		player.handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, 260, 120));
		float before = player.pan();
		player.idle();
		float afterOne = player.pan();
		player.idle();
		float afterTwo = player.pan();
		TS_ASSERT(afterOne != before);
		TS_ASSERT(afterTwo != afterOne);
		TS_ASSERT(rig.host.lastCursor.resourceId >= 510 && rig.host.lastCursor.resourceId < 570);

		player.handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONUP, 260, 120));
		player.idle();
		TS_ASSERT_EQUALS(player.pan(), afterTwo);
	}

	// With the shift key held the view zooms in at every step of the player and with the control
	// key out, with both nothing.
	void testZoomKeys() {
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty())
			return;

		QuickTimeLegacyVideoTest::World world;
		Rig rig(moviePath("QTVR/CORRIDOR.MOV"), 32);
		TS_ASSERT(rig.ok());
		if (!rig.ok())
			return;

		QuickTimeVr::Player &player = *rig.player;
		player.handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, 160, 120));

		float start = player.fieldOfView();
		rig.host.setModifiers(Common::KBD_SHIFT);
		player.idle();
		float zoomedIn = player.fieldOfView();
		TS_ASSERT(zoomedIn < start);
		TS_ASSERT(ABS(start - zoomedIn - 3.0f) < 0.05f);

		rig.host.setModifiers(Common::KBD_CTRL);
		player.idle();
		player.idle();
		TS_ASSERT(player.fieldOfView() > zoomedIn);

		float zoomedOut = player.fieldOfView();
		rig.host.setModifiers(Common::KBD_CTRL | Common::KBD_SHIFT);
		player.idle();
		TS_ASSERT_EQUALS(player.fieldOfView(), zoomedOut);

		rig.host.setModifiers(0);
		player.idle();
		TS_ASSERT_EQUALS(player.fieldOfView(), zoomedOut);
	}

	// A movie whose header was damaged is played as far as it can be, or not at all: nothing here
	// may crash.
	void testDamagedMovies() {
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty())
			return;

		QuickTimeLegacyVideoTest::World world;
		QuickTimeVrLegacyTest::LoadedFile original(moviePath("QTVR/CORRIDOR.MOV"), QuickTime::kVersion2_12);
		TS_ASSERT(original.ok());
		if (!original.ok())
			return;

		static const uint flips[] = {1, 3, 8, 24};
		uint played = 0;

		for (uint seed = 0; seed < 160; seed++) {
			Common::Array<byte> bytes = original.bytes();
			QuickTimeVrLegacyTest::damageMovieAtom(bytes, seed, flips[seed % ARRAYSIZE(flips)]);

			QuickTimeVrLegacyTest::LoadedFile file(bytes, QuickTime::kVersion2_12);
			if (!file.ok())
				continue;

			QuickTime::Version version = QuickTime::kVersion2_12;
			QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(seed % 3 == 0 ? 8 : (seed % 3 == 1 ? 16 : 32));
			QuickTimeVrLegacyTest::MovieTileDecoder decoder(file);
			ScriptedHost host;
			Graphics::ManagedSurface surface(320, 240, display.frameFormat());
			memset(surface.getPixels(), 0, (size_t)surface.pitch * surface.h);

			QuickTimeVr::PlayerOptions options;
			options.version = version;
			options.source = &file.source();
			options.tiles = &decoder;
			options.host = &host;
			options.display = &display;
			options.viewRect = Common::Rect(320, 240);

			Common::ScopedPtr<QuickTimeVr::Player> player(QuickTimeVr::createLegacyPlayer(options, QuickTimeVr::kPlayerLegacyPanorama));
			if (!player)
				continue;

			played++;
			player->setKeysEnabled(true);
			player->draw(surface);
			player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, 160, 120));
			player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 160, 120));
			player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, 20, 230));
			player->idle();
			player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONUP, 20, 230));
			player->idle();
			player->handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_LEFT));
			player->handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_UP));
			player->draw(surface);

			float pan, tilt;
			player->pointToAngles(Common::Point(10, 10), pan, tilt);
			player->hotSpotAt(Common::Point(160, 120));
			player->update(QuickTimeVr::kImagingStatic);
			player->setPan(500.0f);
			player->setTilt(-500.0f);
			player->setFieldOfView(1000.0f);
			player->draw(surface);
			player->goToNode(QuickTimeVr::kNodeIdDefault, 0, nullptr);
			player->goToNode(7, 0, nullptr);
			player->draw(surface);
		}

		// Most of the damage is to numbers that do not matter to the player.
		TS_ASSERT(played > 20);
	}

	// A press on a link that is let go at once, on the spot, follows the link; one that is held for
	// more than half a second is a drag that has not moved, and follows nothing.
	void testClickOnALink() {
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty())
			return;

		QuickTimeLegacyVideoTest::World world;
		for (int hold = 0; hold < 2; hold++) {
			Rig rig(moviePath("R37.MOV"), 32);
			TS_ASSERT(rig.ok());
			if (!rig.ok())
				return;

			QuickTimeVr::Player &player = *rig.player;
			player.setPan(90.0f);
			player.update(QuickTimeVr::kImagingStatic);
			TS_ASSERT_EQUALS(player.hotSpotAt(Common::Point(56, 144)), 211u);

			player.handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, 56, 144));
			player.handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 56, 144));
			if (hold) {
				rig.host.advance(600);
				player.idle();
			}

			player.handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONUP, 56, 144));
			player.idle();
			TS_ASSERT_EQUALS(player.nodeId(), hold ? 1u : 2u);
		}

		// A press that is moved away from the link is a drag, and a link is not followed by it.
		Rig rig(moviePath("R37.MOV"), 32);
		TS_ASSERT(rig.ok());
		if (!rig.ok())
			return;

		QuickTimeVr::Player &player = *rig.player;
		player.setPan(90.0f);
		player.update(QuickTimeVr::kImagingStatic);
		player.handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, 56, 144));
		player.handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 56, 144));
		player.handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, 120, 144));
		player.idle();
		player.handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONUP, 120, 144));
		player.idle();
		TS_ASSERT_EQUALS(player.nodeId(), 1u);
	}

	// A redraw with the transition on turns the view from where it was to where it is, one picture at every idle, and ends in the
	// picture that a plain redraw gives.
	void testTransitionTurnsTheView() {
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty())
			return;

		QuickTimeLegacyVideoTest::World world;
		Rig plain(moviePath("R37.MOV"), 32);
		Rig turned(moviePath("R37.MOV"), 32);
		TS_ASSERT(plain.ok() && turned.ok());
		if (!plain.ok() || !turned.ok())
			return;

		plain.player->setPan(90.0f);
		plain.player->update(QuickTimeVr::kImagingStatic);

		TS_ASSERT_EQUALS(turned.player->enableTransition(true), QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(turned.player->setTransitionProperty(QuickTimeVr::kTransitionSpeed, 2 << 16), QuickTimeVr::kErrNone);
		turned.player->setPan(0.0f);
		turned.player->update(QuickTimeVr::kImagingStatic);
		turned.player->setPan(90.0f);
		turned.player->update(QuickTimeVr::kImagingStatic);

		const float first = turned.player->pan();
		TS_ASSERT(first > 0.0f && first < 90.0f);

		turned.player->idle();
		TS_ASSERT(turned.player->pan() > first);

		for (int i = 0; i < 400; i++)
			turned.player->idle();

		const float settled = turned.player->pan() - plain.player->pan();
		TS_ASSERT(settled > -0.5f && settled < 0.5f);
	}

	// The numbers of the settings of the first generation: a level of resolution that the movie has
	// no track for is the next one down, a level that is too small to hold a picture gives no
	// player, and the number of rows that are kept in memory changes nothing that is drawn while
	// the rows that a view needs fit in it.
	void testSettings() {
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty())
			return;

		QuickTimeLegacyVideoTest::World world;
		static const char *const ops = "f,d160:120:230:90,i3,f,k39,i2,f";

		Rig plain(moviePath("QTVR/CORRIDOR.MOV"), 32);
		TS_ASSERT(plain.ok());
		if (!plain.ok())
			return;

		Common::Array<Common::String> expected;
		runScript(plain, ops, kMd5Rgb, expected);
		TS_ASSERT_EQUALS(expected.size(), 3u);

		static const uint32 rows[] = {0xFFFFFFFFu, 12, 6};
		for (uint i = 0; i < ARRAYSIZE(rows); i++) {
			Rig capped(moviePath("QTVR/CORRIDOR.MOV"), 32, 0, rows[i]);
			TS_ASSERT(capped.ok());
			if (!capped.ok())
				continue;

			Common::Array<Common::String> digests;
			runScript(capped, ops, kMd5Rgb, digests);
			TSM_ASSERT_EQUALS(Common::String::format("%u rows", (unsigned)rows[i]).c_str(), digests.size(), expected.size());
			for (uint k = 0; k < digests.size() && k < expected.size(); k++)
				TSM_ASSERT_EQUALS(Common::String::format("%u rows", (unsigned)rows[i]).c_str(), digests[k], expected[k]);
		}

		Rig lower(moviePath("QTVR/CORRIDOR.MOV"), 32, 3, 0);
		TS_ASSERT(lower.ok());
		if (lower.ok()) {
			Common::Array<Common::String> digests;
			runScript(lower, ops, kMd5Rgb, digests);
			TS_ASSERT_EQUALS(digests.size(), expected.size());
			for (uint k = 0; k < digests.size() && k < expected.size(); k++)
				TS_ASSERT_EQUALS(digests[k], expected[k]);
		}

		Rig degenerate(moviePath("R37.MOV"), 32, 1, 0);
		TS_ASSERT(degenerate.file.ok());
		TS_ASSERT(!degenerate.player);
	}
};
