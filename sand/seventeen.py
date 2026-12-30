"""0.17: the wallet on the left and its card of sand. Only the look, not the money."""
import os
import shutil


def apply(root, S, edit):
    here = os.path.dirname(os.path.abspath(__file__))
    for name in ('vault.h', 'vault.cpp'):
        shutil.copy(os.path.join(here, name), S('ui/effects/sand_' + name))
    edit(os.path.join(root, 'CMakeLists.txt'),
        ('    ui/effects/sand_marks.cpp\n', '    ui/effects/sand_vault.cpp\n    ui/effects/sand_vault.h\n    ui/effects/sand_marks.cpp\n'))
    card(S, edit)
    opening(S, edit)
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
