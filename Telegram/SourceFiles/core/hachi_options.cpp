/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "core/hachi_options.h"

#include "core/application.h"
#include "core/core_settings.h"
#include "lang/lang_instance.h"
#include "lang/lang_tag.h"

namespace Hachi {
namespace {

struct Descriptor {
	std::string_view key;
	bool fallback = false;
};

constexpr auto kCount = int(Option::kCount);
constexpr auto kDescriptors = std::array<Descriptor, kCount>{ {
	{ "hachi_lowercase_ui", true },
	{ "hachi_exact_counts", true },
	{ "hachi_hide_stories", false },
	{ "hachi_hide_proxy_sponsor", true },
	{ "hachi_show_seconds", false },
} };

[[nodiscard]] rpl::variable<bool> &Variable(Option option) {
	static auto result = [] {
		auto &settings = Core::App().settings();
		auto list = std::array<rpl::variable<bool>, kCount>();
		for (auto i = 0; i != kCount; ++i) {
			const auto &descriptor = kDescriptors[i];
			list[i] = settings.readPref<bool>(
				descriptor.key,
				descriptor.fallback);
		}
		return list;
	}();
	return result[int(option)];
}

} // namespace

bool Enabled(Option option) {
	return Variable(option).current();
}

rpl::producer<bool> Value(Option option) {
	return Variable(option).value();
}

void Set(Option option, bool enabled) {
	if (Enabled(option) == enabled) {
		return;
	}
	Variable(option) = enabled;
	Core::App().settings().writePref<bool>(
		kDescriptors[int(option)].key,
		enabled);
	if (option == Option::ExactCounts) {
		Lang::SetExactCounts(enabled);
	}
}

void ApplyOnStart() {
	Lang::SetExactCounts(Enabled(Option::ExactCounts));
	if (Enabled(Option::LowercaseUi)) {
		Lang::GetInstance().setLowercase();
	}
}

QString FormatMessageTime(QTime time) {
	const auto locale = QLocale();
	if (!Enabled(Option::ShowSeconds)) {
		return locale.toString(time, QLocale::ShortFormat);
	}
	auto format = locale.timeFormat(QLocale::ShortFormat);
	if (!format.contains(u"ss"_q)) {
		format.replace(u"mm"_q, u"mm:ss"_q);
	}
	return locale.toString(time, format);
}

} // namespace Hachi
