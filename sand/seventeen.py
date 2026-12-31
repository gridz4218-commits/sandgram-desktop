"""0.17: the wallet on the left and its card of sand. Only the look, not the money."""
import os
import shutil


def apply(root, S, edit):
    here = os.path.dirname(os.path.abspath(__file__))
    for name in ('vault.h', 'vault.cpp', 'purse.h', 'purse.cpp'):
        shutil.copy(os.path.join(here, name), S('ui/effects/sand_' + name))
    edit(os.path.join(root, 'CMakeLists.txt'),
        ('    ui/effects/sand_marks.cpp\n', '    ui/effects/sand_purse.cpp\n    ui/effects/sand_purse.h\n    ui/effects/sand_vault.cpp\n    ui/effects/sand_vault.h\n    ui/effects/sand_marks.cpp\n'))
    card(S, edit)
    opening(S, edit)
    closing(S, edit)
    receive(S, edit)
    sending(S, edit)
    phrase(S, edit)
    example(S, edit)
    rail(S, edit)


def card(S, edit):
    # The black card with the planet. A gift on the card colors the planet.
    edit(S('wallet/wallet_card_gradient.cpp'),
        ('#include "wallet/wallet_card_gradient.h"\n', '#include "wallet/wallet_card_gradient.h"\n\n#include "ui/effects/sand_vault.h"\n'),
        ('''void CardBackground::paint(QPainter &p, const QRect &card, float64 angle) {
	if (card.isEmpty()) {
		return;
	}
''', '''void CardBackground::paint(QPainter &p, const QRect &card, float64 angle) {
	if (card.isEmpty()) {
		return;
	} else if (st::walletCardRadius > 0) {
		SandCard::Paint(
			p,
			card,
			st::walletCardRadius,
			angle,
			(_tint
				? std::make_optional(CardReferenceColor(*_tint))
				: std::nullopt));
		return;
	}
'''),
        ('QColor CardReferenceColor() {\n	return AverageColor(kSweep);\n', 'QColor CardReferenceColor() {\n	return QColor(0x60, 0x60, 0x6c);\n'))
    # The card is black in every theme, so the text on it is always white.
    edit(S('wallet/wallet_card_look.cpp'),
        ('''	if (_look.brand()) {
		return st::windowActiveTextFg->c;
	}
	validateTint();
	return _ink;
''', '''	return QColor(255, 255, 255, 150);
'''))
    edit(S('wallet/wallet_card_foreground.cpp'),
        ('anim::color(card, st::activeButtonFg, kSecondaryLift)', 'anim::color(card, QColor(255, 255, 255), kSecondaryLift)'))
    edit(S('wallet/wallet_content.cpp'),
        ('''		.mark = st::activeButtonFg->c,
		.amount = st::activeButtonFg->c,
		.secondary = st::activeButtonFg->c,
''', '''		.mark = QColor(255, 255, 255),
		.amount = QColor(255, 255, 255),
		.secondary = QColor(255, 255, 255),
'''),
        ('		q.setPen(st::activeButtonFg);\n		_name.drawElided(', '		q.setPen(QColor(255, 255, 255));\n		_name.drawElided('),
        ('			- (int(lines.size()) - 1) * font->height;\n		p.setPen(st::activeButtonFg);\n', '			- (int(lines.size()) - 1) * font->height;\n		p.setPen(QColor(255, 255, 255));\n'))
    edit(S('wallet/wallet.style'),
        ('walletCardBalanceTop: 70px;', 'walletCardBalanceTop: 22px;'),
        ('walletCardFiatTop: 98px;', 'walletCardFiatTop: 50px;'),
        ('walletCardQrTop: 72px;', 'walletCardQrTop: 16px;'))
    # The window of the wallet has the colors of the theme.
    edit(S('wallet/wallet_palette.cpp'),
        ('	_recipe = nullptr;\n	_type = Window::Theme::CurrentEmbeddedType();\n', '	_recipe = nullptr;\n	_type = std::nullopt;\n'))


