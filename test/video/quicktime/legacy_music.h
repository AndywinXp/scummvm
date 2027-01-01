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

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/fs.h"
#include "common/ptr.h"
#include "test/system/null_osystem.h"

#include "test/video/quicktime/atoms_builder.h"
#include "test/video/quicktime/legacy_music_support.h"
#include "test/video/quicktime/legacy_video_support.h"
#include "video/quicktime/legacy/errors.h"

class QuickTimeLegacyMusicTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeMusicTest::Words Words;

	static void dump(const char *title, const Common::Array<QuickTimeMusicTest::SentMessage> &log) {
		Common::String text(title);
		for (uint i = 0; i < log.size(); i++)
			text += Common::String::format("\n  %u %08x", log[i].clock, log[i].message);
		TS_WARN(text.c_str());
	}

	static Common::Array<Common::String> splitLine(const Common::String &text, char separator) {
		Common::Array<Common::String> parts;
		uint start = 0;
		for (uint i = 0; i <= text.size(); i++) {
			if (i == text.size() || text[i] == separator) {
				if (i > start)
					parts.push_back(Common::String(text.c_str() + start, i - start));
				start = i + 1;
			}
		}
		return parts;
	}

	// The file of a movie that lies in the folder or below it
	static Common::SeekableReadStream *findMovie(const char *folder, const Common::String &name) {
		Common::FSList entries;
		Common::FSNode(Common::Path(folder, '/')).getChildren(entries, Common::FSNode::kListAll);
		for (uint i = 0; i < entries.size(); i++) {
			if (entries[i].isDirectory()) {
				Common::SeekableReadStream *found = findMovie(entries[i].getPath().toString('/').c_str(), name);
				if (found)
					return found;
			} else if (entries[i].getName() == name) {
				return entries[i].createReadStream();
			}
		}
		return nullptr;
	}

	// The rig of a test: one track and the player on it, with the model of the movie around it
	struct Rig {
		QuickTimeMusicTest::TuneMovie movie;
		QuickTimeMusicTest::Host host;
		QuickTimeMusicTest::RecordingOutput output;
		QuickTimeLegacy::MusicMedia player;
		QuickTimeMusicTest::MiniMovie model;

		Rig(const QuickTimeMusicTest::TuneSpec &spec, QuickTime::Version version = QuickTime::kVersion2_12) : movie(spec), host(version, movie.file),
				output(host._clock), player(host, movie.info, movie.track, &output), model(host, player, movie.info) {}
	};

	static QuickTimeMusicTest::TuneSpec plainTune() {
		using namespace QuickTimeMusicTest;

		TuneSpec spec;
		addInstrument(spec.header, 0, 1);
		Words sample;
		sample.push_back(note(0, 60, 100, 300));
		sample.push_back(rest(300));
		sample.push_back(note(0, 64, 90, 300));
		sample.push_back(rest(300));
		sample.push_back(endOfTune());
		spec.samples.push_back(sample);
		return spec;
	}

	void expectMessages(const char *what, const Common::Array<QuickTimeMusicTest::SentMessage> &log, const uint32 *clocks, const uint32 *messages, uint count) {
		TSM_ASSERT_EQUALS(what, log.size(), count);
		for (uint i = 0; i < count && i < log.size(); i++) {
			TSM_ASSERT_EQUALS(what, log[i].clock, clocks[i]);
			TSM_ASSERT_EQUALS(what, log[i].message, messages[i]);
		}
	}

