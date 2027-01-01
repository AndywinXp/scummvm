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

#include "audio/mixer.h"
#include "audio/mixer_intern.h"
#include "common/algorithm.h"
#include "common/memstream.h"
#include "common/stream.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_sound_support.h"

// What a host hears of a movie when it makes a sequence of calls on it, against what the original
// played for the same calls.
//
// The movies are a ramp (the sample of frame n is 1000 + n / 16), so the media position that is
// heard says where the sound comes from. A script is a list of calls separated by ';': a:<0|1>
// active, r:<hex> rate, t:<ticks> time, P:<hex> prepare at the time of the movie, h:<flags>:<mask>
// play hints, f:<hex> loop flags, v:<hex> volume, w:<ms> tasks every 5 ms for that long. The runs
// of a script are the stretches that are heard going forward (F), going backward (R) or holding one
// place (H), with the media position where each starts and ends; a row of the references has the
// runs that the original played, and the library has to play the same ones: the same directions in
// the same order, every run starting where the original's does within 90 ms. The original's sound
// hardware holds about 300 ms of sound that it has rendered, which the library does not have, so a
// run of the original goes on that much after the call that ends it: the starts are compared, not
// the ends.
//
// QUICKTIME_SOUND_SEQUENCE names the folder with seq_300.tsv, seq_412.tsv and seq_502.tsv (movie,
// label, script, runs) and seq_known.tsv (release, movie, label, reason: the scripts that the
// library plays another way, each with its reason; the test fails when one of them comes to match).
// Without the folder the tests pass at once.

namespace QuickTimeModernSoundSequenceTest {

struct Run {
	char kind;
	int start;
	int end;
	int first;
	int last;
};

struct Row {
	Common::String movie;
	Common::String label;
	Common::String script;
	Common::Array<Run> runs;
};

inline void split(const Common::String &text, char separator, Common::Array<Common::String> &parts) {
	Common::String current;
	for (uint i = 0; i < text.size(); i++) {
		if (text[i] == separator) {
			parts.push_back(current);
			current.clear();
		} else {
			current += text[i];
		}
	}

	parts.push_back(current);
}

inline int number(const Common::String &text, int base = 10) {
	int sign = 1;
	uint i = 0;
	if (i < text.size() && text[i] == '-') {
		sign = -1;
		i++;
	}

	int64 value = 0;
	for (; i < text.size(); i++) {
		const char c = text[i];
		int digit = -1;
		if (c >= '0' && c <= '9')
			digit = c - '0';
		else if (c >= 'a' && c <= 'f')
			digit = c - 'a' + 10;
		else if (c >= 'A' && c <= 'F')
			digit = c - 'A' + 10;

		if (digit < 0 || digit >= base)
			break;

		value = value * base + digit;
	}

	return (int)(sign * value);
}

inline bool readRows(const Common::String &path, Common::Array<Row> &rows) {
	Common::Array<byte> bytes;
	if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
		return false;

	Common::Array<Common::String> lines;
	split(Common::String((const char *)bytes.data(), bytes.size()), '\n', lines);
	for (uint i = 0; i < lines.size(); i++) {
		Common::Array<Common::String> f;
		split(lines[i], '\t', f);
		if (f.size() < 4)
			continue;

		Row row;
		row.movie = f[0];
		row.label = f[1];
		row.script = f[2];
		Common::Array<Common::String> runs;
		split(f[3], ';', runs);
		for (uint r = 0; r < runs.size(); r++) {
			Common::Array<Common::String> v;
			split(runs[r], ',', v);
			if (v.size() != 5)
				continue;

			Run run;
			run.kind = v[0][0];
			run.start = number(v[1]);
			run.end = number(v[2]);
			run.first = number(v[3]);
			run.last = number(v[4]);
			row.runs.push_back(run);
		}

		rows.push_back(row);
	}

	return true;
}

// The movie of a row: a ramp of twelve seconds at the rate of the sound hardware of the release,
// with or without the edits that show the first three seconds from the second one of the media,
// nothing for half a second, then three seconds from the seventh and two from the start
inline QuickTimeModernSoundTest::Bytes movieOf(const Common::String &name, uint32 rate) {
	QuickTimeModernSoundTest::SoundSpec spec;
	spec.format = "twos";
	spec.channels = 1;
	spec.bits = 16;
	spec.rate = rate;
	spec.frames = rate * 12;
	spec.framesPerChunk = rate / 4;
	spec.chunkBytes = spec.framesPerChunk * 2;
	for (uint32 i = 0; i < spec.frames; i++) {
		const int16 value = (int16)(1000 + i / 16);
		spec.data.push_back((byte)((value >> 8) & 0xFF));
		spec.data.push_back((byte)(value & 0xFF));
	}

	Common::Array<QuickTimeTestAtoms::EditSpec> edits;
	if (name == "ramp_edits") {
		edits.push_back(QuickTimeTestAtoms::EditSpec(1800, (int32)(2 * rate)));
		edits.push_back(QuickTimeTestAtoms::EditSpec(300, -1));
		edits.push_back(QuickTimeTestAtoms::EditSpec(1800, (int32)(7 * rate)));
		edits.push_back(QuickTimeTestAtoms::EditSpec(1200, 0));
	}

	return QuickTimeModernSoundTest::soundMovie(spec, edits);
}

class ScriptHost {
public:
	ScriptHost(QuickTime::Version version, uint32 rate, uint32 blockFrames) : rig(version), movie(nullptr), _rate(rate), _block(blockFrames),
			_mixer(rate, true, 1024), _nextBlockAt(0), _deviceFrames(0), _carry(0) {
		_mixer.setReady(true);
	}

