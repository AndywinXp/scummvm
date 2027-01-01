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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_TIMEBASE_SCRIPT_H
#define TEST_VIDEO_QUICKTIME_MODERN_TIMEBASE_SCRIPT_H

// A script is a list of calls on time bases and callbacks, one per line, run on a fixture; what the
// calls answer and what the procedures of the callbacks do is written as lines that start with
// "=>". The same scripts were played on the original QuickTime engine with a clock that only moves
// when a script says so, which is where the lines of the reference files come from.

#include "common/array.h"
#include "common/str.h"

#include "test/video/quicktime/modern_timebase_support.h"
#include "video/quicktime/modern/errors.h"

namespace QuickTimeModernTimeBaseTest {

class Script {
public:
	static const uint kLimit = 64;

	explicit Script(Fixture &fixture) : _fixture(fixture), _out(nullptr), _offsets(false) {
		for (uint i = 0; i < kLimit; i++) {
			_timeBases[i] = nullptr;
			_callBacks[i] = nullptr;
			_owner[i] = 0;
			_context[i] = Context(this, (int)i);
		}
	}

	// The time of the clock, in microseconds, at which every script starts
	static int64 start() { return 5000000; }

	// Runs one line, adding the lines that it answers to `out`
	void run(const Common::String &line, Common::Array<Common::String> &out) {
		_out = &out;
		Common::Array<Common::String> t = split(line);
		if (t.empty())
			return;

		execute(t);
		_out = nullptr;
	}

private:
	struct Context {
		Script *script;
		int id;
		Context() : script(nullptr), id(0) {}
		Context(Script *s, int i) : script(s), id(i) {}
	};

	static Common::Array<Common::String> split(const Common::String &line) {
		Common::Array<Common::String> result;
		Common::String word;
		for (uint i = 0; i <= line.size(); i++) {
			if (i == line.size() || line[i] == ' ' || line[i] == '\t') {
				if (!word.empty())
					result.push_back(word);

				word.clear();
			} else {
				word += line[i];
			}
		}

		return result;
	}

	static int64 number(const Common::Array<Common::String> &t, uint i) {
		if (i >= t.size())
			return 0;

		const char *p = t[i].c_str();
		bool negative = false;
		if (*p == '-') {
			negative = true;
			p++;
		}

		uint64 value = 0;
		for (; *p >= '0' && *p <= '9'; p++)
			value = value * 10 + (uint64)(*p - '0');

		return negative ? (int64)((uint64)0 - value) : (int64)value;
	}

	int idOf(const QuickTimeModern::TimeBase *base) const {
		for (uint i = 0; i < kLimit; i++) {
			if (base && _timeBases[i] == base)
				return (int)i;
		}

		return -1;
	}

	QuickTimeModern::TimeBase *timeBase(int id) const {
		return id >= 0 && id < (int)kLimit ? _timeBases[id] : nullptr;
	}

	QuickTimeModern::TimeRecord record(const Common::Array<Common::String> &t, uint at) const {
		const int64 baseId = at + 2 < t.size() ? number(t, at + 2) : -1;
		return QuickTimeModern::TimeRecord(number(t, at), (QuickTime::TimeScale)number(t, at + 1), baseId >= 0 ? timeBase((int)baseId) : nullptr);
	}

	void print(const Common::String &text) {
		_out->push_back("=> " + text);
	}

	static void proc(QuickTimeModern::CallBack *callBack, void *refCon) {
		Context *context = static_cast<Context *>(refCon);
		Script *script = context->script;
		QuickTimeModern::TimeBase *base = script->_timeBases[script->_owner[context->id]];
		script->print(Common::String::format("fire %d tb%d %lld r=%d", context->id, script->_owner[context->id], (long long)base->getTime64(0),
			(int)base->rate()));
	}