def opening(S, edit):
    # In a profile the card gathers from the sand, then it closes as before.
    edit(S('wallet/wallet_card_view_motion.cpp'),
        ('#include "wallet/wallet_card_view_motion.h"\n', '#include "wallet/wallet_card_view_motion.h"\n\n#include "ui/effects/sand_vault.h"\n'),
        ('	kFallbackButtonDelay + kFallbackButtonDuration,\n});', '	kFallbackButtonDelay + kFallbackButtonDuration,\n	crl::time(SandCard::kOpenDuration),\n});'))
    edit(S('wallet/wallet_card_view.cpp'),
        ('#include "wallet/wallet_card_view.h"\n', '#include "wallet/wallet_card_view.h"\n\n#include "ui/effects/sand_vault.h"\n'),
        ('''	paintLabel(p, frame.label, shown);
	p.setOpacity(1.);
	paintButton(p, frame.button, shown);
	paintCard(p, frame, shown.parts.card);
''', '''	const auto sand = (_phase == Phase::Opening) && !_closeQueued;
	const auto time = int(_elapsed);
	const auto around = sand ? SandCard::Around(time) : 1.;
	paintLabel(p, frame.label * around, shown);
	p.setOpacity(1.);
	paintButton(p, frame.button * around, shown);
	if (sand) {
		const auto from = places();
		SandCard::Gather(
			p,
			from.slot.value_or(QRect(
				from.rest.x() + from.rest.width() / 4,
				from.rest.y() - st::walletCardViewSkip,
				from.rest.width() / 2,
				st::walletCardViewSkip)),
			from.rest,
			shown.parts.card,
			time);
	} else {
		paintCard(p, frame, shown.parts.card);
	}
'''))


def rail(S, edit):
    edit(S('window/window_filters_menu.h'),
        ('	Ui::AbstractButton *_sandMusic = nullptr;\n', '	Ui::AbstractButton *_sandMusic = nullptr;\n	Ui::AbstractButton *_sandWallet = nullptr;\n'),
        ('	void setupSandMusic();\n', '	void setupSandMusic();\n	void setupSandWallet();\n'))
    edit(S('window/window_filters_menu.cpp'),
        ('#include "ui/effects/sand_player.h"\n', '#include "ui/effects/sand_player.h"\n#include "ui/effects/sand_vault.h"\n#include "wallet/wallet_panel.h"\n'),
        ('int FiltersMenu::sandCircleTop() const {', '''void FiltersMenu::setupSandWallet() {
	_sandWallet = _container->add(object_ptr<Ui::AbstractButton>(_container));
	const auto raw = _sandWallet;
	raw->setAccessibleName(Ui::Sand::Word("Wallet", "Кошелёк"));
	raw->setClickedCallback([=] {
		if (Wallet::Available(&_session->session())) {
			Wallet::ShowWallet(&_session->session());
		}
	});
	raw->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(raw);
		const auto size = style::ConvertScale(24);
		SandCard::PaintIcon(
			p,
			QRectF(
				(raw->width() - size) / 2,
				(raw->height() - size) / 2,
				size,
				size),
			raw->isOver() ? Ui::Sand::Fg() : Ui::Sand::Sub());
	}, raw->lifetime());
	raw->events() | rpl::on_next([=](not_null<QEvent*> e) {
		if (e->type() == QEvent::Enter || e->type() == QEvent::Leave) {
			raw->update();
		}
	}, raw->lifetime());

	// There is no wallet in some countries, then there is no button too.
	const auto example = !qEnvironmentVariableIsEmpty("SANDGRAM_DEMO");
	Wallet::AvailableValue(
		&_session->session()
	) | rpl::on_next([=](bool available) {
		const auto shown = available || example;
		raw->resize(
			st::sandRailCircle,
			shown ? st::windowFiltersButtonIconsOnly.minHeight : 0);
		raw->setVisible(shown);
	}, raw->lifetime());
}

int FiltersMenu::sandCircleTop() const {'''),
        ('	setupSandMusic();\n', '	setupSandMusic();\n	setupSandWallet();\n'))


