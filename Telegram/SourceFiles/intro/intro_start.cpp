/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "intro/intro_start.h"

#include "intro/intro_phone.h"
#include "intro/intro_qr.h"
#include "lang/lang_keys.h"
#include "main/main_account.h"
#include "main/main_app_config.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/rp_widget.h"

#include "styles/style_intro.h"

namespace Intro {
namespace details {

StartWidget::StartWidget(
	QWidget *parent,
	not_null<Main::Account*> account,
	not_null<Data*> data)
: Step(parent, account, data, true) {
	setMouseTracking(true);
	setTitleText(rpl::single(QString()));

	const auto wordmark = Ui::CreateChild<Ui::RpWidget>(this);
	wordmark->resize(st::introWordmark.size());
	wordmark->setAttribute(Qt::WA_TransparentForMouseEvents);
	wordmark->paintRequest(
	) | rpl::on_next([=] {
		auto p = QPainter(wordmark);
		st::introWordmark.paint(p, 0, 0, wordmark->width());
	}, wordmark->lifetime());
	sizeValue(
	) | rpl::on_next([=](QSize size) {
		wordmark->moveToLeft(
			(size.width() - wordmark->width()) / 2,
			contentTop() + st::introWordmarkTop);
	}, wordmark->lifetime());
	setDescriptionText(tr::lng_intro_about());
	show();
}

void StartWidget::submit() {
	account().destroyStaleAuthorizationKeys();
	goNext<QrWidget>();
}

rpl::producer<QString> StartWidget::nextButtonText() const {
	return tr::lng_start_msgs();
}

rpl::producer<> StartWidget::nextButtonFocusRequests() const {
	return _nextButtonFocusRequests.events();
}

void StartWidget::activate() {
	Step::activate();
	setInnerFocus();
}

void StartWidget::setInnerFocus() {
	_nextButtonFocusRequests.fire({});
}

} // namespace details
} // namespace Intro