public:
	// The first note sets the instrument on a channel; the end of a note and the start of the next
	// one come at the same time
	void testPlainTune() {
		for (int release = 0; release < 2; release++) {
			Rig rig(plainTune(), release ? QuickTime::kVersion2_12 : QuickTime::kVersion2_01);
			TS_ASSERT(rig.player.usable());
			rig.model.start();
			rig.model.run(1500, 5);

			const uint32 clocks[] = {1000, 1000, 1500, 1500, 2000};
			const uint32 messages[] = {0x0000C0, 0x643C90, 0x003C80, 0x5A4090, 0x004080};
			expectMessages("plain tune", rig.output.music(), clocks, messages, 5);
		}
	}

	void testNoOutputRuns() {
		using namespace QuickTimeMusicTest;

		TuneMovie movie(plainTune());
		Host host(QuickTime::kVersion2_12, movie.file);
		QuickTimeLegacy::MusicMedia player(host, movie.info, movie.track, nullptr);
		MiniMovie model(host, player, movie.info);

		model.start();
		model.run(1500, 5);
		TS_ASSERT(player.deviceOpen());
		model.setActive(false);
		TS_ASSERT(!player.deviceOpen());
	}

	// A player that has no device to play the music on answers what the toolbox answers to the question of the status of the movie
	void testStatusWithoutADevice() {
		using namespace QuickTimeMusicTest;

		TuneMovie movie(plainTune());
		Host host(QuickTime::kVersion2_12, movie.file);
		QuickTimeLegacy::MusicMedia without(host, movie.info, movie.track, nullptr);
		TS_ASSERT_EQUALS(without.status(), (int32)QuickTimeLegacy::kSoundSupportNotAvailable);

		RecordingOutput output(host._clock);
		QuickTimeLegacy::MusicMedia with(host, movie.info, movie.track, &output);
		TS_ASSERT_EQUALS(with.status(), QuickTime::kNoErr);
	}

	// The device is open only while the movie plays forward with a volume
	void testDeviceOpensAndCloses() {
		Rig rig(plainTune());

		TS_ASSERT(!rig.player.deviceOpen());
		rig.model.start();
		TS_ASSERT(rig.player.deviceOpen());
		rig.model.setRate(-0x10000);
		TS_ASSERT(!rig.player.deviceOpen());
		rig.model.setRate(0x10000);
		TS_ASSERT(rig.player.deviceOpen());
		rig.model.setVolume(0);
		TS_ASSERT(!rig.player.deviceOpen());
		rig.model.setVolume(0x100);
		TS_ASSERT(rig.player.deviceOpen());
		rig.model.setActive(false);
		TS_ASSERT(!rig.player.deviceOpen());
		rig.model.setActive(true);
		TS_ASSERT(rig.player.deviceOpen());
		rig.player.setEnabled(false);
		TS_ASSERT(!rig.player.enabled());
	}

	// A drum kit plays on the drum channel, the note comes from the instrument
	void testDrumKit() {
		using namespace QuickTimeMusicTest;

		TuneSpec spec;
		addInstrument(spec.header, 0, 0x4000 + 36);
		Words sample;
		sample.push_back(note(0, 60, 100, 100));
		sample.push_back(rest(900));
		sample.push_back(endOfTune());
		spec.samples.push_back(sample);

		Rig rig(spec);
		rig.model.start();
		rig.model.run(500, 5);

		const Common::Array<SentMessage> log = rig.output.music();
		TS_ASSERT_EQUALS(log.size(), 2u);
		if (log.size() == 2) {
			TS_ASSERT_EQUALS(log[0].message, 0x644699u);
			TS_ASSERT_EQUALS(log[1].message, 0x004689u);
		}
	}

	// Two parts with two instruments take two channels, each with its program change
	void testTwoInstruments() {
		using namespace QuickTimeMusicTest;

		TuneSpec spec;
		addInstrument(spec.header, 0, 1);
		addInstrument(spec.header, 1, 25);
		Words sample;
		sample.push_back(note(0, 60, 100, 100));
		sample.push_back(note(1, 62, 80, 100));
		sample.push_back(rest(900));
		sample.push_back(endOfTune());
		spec.samples.push_back(sample);

		Rig rig(spec);
		rig.model.start();
		rig.model.run(500, 5);

		const Common::Array<SentMessage> log = rig.output.music();
		TS_ASSERT_EQUALS(log.size(), 6u);
		if (log.size() == 6) {
			TS_ASSERT_EQUALS(log[0].message, 0x0000C0u);
			TS_ASSERT_EQUALS(log[1].message, 0x643C90u);
			TS_ASSERT_EQUALS(log[2].message, 0x0018C1u);
			TS_ASSERT_EQUALS(log[3].message, 0x503E91u);
		}
	}

	// The volume of the device is set when it opens and when the volume changes
	void testMasterVolume() {
		Rig rig(plainTune());

		rig.model.start();
		uint volumes = 0;
		for (uint i = 0; i < rig.output._log.size(); i++) {
			if (rig.output._log[i].sysEx && rig.output._log[i].message == 6)
				volumes++;
		}
		TS_ASSERT(volumes >= 1);

		rig.model.setVolume(128);
		uint after = 0;
		for (uint i = 0; i < rig.output._log.size(); i++) {
			if (rig.output._log[i].sysEx && rig.output._log[i].message == 6)
				after++;
		}
		TS_ASSERT(after > volumes);
	}

	// The master volume is the curve of the track volume on 14 bits: the values that the original
	// sets on its device for the same volumes
	void testMasterVolumeValues() {
		Rig rig(plainTune());

		rig.model.start();
		rig.model.setVolume(128);

		const Common::Array<QuickTimeMusicTest::SentMessage> &log = rig.output._log;
		uint last = log.size();
		while (last > 0 && !(log[last - 1].sysEx && log[last - 1].message == 6))
			last--;

		TS_ASSERT(last > 0);
		if (last > 0) {
			const uint32 level = (0xE05Bu * 0x3FFFu + 0x7FFFu) / 0xFFFFu;
			TS_ASSERT_EQUALS(log[last - 1].data[0], 0x7Fu);
			TS_ASSERT_EQUALS(log[last - 1].data[3], 0x01u);
			TS_ASSERT_EQUALS(log[last - 1].data[4], (byte)(level & 0x7F));
			TS_ASSERT_EQUALS(log[last - 1].data[5], (byte)(level >> 7));
		}

		// Zero takes the device off the track: the volume that the device had comes back
		rig.model.setVolume(0);
		last = log.size();
		while (last > 0 && !(log[last - 1].sysEx && log[last - 1].message == 6))
			last--;

		TS_ASSERT(last > 0);
		if (last > 0) {
			TS_ASSERT_EQUALS(log[last - 1].data[4], 0x7Fu);
			TS_ASSERT_EQUALS(log[last - 1].data[5], 0x7Fu);
		}
	}

	// Events that are not a tune, and tables that do not fit the file, are played without harm
	void testDamagedTracks() {
		using namespace QuickTimeMusicTest;

		QuickTimeTestAtoms::Random generator(12345);
		for (uint round = 0; round < 40; round++) {
			TuneSpec spec;
			addInstrument(spec.header, generator.below(3), 1 + generator.below(130));
			spec.header.push_back(generator.next() << 8);
			Words sample;
			sample.push_back(rest(2000));
			for (uint i = 0; i < 300; i++)
				sample.push_back(generator.next() << 8 | generator.below(256));
			sample.push_back(rest(2000));
			spec.samples.push_back(sample);
			spec.samples.push_back(sample);

			TuneMovie movie(spec);
			if (round % 4 == 1)
				movie.track.media.samples.sizes[1] = 100000;
			if (round % 4 == 2)
				movie.track.media.samples.declaredSamples = 0x7FFFFFFF;
			if (round % 4 == 3)
				movie.track.media.samples.chunkOffsets.clear();

			Host host(QuickTime::kVersion2_12, movie.file);
			RecordingOutput output(host._clock);
			QuickTimeLegacy::MusicMedia player(host, movie.info, movie.track, &output);
			if (!player.usable())
				continue;

			MiniMovie model(host, player, movie.info);
			model.start();
			model.run(5000, 5);
			model.setRate(0x20000);
			model.run(2000, 5);
			model.setTime(100);
			model.run(2000, 5);
		}
	}

	// A message with a data byte that has its top bit set does not reach the device
	void testInvalidDataIsDropped() {
		using namespace QuickTimeMusicTest;

		TuneSpec spec;
		addInstrument(spec.header, 0, 1);
		Words sample;
		sample.push_back(control(0, 1, 200, 3));
		sample.push_back(note(0, 60, 100, 100));
		sample.push_back(rest(900));
		sample.push_back(endOfTune());
		spec.samples.push_back(sample);

		Rig rig(spec);
		rig.model.start();
		rig.model.run(300, 5);

		const Common::Array<SentMessage> log = rig.output.music();
		for (uint i = 0; i < log.size(); i++)
			TS_ASSERT(((log[i].message >> 8) & 0x80) == 0 && ((log[i].message >> 16) & 0x80) == 0);
	}

	// Output of the original QuickTime for the same movie and the same calls, in the files of the
	// folder that QUICKTIME_MUSIC_REFS names: the first line holds the release (2 or 212), the name
	// of the movie, the script (see runScript) and the reading of the clock at the start of the
	// script, the others the messages, each with its time. The movies are looked for in the folder
	// that QUICKTIME_MUSIC_MOVIES names. The original runs on a clock that is not the one of the
	// test, so the messages must come in the same order and within 30 ms of the time of the
	// original.
	void testAgainstTheOriginal() {
		using namespace QuickTimeMusicTest;

		const char *refs = getenv("QUICKTIME_MUSIC_REFS");
		const char *movies = getenv("QUICKTIME_MUSIC_MOVIES");
		if (!refs || !movies)
			return;

		QuickTimeLegacyVideoTest::World world;
		Common::FSList files;
		Common::FSNode(Common::Path(refs, '/')).getChildren(files, Common::FSNode::kListFilesOnly);
		TS_ASSERT(!files.empty());

		for (uint i = 0; i < files.size(); i++) {
			Common::ScopedPtr<Common::SeekableReadStream> ref(files[i].createReadStream());
			if (!ref)
				continue;

			Common::String header = ref->readLine();
			Common::Array<Common::String> parts = splitLine(header, ' ');
			TSM_ASSERT_EQUALS(files[i].getName().c_str(), parts.size(), 4u);
			if (parts.size() != 4)
				continue;

			Common::Array<uint32> clocks;
			Common::Array<uint32> messages;
			uint32 end = 0;
			while (!ref->eos()) {
				Common::String line = ref->readLine();
				Common::Array<Common::String> fields = splitLine(line, ' ');
				if (fields.size() == 2 && fields[1] == "END") {
					end = (uint32)atoi(fields[0].c_str());
				} else if (fields.size() == 3 && fields[1] == "MIDI") {
					clocks.push_back((uint32)atoi(fields[0].c_str()));
					messages.push_back((uint32)strtoul(fields[2].c_str(), nullptr, 16));
				}
			}

			const Common::String &script = parts[2];
			Common::ScopedPtr<Common::SeekableReadStream> file(findMovie(movies, parts[1]));
			TSM_ASSERT(files[i].getName().c_str(), file);
			if (!file)
				continue;

			Bytes bytes;
			bytes.resize(file->size());
			file->read(bytes.data(), bytes.size());
			const QuickTime::Version version = parts[0] == "2" ? QuickTime::kVersion2_01 : QuickTime::kVersion2_12;
			Common::MemoryReadStream stream(bytes.data(), bytes.size());
			QuickTime::MovieInfo info;
			TS_ASSERT(QuickTime::parse(&stream, version, info));
			int index = -1;
			for (uint t = 0; t < info.tracks.size() && index < 0; t++) {
				if (info.tracks[t].media.kind == QuickTime::kMediaMusic)
					index = t;
			}
			if (index < 0)
				continue;

			Host host(version, bytes, (uint32)atoi(parts[3].c_str()));
			RecordingOutput output(host._clock);
			QuickTimeLegacy::MusicMedia player(host, info, info.tracks[index], &output);
			MiniMovie model(host, player, info);
			const Common::String lines = runScript(host, model, output, script.c_str());

			// Only what lies before the last 30 ms of the shorter run is compared
			Common::Array<Common::String> mine = splitLine(lines, '\n');
			Common::Array<uint32> myClocks;
			Common::Array<uint32> myMessages;
			uint32 myEnd = 0;
			for (uint l = 0; l < mine.size(); l++) {
				Common::Array<Common::String> fields = splitLine(mine[l], ' ');
				if (fields.size() == 2 && fields[1] == "END") {
					myEnd = (uint32)atoi(fields[0].c_str());
				} else if (fields.size() == 3) {
					myClocks.push_back((uint32)atoi(fields[0].c_str()));
					myMessages.push_back((uint32)strtoul(fields[2].c_str(), nullptr, 16));
				}
			}

			const uint32 cut = MIN(end, myEnd) - 30;
			uint a = 0;
			uint b = 0;
			while (a < clocks.size() && clocks[a] <= cut && b < myClocks.size() && myClocks[b] <= cut) {
				TSM_ASSERT_EQUALS(files[i].getName().c_str(), myMessages[b], messages[a]);
				TSM_ASSERT_LESS_THAN_EQUALS(files[i].getName().c_str(), myClocks[b] > clocks[a] ? myClocks[b] - clocks[a] : clocks[a] - myClocks[b], 30u);
				a++;
				b++;
			}

			// A message of the end of the compared part may be on the other side of its limit in
			// the other run
			const bool moreOfOurs = b < myClocks.size() && myClocks[b] <= cut && myClocks[b] + 8 < cut;
			const bool moreOfTheirs = a < clocks.size() && clocks[a] <= cut && clocks[a] + 8 < cut;
			TSM_ASSERT(files[i].getName().c_str(), !moreOfOurs && !moreOfTheirs);
		}
	}
};