def closing(S, edit):
    # The card falls back into the sand and flies into the balance.
    edit(S('wallet/wallet_card_view_motion.cpp'),
        ("""	result.finished = (time >= end);
""", """	result.finished = (time >= std::max(
		end,
		float64(SandCard::kCloseDuration)));
"""))
    edit(S('wallet/wallet_card_view.cpp'),
        ('	crl::time _elapsed = 0;\n', '	crl::time _elapsed = 0;\n	int _sandFrom = SandCard::kOpenDuration;\n'),
        ('	const auto sand = (_phase == Phase::Opening) && !_closeQueued;\n	const auto time = int(_elapsed);\n',
         """	const auto back = (_phase == Phase::Closing);
	const auto sand = back || ((_phase == Phase::Opening) && !_closeQueued);
	const auto time = back
		? int(_sandFrom - (_elapsed * SandCard::kOpenDuration
			/ SandCard::kCloseDuration))
		: int(_elapsed);
"""),
        ('	const auto around = sand ? SandCard::Around(time) : 1.;\n', '	const auto around = (sand && !back) ? SandCard::Around(time) : 1.;\n'),
        ("""	_phase = Phase::Closing;
	_started = 0;
	_elapsed = 0;
""", """	_phase = Phase::Closing;
	_sandFrom = shown
		? SandCard::kOpenDuration
		: std::min(int(_elapsed), SandCard::kOpenDuration);
	_started = 0;
	_elapsed = 0;
"""))


def receive(S, edit):
    # The window with the code: the colors of the theme and a live diamond.
    edit(S('wallet/wallet_content.cpp'),
        ('#include "wallet/wallet_content.h"\n', '#include "wallet/wallet_content.h"\n\n#include "ui/effects/sand.h"\n#include "ui/effects/sand_purse.h"\n'),
        ('		Ui::Earn::CurrencySvgTwoTone(st::activeButtonBg->c));\n', '		Ui::Earn::CurrencySvgTwoTone(QColor(0x10, 0x10, 0x12)));\n'),
        ("""		p.setBrush(st::activeButtonBg);
		p.drawRoundedRect(box->rect(), st::boxRadius, st::boxRadius);
	}, box->lifetime());

	const auto bar = AddWalletBoxTitleBar(box, tr::lng_wallet_add_funds());
	rpl::single(
		rpl::empty
	) | rpl::then(
		WindowPaletteChanged(box)
	) | rpl::on_next([=] {
		const auto scope = WindowPaletteScope(box);
		bar.title->setTextColorOverride(st::activeButtonFg->c);
	}, box->lifetime());
	bar.close->setIconOverride(
		&st::walletReceiveCloseIconActive,
		&st::walletReceiveCloseIconActiveOver);
	bar.close->setRippleColorOverride(&st::activeButtonBgRipple);
""", """		p.setBrush(st::boxBg);
		p.drawRoundedRect(box->rect(), st::boxRadius, st::boxRadius);
	}, box->lifetime());

	const auto bar = AddWalletBoxTitleBar(
		box,
		rpl::single(Ui::Sand::Word("Receive", "Получить")));
"""),
        ("""	Ui::ToggleChildrenVisibility(plate, true);
	const auto textTop = addressTop - st::walletReceiveAddressTopSkip / 2;
""", """	const auto code = Qr::Encode(address, Qr::Redundancy::Quartile);
	const auto diamond = SandCard::MakeDiamond(
		plate,
		Qr::ReplaceSize(
			code,
			std::max(st::walletReceiveQrSize / std::max(code.size, 1), 1)) / 2.,
		anim::Disabled() || PowerSaving::On(PowerSaving::kStickersChat),
		crl::guard(qrTarget, [=] {
			qrTarget->clicked(Qt::KeyboardModifiers(), Qt::LeftButton);
		}));
	diamond->setGeometry(qrLeft, qrTop, qrSide, qrSide);
	Ui::ToggleChildrenVisibility(plate, true);
	diamond->raise();
	const auto textTop = addressTop - st::walletReceiveAddressTopSkip / 2;
"""))
    edit(S('wallet/wallet.style'),
        ('walletReceiveAboutLabel: FlatLabel(walletPhraseTextLabel) {\n	minWidth: 20px;\n	textFg: activeButtonFg;\n', 'walletReceiveAboutLabel: FlatLabel(walletPhraseTextLabel) {\n	minWidth: 20px;\n	textFg: windowSubTextFg;\n'))