	void execute(const Common::Array<Common::String> &t) {
		using namespace QuickTimeModern;
		const Common::String &op = t[0];
		const int id = (int)number(t, 1);
		TimeBase *tb = timeBase(id);

		if (op == "tb") {
			_timeBases[id] = _fixture.make();
			print(Common::String::format("tb %d %s", id, _timeBases[id] ? "ok" : "null"));
		} else if (op == "slave") {
			const TimeRecord zero(number(t, 4), (QuickTime::TimeScale)number(t, 5));
			tb->setMasterTimeBase(timeBase((int)number(t, 2)), t.size() > 4 ? &zero : nullptr);
		} else if (op == "end") {
			// the offset time bases go before the one they follow
			for (uint n = 0; n < kLimit; n++) {
				const uint i = _offsets ? kLimit - 1 - n : n;
				if (!_timeBases[i])
					continue;

				_fixture.set().dispose(_timeBases[i]);
				_timeBases[i] = nullptr;
				for (uint k = 0; k < kLimit; k++) {
					if (_owner[k] == (int)i)
						_callBacks[k] = nullptr;
				}
			}
		} else if (op == "disposetb") {
			for (uint i = 0; i < kLimit; i++) {
				if (_callBacks[i] && _owner[i] == id)
					_callBacks[i] = nullptr;
			}

			_fixture.set().dispose(tb);
			_timeBases[id] = nullptr;
		} else if (op == "step") {
			_fixture.advance(number(t, 1));
			_fixture.set().poll();
		} else if (op == "rate") {
			tb->setRate((QuickTime::Fixed)number(t, 2));
		} else if (op == "value") {
			tb->setValue((QuickTime::TimeValue)number(t, 2), (QuickTime::TimeScale)number(t, 3));
		} else if (op == "time") {
			tb->setTime(record(t, 2));
		} else if (op == "start") {
			tb->setStartTime(record(t, 2));
		} else if (op == "stop") {
			tb->setStopTime(record(t, 2));
		} else if (op == "flags") {
			tb->setFlags((uint16)number(t, 2));
		} else if (op == "cb") {
			TimeBase *owner = timeBase((int)number(t, 2));
			CallBack *callBack = owner ? owner->newCallBack((uint16)number(t, 3)) : nullptr;
			if (callBack) {
				_callBacks[id] = callBack;
				_owner[id] = (int)number(t, 2);
			}

			print(Common::String::format("cb %d %s", id, callBack ? "ok" : "null"));
		} else if (op == "when") {
			QuickTime::ComponentResult error = QuickTimeModern::kParamErr;
			if (_callBacks[id])
				error = _callBacks[id]->callMeWhen(proc, &_context[id], (int32)number(t, 2), number(t, 3), (QuickTime::TimeScale)number(t, 4));

			print(Common::String::format("when %d %d", id, (int)error));
		} else if (op == "cancel") {
			if (_callBacks[id])
				_callBacks[id]->cancel();
		} else if (op == "disposecb") {
			if (_callBacks[id])
				_timeBases[_owner[id]]->disposeCallBack(_callBacks[id]);

			_callBacks[id] = nullptr;
		} else if (op == "get") {
			TimeRecord r;
			const QuickTime::TimeValue value = tb->getTime((QuickTime::TimeScale)number(t, 2), &r);
			print(Common::String::format("get %d %d %lld %d %d", id, (int)value, (long long)r.value, (int)r.scale, idOf(r.base)));
		} else if (op == "status") {
			TimeRecord r;
			const int status = tb->status(&r);
			print(Common::String::format("status %d %d %lld %d", id, status, (long long)r.value, (int)r.scale));
		} else if (op == "rateq") {
			print(Common::String::format("rateq %d %d %d", id, (int)tb->rate(), (int)tb->effectiveRate()));
		} else if (op == "startq" || op == "stopq") {
			TimeRecord r;
			const QuickTime::TimeScale scale = (QuickTime::TimeScale)number(t, 2);
			const QuickTime::TimeValue value = op == "startq" ? tb->getStartTime(scale, &r) : tb->getStopTime(scale, &r);
			print(Common::String::format("%s %d %d %lld %d", op.c_str(), id, (int)value, (long long)r.value, (int)r.scale));
		} else if (op == "convert") {
			TimeRecord r = record(t, 2);
			tb->convertTime(r);
			print(Common::String::format("conv %d %lld %d %d", id, (long long)r.value, (int)r.scale, idOf(r.base)));
		} else if (op == "offset") {
			_offsets = true;
			const TimeRecord offset(number(t, 3), (QuickTime::TimeScale)number(t, 4));
			const QuickTime::ComponentResult error = tb->setOffsetTimeBase(timeBase((int)number(t, 2)), offset);
			print(Common::String::format("offset %d %d", id, (int)error));
		} else {
			print("unknown " + op);
		}
	}

	Fixture &_fixture;
	Common::Array<Common::String> *_out;
	bool _offsets;
	QuickTimeModern::TimeBase *_timeBases[kLimit];
	QuickTimeModern::CallBack *_callBacks[kLimit];
	int _owner[kLimit];
	Context _context[kLimit];
};

} // End of namespace QuickTimeModernTimeBaseTest

#endif