	~ScriptHost() {
		_mixer.stopHandle(_handle);
	}

	bool open(const QuickTimeModernSoundTest::Bytes &file) {
		movie = rig.openFile(file);
		Audio::AudioStream *stream = movie ? movie->audioStream() : nullptr;
		if (!stream)
			return false;

		_mixer.playStream(Audio::Mixer::kPlainSoundType, &_handle, stream, -1, Audio::Mixer::kMaxChannelVolume, 0, DisposeAfterUse::NO, false, false);
		return true;
	}

	void play(const Common::String &script) {
		Common::Array<Common::String> ops;
		split(script, ';', ops);
		for (uint i = 0; i < ops.size(); i++)
			call(ops[i]);
	}

	QuickTimeModernMovieTest::Rig rig;
	QuickTimeModern::ModernMovie *movie;
	Common::Array<int16> heard;   // the left side of what the device took

private:
	void call(const Common::String &op) {
		if (op.size() < 2)
			return;

		const Common::String arg(op.c_str() + 2);
		switch (op[0]) {
		case 'a':
			movie->setActive(number(arg) != 0);
			break;
		case 'r':
			movie->setRate((QuickTime::Fixed)number(arg, 16));
			break;
		case 't':
			movie->setCurrentTime(number(arg));
			break;
		case 'P':
			movie->preroll(movie->getCurrentTime(), (QuickTime::Fixed)number(arg, 16));
			break;
		case 'h': {
			Common::Array<Common::String> v;
			split(arg, ':', v);
			if (v.size() == 2)
				movie->setPlayHints((uint32)number(v[0]), (uint32)number(v[1]));

			break;
		}
		case 'f': {
			const int flags = number(arg, 16);
			movie->setLoop((flags & 2) ? QuickTime::kLoopPalindrome : (flags & 1) ? QuickTime::kLoopNormal : QuickTime::kLoopNone);
			break;
		}
		case 'v':
			movie->setVolume((int16)number(arg, 16));
			break;
		case 'w':
			run((uint)number(arg));
			break;
		default:
			break;
		}
	}

