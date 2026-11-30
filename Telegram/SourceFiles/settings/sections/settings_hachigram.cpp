/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "settings/sections/settings_hachigram.h"

#include "base/options.h"
#include "core/application.h"
#include "core/hachi_options.h"
#include "info/profile/info_profile_actions.h"
#include "lang/lang_keys.h"
#include "settings/sections/settings_main.h"
#include "settings/settings_builder.h"
#include "settings/settings_common_session.h"
#include "ui/boxes/confirm_box.h"
#include "ui/widgets/buttons.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/vertical_list.h"
#include "window/window_session_controller.h"

#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"

namespace Settings {
namespace {

using namespace Builder;

struct OptionRow {
	QString id;
	Hachi::Option option = Hachi::Option();
	tr::phrase<> title;
	bool restart = false;
	QStringList keywords;
};

void ShowRestartBox(not_null<Window::SessionController*> controller) {
	controller->show(Ui::MakeConfirmBox({
		.text = tr::lng_settings_need_restart(),
		.confirmed = [] { Core::Restart(); },
		.confirmText = tr::lng_settings_restart_now(),
		.cancelText = tr::lng_settings_restart_later(),
	}));
}

void AddOption(SectionBuilder &builder, OptionRow &&row) {
	const auto controller = builder.controller();
	const auto option = row.option;
	const auto restart = row.restart;
	const auto button = builder.addButton({
		.id = row.id,
		.title = row.title(),
		.st = &st::settingsButtonNoIcon,
		.toggled = rpl::single(Hachi::Enabled(option)),
		.keywords = row.keywords,
	});
	if (!button) {
		return;
	}
	button->toggledChanges(
	) | rpl::on_next([=](bool toggled) {
		Hachi::Set(option, toggled);
		if (restart) {
			ShowRestartBox(controller);
		}
	}, button->lifetime());
}

void BuildHachigramSectionContent(SectionBuilder &builder) {
	using Option = Hachi::Option;

	const auto add = [&](OptionRow &&row) {
		AddOption(builder, std::move(row));
	};

	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"hachigram/appearance"_q,
		.title = tr::lng_hachi_appearance(),
		.keywords = { u"appearance"_q, u"lowercase"_q },
	});
	add({
		.id = u"hachigram/lowercase"_q,
		.option = Option::LowercaseUi,
		.title = tr::lng_hachi_lowercase,
		.restart = true,
		.keywords = { u"lowercase"_q, u"case"_q, u"text"_q },
	});
	add({
		.id = u"hachigram/exact_counts"_q,
		.option = Option::ExactCounts,
		.title = tr::lng_hachi_exact_counts,
		.keywords = { u"counters"_q, u"rounding"_q, u"numbers"_q },
	});
	add({
		.id = u"hachigram/seconds"_q,
		.option = Option::ShowSeconds,
		.title = tr::lng_hachi_show_seconds,
		.restart = true,
		.keywords = { u"seconds"_q, u"time"_q, u"timestamp"_q },
	});
	builder.addSkip();
	builder.addDividerText(tr::lng_hachi_appearance_about());

	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"hachigram/chats"_q,
		.title = tr::lng_hachi_chats(),
		.keywords = { u"chats"_q, u"stories"_q, u"sponsor"_q },
	});
	add({
		.id = u"hachigram/hide_stories"_q,
		.option = Option::HideStories,
		.title = tr::lng_hachi_hide_stories,
		.keywords = { u"stories"_q, u"hide"_q },
	});
	add({
		.id = u"hachigram/hide_sponsor"_q,
		.option = Option::HideProxySponsor,
		.title = tr::lng_hachi_hide_sponsor,
		.restart = true,
		.keywords = { u"proxy"_q, u"sponsor"_q, u"promoted"_q },
	});

	const auto idKey = Info::Profile::kOptionShowPeerIdBelowAbout;
	const auto idShown = base::options::lookup<bool>(idKey).value();
	const auto peerId = builder.addButton({
		.id = u"hachigram/peer_id"_q,
		.title = tr::lng_hachi_show_id(),
		.st = &st::settingsButtonNoIcon,
		.toggled = rpl::single(idShown),
		.keywords = { u"id"_q, u"profile"_q },
	});
	if (peerId) {
		peerId->toggledChanges(
		) | rpl::on_next([=](bool toggled) {
			base::options::lookup<bool>(idKey).set(toggled);
		}, peerId->lifetime());
	}
	builder.addSkip();
	builder.addDividerText(tr::lng_hachi_chats_about());
}

class Hachigram : public Section<Hachigram> {
public:
	Hachigram(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

private:
	void setupContent();

};

const auto kMeta = BuildHelper({
	.id = Hachigram::Id(),
	.parentId = MainId(),
	.title = &tr::lng_hachi_settings,
	.icon = &st::menuIconCustomize,
}, [](SectionBuilder &builder) { BuildHachigramSectionContent(builder); });

Hachigram::Hachigram(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

rpl::producer<QString> Hachigram::title() {
	return tr::lng_hachi_settings();
}

void Hachigram::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

} // namespace

Type HachigramId() {
	return Hachigram::Id();
}

} // namespace Settings