def sending(S, edit):
    # Two round buttons and the digits that fly out of the card.
    edit(S('wallet/wallet_content.cpp'),
        ("""			_pinnedInner,
			st::walletSendButton.height),
		st::walletSendButtonMargin,
""", """			_pinnedInner,
			style::ConvertScale(52) + 5 + st::semiboldFont->height),
		st::walletSendButtonMargin,
"""),
        ("""	const auto addPill = [&](
			rpl::producer<QString> text,
			Fn<void()> callback) {
		const auto button = Ui::CreateChild<Ui::RoundButton>(
			buttons,
			std::move(text),
			st::walletSendButton);
		button->setTextTransform(Ui::RoundButtonTextTransform::NoTransform);
		button->setClickedCallback(std::move(callback));
""", """	const auto addPill = [&](
			const QString &text,
			bool up,
			Fn<void()> callback) {
		const auto button = SandCard::MakeAction(
			buttons,
			text,
			st::semiboldFont->f,
			up);
		button->setClickedCallback(std::move(callback));
"""),
        ('	const auto addFunds = addPill(tr::lng_wallet_add_funds(), [=] {\n', '	const auto addFunds = addPill(Ui::Sand::Word("Receive", "Получить"), false, [=] {\n'),
        ('	const auto send = addPill(tr::lng_send_button(), [show = _show] {\n', '	const auto send = addPill(Ui::Sand::Word("Send", "Отправить"), true, [show = _show] {\n'),
        ("""		const auto single = (width - st::walletButtonsSkip) / 2;
		addFunds->setFullWidth(single);
		addFunds->moveToLeft(0, 0, width);
		const auto left = single + st::walletButtonsSkip;
		send->setFullWidth(width - left);
		send->moveToLeft(left, 0, width);
""", """		const auto single = std::min(style::ConvertScale(108), width / 2);
		send->resize(single, buttons->height());
		send->moveToLeft(width / 2 - single, 0, width);
		addFunds->resize(single, buttons->height());
		addFunds->moveToLeft(width / 2, 0, width);
"""),
        ("""		for (const auto button : { addFunds, send }) {
			SetButtonDisabledLook(button, !ready);
		}
""", """		for (const auto button : { addFunds, send }) {
			button->setDisabled(!ready);
			button->setAttribute(Qt::WA_TransparentForMouseEvents, !ready);
			button->update();
		}
"""),
        ("""	const auto look = current();
	if (!look) {
		return;
	}
	auto diamond = AmountDiamond();
""", """	const auto look = current();
	if (!look) {
		return;
	}
	const auto card = cardOutline().boundingRect();
	if (card.height() > st::walletCardHeight * 3 / 4) {
		const auto scope = WindowPaletteScope(this);
		SandCard::FlyDigits(
			this,
			card,
			st::walletCardRadius,
			QChar(0x2212) + amount->getLastText(),
			st::semiboldFont->f,
			st::windowBg->c,
			st::windowFg->c,
			true);
		look->scheduleBump(now + kSendingRowFlightDuration);
		return;
	}
	auto diamond = AmountDiamond();
"""),
        ("""	SetupCardBalance(
		_ink.get(),
		&_show->session(),
		repaintBalance,
		this);
""", """	SetupCardBalance(
		_ink.get(),
		&_show->session(),
		repaintBalance,
		this);

	// The money that came falls into the card, the first numbers do not count.
	struct Seen {
		int64 balance = 0;
		crl::time ready = 0;
	};
	const auto seen = lifetime().make_state<Seen>();
	rpl::combine(
		_show->session().wallet().balanceNanoValue(),
		_show->session().wallet().presenceValue()
	) | rpl::on_next([=](int64 nano, Presence presence) {
		const auto now = crl::now();
		const auto was = std::exchange(seen->balance, nano);
		if (presence != Presence::Ready) {
			seen->ready = 0;
			return;
		} else if (!seen->ready) {
			seen->ready = now;
			return;
		}
		const auto more = nano - was;
		const auto card = cardOutline().boundingRect();
		if (more < Ui::kNanosInOne / 100
			|| now < seen->ready + 4 * crl::time(1000)
			|| anim::Disabled()
			|| card.height() <= st::walletCardHeight * 3 / 4) {
			return;
		}
		const auto scope = WindowPaletteScope(this);
		SandCard::FlyDigits(
			this,
			card,
			st::walletCardRadius,
			QChar('+') + QLocale().toString(
				more / float64(Ui::kNanosInOne),
				'f',
				(more % Ui::kNanosInOne) ? 2 : 0),
			st::semiboldFont->f,
			st::windowBg->c,
			st::windowFg->c,
			false);
	}, lifetime());
"""))