	void run(uint ms) {
		for (uint done = 0; done < ms; done += 5) {
			rig.runtime().taskMovie(movie);

			_carry += _rate * 5.0 / 1000.0;
			const uint frames = (uint)_carry;
			_carry -= frames;
			_deviceFrames += frames;
			while (_nextBlockAt <= _deviceFrames) {
				Common::Array<int16> block;
				block.resize(_block * 2);
				_mixer.mixCallback((byte *)block.data(), _block * 4);
				for (uint i = 0; i < _block; i++)
					heard.push_back(block[2 * i]);

				_nextBlockAt += _block;
			}

			rig.clock.advance(5);
		}
	}

	uint32 _rate;
	uint32 _block;
	Audio::MixerImpl _mixer;
	Audio::SoundHandle _handle;
	uint64 _nextBlockAt;
	uint64 _deviceFrames;
	double _carry;
};

// The runs that a movie played: the media position of every 20 ms of sound (the median of the ramp
// values that the stretch holds) tells whether it goes forward, backward or stays, and the
// stretches that go the same way are one run; the ones that are shorter than 80 ms do not count and
// the ones that follow each other from the same place are joined
inline Common::Array<Run> runsOf(const Common::Array<int16> &heard, uint32 rate) {
	const uint bucket = rate * 20 / 1000;
	Common::Array<double> position;
	Common::Array<char> kind;
	bool hasPrevious = false;
	double previous = 0.0;
	for (uint i = 0; i + bucket <= heard.size(); i += bucket) {
		Common::Array<int> values;
		for (uint k = 0; k < bucket; k++) {
			if (heard[i + k] >= 600 && heard[i + k] < 32000)
				values.push_back(heard[i + k]);
		}

		if (values.size() < bucket / 4) {
			position.push_back(0.0);
			kind.push_back('S');
			hasPrevious = false;
			continue;
		}

		Common::sort(values.begin(), values.end());
		const double median = values.size() % 2 ? values[values.size() / 2] : (values[values.size() / 2 - 1] + values[values.size() / 2]) / 2.0;
		const double ms = (median - 1000.0) * 16.0 * 1000.0 / rate;
		position.push_back(ms);
		if (!hasPrevious) {
			kind.push_back('?');
		} else {
			const double speed = (ms - previous) / 20.0;
			if (speed > 6.0 || speed < -6.0)
				kind.push_back('?');
			else if (speed < 0.08 && speed > -0.08)
				kind.push_back('H');
			else
				kind.push_back(speed > 0 ? 'F' : 'R');
		}

		previous = ms;
		hasPrevious = true;
	}

	for (uint i = 0; i < kind.size(); i++) {
		if (kind[i] == '?')
			kind[i] = i + 1 < kind.size() && kind[i + 1] != '?' ? kind[i + 1] : 'H';
	}

	for (uint i = 1; i + 1 < kind.size(); i++) {
		if (kind[i - 1] == kind[i + 1] && kind[i] != kind[i - 1])
			kind[i] = kind[i - 1];
	}

	Common::Array<Run> runs;
	for (uint i = 0; i < kind.size();) {
		uint j = i;
		while (j + 1 < kind.size() && kind[j + 1] == kind[i])
			j++;

		if (kind[i] != 'S') {
			Run run;
			run.kind = kind[i];
			run.start = (int)(i * 20);
			run.end = (int)(j * 20 + 20);
			run.first = (int)position[i];
			run.last = (int)position[j];
			runs.push_back(run);
		}

		i = j + 1;
	}

	Common::Array<Run> joined;
	for (uint i = 0; i < runs.size(); i++) {
		if (runs[i].end - runs[i].start < 80)
			continue;

		if (!joined.empty() && joined.back().kind == runs[i].kind && runs[i].start - joined.back().end <= 60 &&
				abs(runs[i].first - joined.back().last) <= 150) {
			joined.back().end = runs[i].end;
			joined.back().last = runs[i].last;
		} else {
			joined.push_back(runs[i]);
		}
	}

	return joined;
}

inline Common::String describe(const Common::Array<Run> &runs) {
	Common::String text;
	for (uint i = 0; i < runs.size(); i++)
		text += Common::String::format(" %c[%d..%d]%d>%d", runs[i].kind, runs[i].start, runs[i].end, runs[i].first, runs[i].last);

	return text;
}

inline bool sameRuns(const Common::Array<Run> &original, const Common::Array<Run> &ours) {
	if (original.size() != ours.size())
		return false;

	for (uint i = 0; i < original.size(); i++) {
		if (original[i].kind != ours[i].kind || abs(original[i].first - ours[i].first) > 90)
			return false;
	}

	return true;
}

} // End of namespace QuickTimeModernSoundSequenceTest

