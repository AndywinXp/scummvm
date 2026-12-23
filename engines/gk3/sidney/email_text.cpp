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

#include "gk3/gk3.h"
#include "gk3/config/config_file.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/text_box.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/email_text.h"

namespace Gk3 {

EMailText::EMailText(const Rect *rect) : SidneyListBox(rect) {
}

EMailText::EMailText(int dynamicCtor) : SidneyListBox(dynamicCtor) {
}

EMailText::~EMailText() {
}

EMailText *EMailText::createInstance() {
	return new EMailText(0);
}

void EMailText::serializeFieldsCallback(EMailText *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void EMailText::serializeFields(Persist *persist, int version) {
}

void EMailText::showCustomControl(Control *control) {
	clear(229);
	addControlItem(control, nullptr);
}

void EMailText::showBody(ConfigFile *emailText) {
	clear(229);

	int value = 1;
	Common::String line = emailText->getString("Body1", "");

	while (!line.empty()) {
		if (line == "<space>")
			line = " ";

		TextBox *box = new TextBox();
		Rect rect(0, 0, 511, g_engine->getScreenHeight());

		box->_center = false;
		box->setup(line.c_str(), &rect, g_engine->getFontMgr()->getFont("sid_text_14"));

		Point size(511, box->_yOffset);

		box->setSize(&size);
		addControlItem(box, nullptr);
		value++;
		line = emailText->getString(Common::String::format("Body%d", value).c_str(), "");
	}
}

} // End of namespace Gk3