def phrase(S, edit):
    # A key of sand, a plate for each word, and the sand over the words.
    edit(S('wallet/wallet_content.cpp'),
        ("""		auto icon = Settings::CreateLottieIcon(
			box->verticalLayout(),
			{
				.name = lottieName,
				.sizeOverride = { lottieSize, lottieSize },
			},
			lottieMargin);
		box->verticalLayout()->add(std::move(icon.widget));
		box->showFinishes(
		) | rpl::on_next([animate = std::move(icon.animate)] {
			animate(anim::repeat::once);
		}, box->lifetime());
""", """		const auto place = box->verticalLayout()->add(
			object_ptr<Ui::FixedHeightWidget>(
				box->verticalLayout(),
				lottieSize),
			lottieMargin);
		const auto key = SandCard::MakeKey(place, anim::Disabled());
		place->sizeValue() | rpl::on_next([=](QSize size) {
			key->setGeometry(QRect(QPoint(), size));
		}, place->lifetime());
		key->show();
"""),
        ("""				x + st::walletPhraseNumberWidth,
				y,
				width);
		}
	}, grid->lifetime());
""", """				x + st::walletPhraseNumberWidth,
				y,
				width);
		}
	}, grid->lifetime());

	const auto skip = st::walletPhraseRowSkip / 2 - 1;
	grid->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(grid);
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(st::windowBgOver);
		const auto column = (grid->width() - st::walletPhraseColumnSkip) / 2;
		for (auto i = 0; i != count; ++i) {
			const auto plate = QRect(
				(i < rows) ? 0 : (column + st::walletPhraseColumnSkip),
				(i % rows) * (rowHeight + st::walletPhraseRowSkip),
				column,
				rowHeight).marginsAdded({ skip + 2, skip, skip + 2, skip });
			p.drawRoundedRect(plate, plate.height() / 2., plate.height() / 2.);
		}
	}, grid->lifetime());
	const auto cover = SandCard::MakeCover(
		box->verticalLayout(),
		Ui::Sand::Word("Show the words", "Показать слова"),
		st::semiboldFont->f,
		anim::Disabled());
	grid->geometryValue() | rpl::on_next([=](QRect rect) {
		cover->setGeometry(rect.marginsAdded(
			{ skip + 6, skip + 2, skip + 6, skip + 2 }));
		cover->raise();
	}, cover->lifetime());
	cover->show();
"""))
    edit(S('wallet/wallet.style'),
        ('walletPhraseRowSkip: 8px;', 'walletPhraseRowSkip: 12px;'),
        ('walletPhraseColumnSkip: 16px;', 'walletPhraseColumnSkip: 24px;'))


def example(S, edit):
    # Pictures for the build: made up address and words, no account, no money.
    edit(S('wallet/wallet_content.h'),
        ('void ShowWalletReceiveBox(\n', 'void ShowSandExample(std::shared_ptr<Main::SessionShow> show, bool words);\nvoid ShowWalletReceiveBox(\n'))
    edit(S('wallet/wallet_content.cpp'),
        ('void ShowWalletReceiveBox(\n		not_null<Main::Session*> session,\n		std::shared_ptr<Ui::Show> show) {\n',
         """namespace {

void WalletPhraseBox(
	not_null<Ui::GenericBox*> box,
	std::shared_ptr<Main::SessionShow> show,
	std::vector<QString> words);

} // namespace

void ShowSandExample(std::shared_ptr<Main::SessionShow> show, bool words) {
	if (qEnvironmentVariableIsEmpty("SANDGRAM_DEMO")) {
		return;
	} else if (words) {
		auto list = std::vector<QString>();
		for (auto i = 0; i != 24; ++i) {
			list.push_back(u"example"_q);
		}
		show->showBox(Box(WalletPhraseBox, show, std::move(list)));
		return;
	}
	show->showBox(Box(
		WalletReceiveBox,
		&show->session(),
		u"UQ"_q + QString(kAddressLength - 2, QChar('0'))));
}

void ShowWalletReceiveBox(
		not_null<Main::Session*> session,
		std::shared_ptr<Ui::Show> show) {
"""))
