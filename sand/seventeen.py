"""0.17: the wallet on the left and its card of sand. Only the look, not the money."""
import os
import shutil


def apply(root, S, edit):
    here = os.path.dirname(os.path.abspath(__file__))
    for name in ('vault.h', 'vault.cpp', 'purse.h', 'purse.cpp'):
        shutil.copy(os.path.join(here, name), S('ui/effects/sand_' + name))
    for name in ('event.h', 'event.cpp'):
        shutil.copy(os.path.join(here, name), S('ui/effects/sand_' + name))
    with open(os.path.join(here, 'event.webp'), 'rb') as picture:
        data = picture.read()
    with open(S('ui/effects/sand_event_data.h'), 'w') as header:
        header.write('#pragma once\n\ninline constexpr unsigned char kSandEventData[] = {\n')
        for i in range(0, len(data), 16):
            header.write('\t' + ' '.join('0x%02x,' % byte for byte in data[i:i + 16]) + '\n')
        header.write('};\n')
    edit(os.path.join(root, 'CMakeLists.txt'),
        ('    ui/effects/sand_marks.cpp\n', '    ui/effects/sand_event.cpp\n    ui/effects/sand_event.h\n    ui/effects/sand_event_data.h\n    ui/effects/sand_purse.cpp\n    ui/effects/sand_purse.h\n    ui/effects/sand_vault.cpp\n    ui/effects/sand_vault.h\n    ui/effects/sand_marks.cpp\n'))
    card(S, edit)
    opening(S, edit)
    closing(S, edit)
    receive(S, edit)
    sending(S, edit)
    phrase(S, edit)
    example(S, edit)
    rail(S, edit)
    section(root, S, edit)
    face(S, edit)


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
        ('walletCardBalanceTop: 70px;', 'walletCardBalanceTop: 106px;'),
        ('walletCardFiatTop: 98px;', 'walletCardFiatTop: 150px;'),
        ('walletCardQrTop: 72px;', 'walletCardQrTop: 14px;'))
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
        ('	Ui::AbstractButton *_sandMusic = nullptr;\n', '	Ui::AbstractButton *_sandMusic = nullptr;\n	Ui::AbstractButton *_sandWallet = nullptr;\n	Ui::Animations::Simple _sandWalletActive;\n	bool _sandWalletShown = false;\n'),
        ('	void setupSandMusic();\n', '	void setupSandMusic();\n	void setupSandWallet();\n'))
    edit(S('window/window_filters_menu.cpp'),
        ('#include "ui/effects/sand_player.h"\n', '#include "ui/effects/sand_player.h"\n#include "ui/effects/sand_vault.h"\n#include "wallet/wallet_panel.h"\n'),
        ('int FiltersMenu::sandCircleTop() const {', '''void FiltersMenu::setupSandWallet() {
	_sandWallet = _container->add(object_ptr<Ui::AbstractButton>(_container));
	const auto raw = _sandWallet;
	raw->setAccessibleName(Ui::Sand::Word("Wallet", "Кошелёк"));
	raw->setClickedCallback([=] {
		if (_sandWalletShown) {
			Wallet::CloseSection(&_session->session());
		} else if (Wallet::Available(&_session->session())
			|| !qEnvironmentVariableIsEmpty("SANDGRAM_DEMO")) {
			Wallet::ShowWallet(&_session->session());
		}
	});
	raw->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(raw);
		const auto size = style::ConvertScale(24);
		const auto active = _sandWalletActive.value(
			_sandWalletShown ? 1. : 0.);
		const auto quiet = raw->isOver() ? Ui::Sand::Fg() : Ui::Sand::Sub();
		SandCard::PaintIcon(
			p,
			QRectF(
				(raw->width() - size) / 2,
				(raw->height() - size) / 2,
				size,
				size),
			Ui::Sand::Blend(quiet, Ui::Sand::OnAccent(), active));
	}, raw->lifetime());
	raw->events() | rpl::on_next([=](not_null<QEvent*> e) {
		if (e->type() == QEvent::Enter || e->type() == QEvent::Leave) {
			raw->update();
		}
	}, raw->lifetime());
	Wallet::SectionValue(
		&_session->session()
	) | rpl::on_next([=](bool shown) {
		if (_sandWalletShown == shown) {
			return;
		}
		const auto from = sandCircleTop();
		_sandWalletShown = shown;
		const auto i = _filters.find(_activeFilterId);
		if (i != end(_filters)) {
			i->second->setActive(!shown && !_sandMusicShown);
		}
		_sandWalletActive.start(
			[=] { raw->update(); },
			shown ? 0. : 1.,
			shown ? 1. : 0.,
			200);
		sandMoveCircle(from);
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
        ('	setupSandMusic();\n', '	setupSandMusic();\n	setupSandWallet();\n'),
        ('		SandPlayer::SetSection(_session, !_sandMusicShown);\n', '		Wallet::CloseSection(&_session->session());\n		SandPlayer::SetSection(_session, !_sandMusicShown);\n'),
        ('			i->second->setActive(!shown);\n', '			i->second->setActive(!shown && !_sandWalletShown);\n'),
        ('		active->second->setActive(!_sandMusicShown);\n', '		active->second->setActive(!_sandMusicShown && !_sandWalletShown);\n'),
        ('			SandPlayer::SetSection(_session, false);\n			sandMoveCircle(sandFrom);\n', '			SandPlayer::SetSection(_session, false);\n			Wallet::CloseSection(&_session->session());\n			sandMoveCircle(sandFrom);\n'),
        ('			_session->setActiveChatsFilter(id);\n			SandPlayer::SetSection(_session, false);\n', '			_session->setActiveChatsFilter(id);\n			SandPlayer::SetSection(_session, false);\n			Wallet::CloseSection(&_session->session());\n'),
        ('	if (!_sandMusicShown && (i == end(_filters))) {\n', '	if (!_sandWalletShown && !_sandMusicShown && (i == end(_filters))) {\n'),
        ('	const auto top = _sandMusicShown\n', '	const auto top = _sandWalletShown\n		? _sandWallet->y()\n		: _sandMusicShown\n'))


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
			st::titleBg->c,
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
			st::titleBg->c,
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


def section(root, S, edit):
    # The wallet is a part of the main window: the panel lives inside of it.
    panel = os.path.join(root, 'lib_ui/ui/widgets/separate_panel')
    edit(panel + '.h',
        ('	void showAndActivate();\n', '	void showAndActivate();\n	void dock(not_null<RpWidget*> host, int maxWidth);\n'),
        ('	bool _dragging = false;\n', '	bool _docked = false;\n	bool _dragging = false;\n'))
    edit(panel + '.cpp',
        ("""			updateControlsVisibility(fullscreen);
		}
		Platform::SetWindowMargins(
""", """			updateControlsVisibility(fullscreen);
		}
		if (_docked) {
			return;
		}
		Platform::SetWindowMargins(
"""),
        ("""void SeparatePanel::showAndActivate() {
""", """void SeparatePanel::dock(not_null<RpWidget*> host, int maxWidth) {
	_docked = true;
	_useTransparency = false;
	_padding = style::margins();
	setParent(host.get(), Qt::Widget);
	setAttribute(Qt::WA_TranslucentBackground, false);
	setAttribute(Qt::WA_OpaquePaintEvent, true);
	setProperty("sandOver", true);
	setCloseAllowed(false);
	host->sizeValue() | rpl::on_next([=](QSize size) {
		const auto width = std::min(maxWidth, size.width());
		setGeometry((size.width() - width) / 2, 0, width, size.height());
		updateControlsGeometry();
	}, lifetime());
}

void SeparatePanel::showAndActivate() {
	if (_docked) {
		_visible = true;
		show();
		showControls();
		raise();
		if (_layer) {
			_layer->setInnerFocus();
		} else if (_inner) {
			_inner->setFocus();
		}
		return;
	}
"""),
        ("""				_userCloseRequests.fire({});
			}
		});
	}
	return RpWidget::keyPressEvent(e);
""", """				_userCloseRequests.fire({});
			}
		});
		if (_docked) {
			e->accept();
			return;
		}
	}
	return RpWidget::keyPressEvent(e);
"""),
        ("""			padding.right() + _close->width(),
			padding.top());
	}, _menuToggle->lifetime());
""", """			padding.right() + (_docked ? 0 : _close->width()),
			padding.top());
	}, _menuToggle->lifetime());
"""),
        ("""	Expects(!size.isEmpty());

	if (_allowResize != allowResize) {
""", """	Expects(!size.isEmpty());

	if (_docked) {
		return;
	}
	if (_allowResize != allowResize) {
"""),
        ("""	if (_fullscreen.current()) {
		return;
	}
	auto dragArea = myrtlrect(
""", """	if (_fullscreen.current() || _docked) {
		return;
	}
	auto dragArea = myrtlrect(
"""))
    edit(S('wallet/wallet_panel.h'),
        ('void CloseWallet(not_null<Main::Session*> session);\n', """void CloseWallet(not_null<Main::Session*> session);

// The wallet inside of the main window, it is opened from the left capsule.
[[nodiscard]] rpl::producer<bool> SectionValue(
	not_null<Main::Session*> session);
void CloseSection(not_null<Main::Session*> session);
"""))
    edit(S('wallet/wallet_panel.cpp'),
        ('#include "wallet/wallet_panel.h"\n', """#include "wallet/wallet_panel.h"

#include "base/weak_qptr.h"
#include "mainwidget.h"
#include "mainwindow.h"
#include "ui/effects/sand.h"
#include "ui/effects/sand_player.h"
"""),
        ("""[[nodiscard]] bool WalletUsable(not_null<Main::Session*> session) {
""", """[[nodiscard]] rpl::event_stream<> &SectionChanges() {
	static auto Result = rpl::event_stream<>();
	return Result;
}

[[nodiscard]] bool SectionShown(not_null<Main::Session*> session) {
	const auto panel = session->wallet().panel();
	return panel && !panel->isWindow();
}

// Everything to the right of the capsule, null without the main window.
[[nodiscard]] Ui::RpWidget *CreateSectionHost(
		not_null<Main::Session*> session) {
	const auto window = session->tryResolveWindow();
	if (!window || !window->isPrimary()) {
		return nullptr;
	}
	const auto main = window->widget()->sessionContent();
	if (!main || main->size().isEmpty()) {
		return nullptr;
	}
	SandPlayer::SetSection(window, false);
	const auto host = Ui::CreateChild<Ui::RpWidget>(main);
	host->setObjectName(u"sandWallet"_q);
	host->setAttribute(Qt::WA_OpaquePaintEvent);
	host->setProperty("sandOver", true);
	host->resize(main->size());
	main->sizeValue() | rpl::on_next([=](QSize size) {
		host->resize(size);
	}, host->lifetime());
	host->paintRequest() | rpl::on_next([=](QRect clip) {
		QPainter(host).fillRect(clip, Ui::Sand::Bg());
	}, host->lifetime());
	window->activeChatChanges() | rpl::on_next([=] {
		CloseSection(session);
	}, host->lifetime());
	host->show();
	host->raise();
	return host;
}

[[nodiscard]] bool WalletUsable(not_null<Main::Session*> session) {
"""),
        ("""	if (const auto exists = wallet.panel()) {
""", """	if (const auto exists = wallet.panel()) {
		if (!exists->isWindow()) {
			exists->window()->activateWindow();
			exists->showAndActivate();
			return exists;
		}
"""),
        ("""	const auto panel = owned.get();
	const auto palette = UseWindowPalette(panel);
""", """	const auto panel = owned.get();
	const auto host = CreateSectionHost(session);
	if (host) {
		panel->dock(host, st::walletPanelSize.width());
	}
	const auto palette = UseWindowPalette(panel);
"""),
        ("""	panel->setWindowFlag(Qt::WindowStaysOnTopHint, false);
	Shortcuts::Listen(panel); // Main window may be hidden to tray.
""", """	if (!host) {
		panel->setWindowFlag(Qt::WindowStaysOnTopHint, false);
		Shortcuts::Listen(panel); // Main window may be hidden to tray.
	}
"""),
        ("""		panel->overrideTitleColor(st::windowBgOver->c);
		panel->overrideBottomBarColor(st::windowBgOver->c);
		panel->overrideBodyColor(palette->resolve(false)
			? std::make_optional(st::windowBg->c)
			: std::nullopt);
""", """		panel->overrideTitleColor(st::titleBg->c);
		panel->overrideBottomBarColor(st::titleBg->c);
		panel->overrideBodyColor(st::titleBg->c);
"""),
        ("""	panel->showInner(CreateContent(panel, show, palette));
	Core::App().registerWindowActivation(panel);
	return panel;
}
""", """	panel->showInner(CreateContent(panel, show, palette));
	if (!host) {
		Core::App().registerWindowActivation(panel);
		return panel;
	}
	// The one that is closed first takes the other one with it.
	const auto weakPanel = base::make_weak(panel);
	const auto weakHost = base::make_weak(host);
	const auto weakSession = base::make_weak(session);
	host->lifetime().add([=] {
		if (weakSession && weakPanel) {
			weakSession->wallet().setPanel(nullptr);
		}
	});
	panel->lifetime().add([=] {
		if (const auto strong = weakHost.get()) {
			strong->hide();
			strong->deleteLater();
		}
		crl::on_main([] { SectionChanges().fire({}); });
	});
	SectionChanges().fire({});
	return panel;
}

rpl::producer<bool> SectionValue(not_null<Main::Session*> session) {
	return rpl::single(rpl::empty) | rpl::then(
		SectionChanges().events()
	) | rpl::map([=] {
		return SectionShown(session);
	}) | rpl::distinct_until_changed();
}

void CloseSection(not_null<Main::Session*> session) {
	if (SectionShown(session)) {
		session->wallet().panel()->hideGetDuration();
	}
}
"""),
        ("""bool MinimizeActiveWindow() {
	if (const auto panel = ActivePanel()) {
""", """bool MinimizeActiveWindow() {
	if (const auto panel = ActivePanel(); panel && panel->isWindow()) {
"""))
    edit(S('mainwidget.cpp'),
        ('#include "mainwidget.h"\n', '#include "mainwidget.h"\n\n#include "wallet/wallet_panel.h"\n'),
        ('	if (_hider) _hider->raise();\n}\n', """	if (_hider) _hider->raise();
	if (const auto wallet = findChild<QWidget*>(
			u"sandWallet"_q,
			Qt::FindDirectChildrenOnly)) {
		wallet->raise();
	}
}
"""),
        ("""		PeerId peerId,
		const SectionShow &params,
		MsgId showAtMsgId) {
	if (peerId && _controller->window().locked()) {
""", """		PeerId peerId,
		const SectionShow &params,
		MsgId showAtMsgId) {
	Wallet::CloseSection(&session());
	if (peerId && _controller->window().locked()) {
"""))


def face(S, edit):
    # The look of the section and of the card on it.
    edit(S('wallet/wallet_content.cpp'),
        ('	_titleBalance.reset(Ui::CreateChild<Ui::RpWidget>(window()));\n', '	_titleBalance.reset(Ui::CreateChild<Ui::RpWidget>(_panel));\n'),
        ('	const auto body = Ui::MapFrom(window(), this, rect());\n	_titleBalance->setGeometry(\n', '	const auto body = Ui::MapFrom(_panel, this, rect());\n	_titleBalance->setGeometry(\n'),
        ('	const auto left = st::separatePanelTitleLeft;\n	const auto top = st::separatePanelTitleTop;\n	const auto textWidth = std::min(\n		(width()\n			- left\n', '	const auto top = st::separatePanelTitleTop;\n	const auto textWidth = std::min(\n		(width()\n			- st::separatePanelTitleLeft\n'),
        ('	const auto fullHeight = _title.countHeight(textWidth);\n', '	const auto left = (width() - textWidth) / 2;\n	const auto fullHeight = _title.countHeight(textWidth);\n'),
        ("""			st::separatePanelTitle.style,
			title,
			kPlainTextOptions);
""", """			st::separatePanelTitle.style,
			Ui::Sand::Word("Wallet", "Кошелёк"),
			kPlainTextOptions);
"""),
        ('	) | rpl::on_next([=](const QString &title) {\n		_title.setText(\n', '	) | rpl::on_next([=] {\n		_title.setText(\n'),
        ('			tabsTop,\n			st::windowBgOver);\n', '			tabsTop,\n			st::titleBg);\n'),
        ('				height - tabsTop,\n				st::windowBg);\n', '				height - tabsTop,\n				st::titleBg);\n'),
        ('		PaintBottomRoundedPlate(p, _strip->rect(), st::windowBgOver);\n', '		PaintBottomRoundedPlate(p, _strip->rect(), st::titleBg);\n'),
        ('		p.fillRect(0, 0, width(), _strip->y(), st::windowBg);\n', '		p.fillRect(0, 0, width(), _strip->y(), st::titleBg);\n'),
        ('	PaintBottomRoundedPlate(p, rect(), st::windowBg);\n}\n', '	PaintBottomRoundedPlate(p, rect(), st::titleBg);\n}\n'),
        ('		_tabsShadow->setVisible(sections.first);\n', '		_tabsShadow->setVisible(false);\n'),
        ('		_stripShadow->setVisible(shown);\n', '		_stripShadow->setVisible(false);\n'),
        ('	_headerShadow->setVisible(height == min);\n', '	_headerShadow->setVisible(false);\n'),
        ('	if (!local->readPref<bool>(kIntroTooltipShownPref)) {\n', '	if (!local->readPref<bool>(kIntroTooltipShownPref)\n		&& (st::walletCardBalanceTop < st::walletCardQrTop)) {\n'),
        ('	return QColor(0x73, 0x73, 0x73);\n', '	return QColor(0xe6, 0xe6, 0xea);\n'),
        ("""			q.save();
			q.translate(layout.addressBaseline, st::walletCardAddressSkip);
			q.rotate(90);
			q.drawText(0, -layout.addressFont->height, _addressLine1);
			q.drawText(0, 0, _addressLine2);
			q.restore();
""", """			const auto shown = _addressLine1.left(4)
				+ QString(3, QChar(0x2022))
				+ _addressLine2.right(4);
			q.drawText(
				(size.width()
					- st::walletCardContentLeft
					- layout.addressFont->width(shown)),
				(size.height()
					- st::walletCardContentLeft
					- layout.addressFont->descent),
				shown);
"""),
        ("""			_pinnedInner,
			object_ptr<Ui::SettingsSlider>(
				_pinnedInner,
				st::walletTabsSlider)));
""", """			_pinnedInner,
			object_ptr<Ui::SettingsSlider>(
				_pinnedInner,
				st::walletTabsSlider)),
		style::margins(),
		style::al_top);
"""),
        ("""	const auto rows = listWrap->entity();
""", """	const auto rows = listWrap->entity();
	rows->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(rows);
		auto hq = PainterHighQualityEnabler(p);
		const auto skip = style::ConvertScale(8);
		const auto radius = style::ConvertScale(18);
		p.setPen(Qt::NoPen);
		p.setBrush(Ui::Sand::Panel());
		p.drawRoundedRect(
			rows->rect().marginsRemoved({ skip, 0, skip, 0 }),
			radius,
			radius);
	}, rows->lifetime());
"""),
        ("""	paintBg(p, e->rect(), over);
	for (const auto &paint : _paintUnderRipple) {
		paint(p);
	}
	paintRipple(p, 0, 0);
""", """	if (over) {
		auto hq = PainterHighQualityEnabler(p);
		const auto skip = style::ConvertScale(12);
		const auto radius = style::ConvertScale(14);
		p.setPen(Qt::NoPen);
		p.setBrush(Ui::Sand::Hover());
		p.drawRoundedRect(
			rect().marginsRemoved({ skip, skip / 3, skip, skip / 3 }),
			radius,
			radius);
	}
	for (const auto &paint : _paintUnderRipple) {
		paint(p);
	}
"""))
    edit(S('wallet/wallet_card_space.cpp'),
        ("""	result.nameTop = card.height()
		- st::walletCardNameBottom
		- nameFont->ascent;
	result.nameMax = result.stripLeft
""", """	result.nameTop = st::walletCardQrTop
		+ (st::walletCardQrSize.height() - nameFont->height) / 2;
	result.nameMax = CardQrRect(card.width()).x()
"""))
    edit(S('wallet/wallet_card_gradient.cpp'),
        ('	p.setPen(Qt::NoPen);\n	p.setBrush(gradient);\n	p.drawRoundedRect(\n		rect,\n		st::walletCardQrRadius,\n', '	gradient.setStops({\n		{ 0., QColor(44, 44, 48) },\n		{ 1., QColor(36, 36, 40) },\n	});\n	p.setPen(Qt::NoPen);\n	p.setBrush(gradient);\n	p.drawRoundedRect(\n		rect,\n		st::walletCardQrRadius,\n'))
    edit(S('wallet/wallet.style'),
        ('walletCardQrSize: size(46px, 36px);', 'walletCardQrSize: size(36px, 36px);'),
        ('walletCardQrRadius: 10px;', 'walletCardQrRadius: 18px;'),
        ('walletCardQrRight: 42px;', 'walletCardQrRight: 14px;'),
        ('walletCardNameFont: font(13px semibold);', 'walletCardNameFont: font(15px semibold);'),
        ('walletCardAddressFont: font(9px semibold);', 'walletCardAddressFont: font(11px semibold);'),
        ('	maxHeight: 44px;\n	textFg: activeButtonFg;\n	style: TextStyle(defaultTextStyle) {\n		font: font(22px semibold);\n', '	maxHeight: 44px;\n	textFg: activeButtonFg;\n	style: TextStyle(defaultTextStyle) {\n		font: font(30px semibold);\n'),
        ('walletCardMarkSize: 20px;', 'walletCardMarkSize: 26px;'),
        ("""walletTabsSlider: SettingsSlider(defaultTabsSlider) {
	height: 39px;
	barTop: 36px;
	padding: 12px;
	strictSkip: 24px;
""", """walletTabsSlider: SettingsSlider(defaultTabsSlider) {
	height: 46px;
	barTop: 4px;
	barStroke: 34px;
	barRadius: 17px;
	barFgActive: windowBgRipple;
	labelTop: 12px;
	labelFgActive: windowBoldFg;
	rippleBg: transparent;
	rippleBgActive: transparent;
	padding: 18px;
	strictSkip: 36px;
"""))
    edit(S('info/profile/info_profile_top_bar.style'),
        ('infoProfileTopBarBalanceSkip: 22px;', 'infoProfileTopBarBalanceSkip: 18px;'))
    # The bar is under the words, or a wide one would hide them.
    bar = """	if (_st.barSnapToLabel) {
		const auto add = _st.barStroke / 2;
		const auto from = std::max(range.left - add, 0);
		const auto till = std::min(range.left + range.width + add, width());
		if (from < till) {
			drawRect(
				myrtlrect(from, _st.barTop, till - from, _st.barStroke),
				true);
		}
	}
"""
    first = """	enumerateSections([&](Section &section) {
		const auto activeWidth = _st.barSnapToLabel
"""
    edit(S('ui/widgets/discrete_sliders.cpp'), (bar, ''), (first, bar + first))
