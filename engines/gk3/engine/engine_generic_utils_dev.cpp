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

#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/dev/report_mgr.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"

namespace Gk3 {

static const char *const kIndicatorFontNames[3] = {
	"f_indicator0", "f_indicator1", "f_indicator2"
};

static const char *const kReportGraphNames[2] = {
	"FrameDelay", "PageFaultDelta"
};

Font *Gk3Engine::getIndicatorFont(uint32 size) {
	if (size <= 2)
		return g_engine->getFontMgr()->getFont(kIndicatorFontNames[size]);

	if (isDeveloperMode())
		warning("Error: unrecognized font size: %d. Must be between %d and %d.", size, 0, 2);

	return nullptr;
}

bool Gk3Engine::parseReportGraphName(const char *name, int *graph) {
	int index = searchStringTable(kReportGraphNames, 2, name, false);

	*graph = index == -1 ? -1 : index;
	return index != -1;
}

int Gk3Engine::getReportGraphByName(const char *name) {
	int graph;

	parseReportGraphName(name, &graph);
	if (graph == -1 && isDeveloperMode())
		warning("Error: '%s' is not a valid graph type.", name);

	return graph;
}

ClassInfo *Gk3Engine::getClassInfoByName(const char *name) {
	ClassInfo *classInfo = ClassInfo::findByName(name);
	if (!classInfo && isDeveloperMode())
		warning("Error: '%s' is not an RTTI class.", name);

	return classInfo;
}

void *Gk3Engine::getInstanceBySerial(ClassInfo *classInfo, int serial) {
	void *instance = classInfo->findInstanceBySerial(serial);
	if (!instance && isDeveloperMode())
		warning("Error: %d is not a valid instance serial ID for RTTI class '%s'.", serial, classInfo->getName());

	return instance;
}

ReportStream *Gk3Engine::getReportStreamByName(const char *name) {
	if (!hasReportMgr()) {
		warning("Gk3Engine::getReportStreamByName(): there is no report manager");
		return nullptr;
	}

	ReportMgr *reportMgr = g_engine->getApp()->getReportMgr();
	ReportStream *stream = reportMgr->getStream(reportMgr->findOrCreateStream(name));
	if (!stream && isDeveloperMode())
		warning("Error: unable to access stream '%s'.", name);

	return stream;
}

int Gk3Engine::getStreamActionByName(const char *name) {
	int action = -1;
	if (!parseReportAction(name, &action) && isDeveloperMode())
		warning("Error: '%s' is not a valid action type. Call 'HelpCommand(\"SetStreamAction\")' for information on possible action types.", name);

	return action;
}

uint32 Gk3Engine::getStreamContentByName(const char *name) {
	uint32 content = 0;
	if (!parseReportContent(name, &content) && isDeveloperMode())
		warning("Error: '%s' is not a valid content type. Call 'HelpCommand(\"AddStreamContent\")' for information on possible content types.", name);

	return content;
}

uint32 Gk3Engine::getStreamOutputByName(const char *name) {
	uint32 output = 0;
	if (!parseReportOutput(name, &output) && isDeveloperMode())
		warning("Error: '%s' is not a valid output type. Call 'HelpCommand(\"AddStreamOutput\")' for information on possible output types.", name);

	return output;
}

int Gk3Engine::getKeyByName(const char *name) {
	int key = 0;
	signed char first = (signed char)name[0];
	if (first) {
		if (name[1]) {
			key = lookupKeyCode(name);
		} else if (Common::isAlnum(first)) {
			key = first >= 'a' && first <= 'z' ? first - 32 : first;
		} else if (first == ' ') {
			return 32;
		} else {
			switch (first) {
			case ';':
				key = 0xBA;
				break;

			case '=':
				key = 0xBB;
				break;

			case ',':
				key = 0xBC;
				break;

			case '-':
				key = 0xBD;
				break;

			case '.':
				key = 0xBE;
				break;

			case '/':
				key = 0xBF;
				break;

			case '\'':
				key = 0xDE;
				break;

			case '[':
				key = 0xDB;
				break;

			case '\\':
				key = 0xDC;
				break;

			case ']':
				key = 0xDD;
				break;

			default:
				break;
			}
		}
	}

	if (!key && isDeveloperMode())
		warning("Error: '%s' is not a valid key name. Call 'HelpCommand(\"BindDebugKey\")' for information on possible key names.", name);

	return key;
}

const char *Gk3Engine::checkAliasName(const char *name) {
	size_t length = strcspn(name, "\n\t&;(){}");
	if (length && name[length]) {
		if (isDeveloperMode())
			warning("Error: '%s' is not a valid alias name. Alias names cannot be blank and they cannot contain newlines, tabs, '&', ';', '(', ')', '{', or '}'.", name);

		return nullptr;
	}

	return name;
}

const char *Gk3Engine::checkTemplateName(const char *name) {
	if (!*name)
		return name;

	for (const char *scan = name; *scan; scan++) {
		if (!Common::isAlnum((signed char)*scan) && *scan != '_' && *scan != '|') {
			if (isDeveloperMode())
				warning("Error: '%s' is not a valid template name. Template names must be made up of letters, numbers, or the underscore ('_') character.", "(null)");

			return nullptr;
		}
	}

	return name;
}

} // End of namespace Gk3