class QuickTimeModernSoundSequenceTestSuite : public CxxTest::TestSuite {
	static Common::String suffix(QuickTime::Version version) {
		return version == QuickTime::kVersion3_0 ? "300" : version == QuickTime::kVersion4_12 ? "412" : "502";
	}

	static const char *name(QuickTime::Version version) {
		return version == QuickTime::kVersion3_0 ? "3.0" : version == QuickTime::kVersion4_12 ? "4.1.2" : "5.02";
	}

	typedef QuickTimeModernSoundSequenceTest::Run Run;

	static bool plays(QuickTime::Version version, const QuickTimeModernSoundSequenceTest::Row &row, Common::Array<Run> &runs) {
		const uint32 rate = version == QuickTime::kVersion3_0 ? 22050 : 44100;
		QuickTimeModernSoundSequenceTest::ScriptHost host(version, rate, 1024);
		if (!host.open(QuickTimeModernSoundSequenceTest::movieOf(row.movie, rate)))
			return false;

		host.play(row.script);
		runs = QuickTimeModernSoundSequenceTest::runsOf(host.heard, rate);
		return true;
	}

	void check(QuickTime::Version version) {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_SOUND_SEQUENCE");
		if (folder.empty())
			return;

		Common::Array<QuickTimeModernSoundSequenceTest::Row> rows;
		if (!QuickTimeModernSoundSequenceTest::readRows(folder + "/seq_" + suffix(version) + ".tsv", rows))
			return;

		Common::Array<QuickTimeModernSoundSequenceTest::Row> known;
		Common::Array<Common::String> lines;
		Common::Array<byte> bytes;
		if (QuickTimeAtomsFiles::readWholeFile(folder + "/seq_known.tsv", bytes))
			QuickTimeModernSoundSequenceTest::split(Common::String((const char *)bytes.data(), bytes.size()), '\n', lines);

		for (uint i = 0; i < rows.size(); i++) {
			bool isKnown = false;
			Common::String reason;
			for (uint k = 0; k < lines.size(); k++) {
				Common::Array<Common::String> f;
				QuickTimeModernSoundSequenceTest::split(lines[k], '\t', f);
				if (f.size() >= 4 && f[0] == suffix(version) && f[1] == rows[i].movie && f[2] == rows[i].label) {
					isKnown = true;
					reason = f[3];
				}
			}

			Common::Array<Run> runs;
			if (!plays(version, rows[i], runs)) {
				TS_FAIL((Common::String(name(version)) + ": " + rows[i].label + " has no sound").c_str());
				continue;
			}

			const bool same = QuickTimeModernSoundSequenceTest::sameRuns(rows[i].runs, runs);
			if (same && isKnown)
				TS_FAIL((Common::String(name(version)) + ": " + rows[i].label + " is played like the original now, it was: " + reason).c_str());
			else if (!same && !isKnown)
				TS_FAIL((Common::String(name(version)) + ": " + rows[i].movie + " " + rows[i].label + " is not played like the original: " + rows[i].script +
					"\n  original:" + QuickTimeModernSoundSequenceTest::describe(rows[i].runs) +
					"\n  library:" + QuickTimeModernSoundSequenceTest::describe(runs)).c_str());
		}
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_runs_of_the_scripts_at_3_0_are_the_ones_of_the_original() {
		check(QuickTime::kVersion3_0);
	}

	void test_the_runs_of_the_scripts_at_4_1_2_are_the_ones_of_the_original() {
		check(QuickTime::kVersion4_12);
	}

	void test_the_runs_of_the_scripts_at_5_02_are_the_ones_of_the_original() {
		check(QuickTime::kVersion5_02);
	}
};
