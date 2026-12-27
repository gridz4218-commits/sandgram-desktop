"""0.13: gifts in the profile, badges before the names, light sand."""
import os
import shutil


def apply(root, S, edit):
    here = os.path.dirname(os.path.abspath(__file__))
    for name in ('ring.h', 'ring.cpp', 'over.h', 'over.cpp', 'marks.h', 'marks.cpp'):
        shutil.copy(os.path.join(here, name), S('ui/effects/sand_' + name))
    edit(os.path.join(root, 'CMakeLists.txt'),
        ('    ui/effects/sand_picture.cpp\n', '    ui/effects/sand_marks.cpp\n    ui/effects/sand_marks.h\n    ui/effects/sand_over.cpp\n    ui/effects/sand_over.h\n    ui/effects/sand_ring.cpp\n    ui/effects/sand_ring.h\n    ui/effects/sand_picture.cpp\n'))
    names(S, edit)
    profile(S, edit)


BADGES = '#include "ui/effects/sand_badges.h"\n'


def names(S, edit):
    # The list of chats.
    edit(S('dialogs/ui/dialogs_layout.cpp'),
        ('#include "dialogs/ui/dialogs_layout.h"\n', '#include "dialogs/ui/dialogs_layout.h"\n\n' + BADGES),
        ('	p.setFont(st::semiboldFont);\n	const auto paintPeerBadge = [&](int rowNameWidth) {\n', '''	constexpr auto kSandOther = Flag::SavedMessages
		| Flag::RepliesMessages
		| Flag::VerifyCodes
		| Flag::HiddenAuthor
		| Flag::MyNotes;
	if (from && !(flags & kSandOther) && !(thread && thread->asTopic())) {
		const auto side = st::semiboldFont->height;
		rectForName.setLeft(rectForName.left() + SandBadges::Paint(
			p,
			from,
			rectForName.topLeft(),
			side,
			(context.active
				? st::dialogsNameFgActive
				: context.selected
				? st::dialogsNameFgOver
				: st::dialogsNameFg)->c));
	}
	p.setFont(st::semiboldFont);
	const auto paintPeerBadge = [&](int rowNameWidth) {
'''))
    # The found ones.
    edit(S('dialogs/dialogs_inner_widget.cpp'),
        ('#include "dialogs/dialogs_inner_widget.h"\n', '#include "dialogs/dialogs_inner_widget.h"\n\n' + BADGES),
        ('	const auto badgeWidth = result->badge.drawGetWidth(p, {\n', '''	rectForName.setLeft(rectForName.left() + SandBadges::Paint(
		p,
		peer,
		rectForName.topLeft(),
		st::semiboldFont->height,
		(context.active
			? st::dialogsNameFgActive
			: context.selected
			? st::dialogsNameFgOver
			: st::dialogsNameFg)->c));
	const auto badgeWidth = result->badge.drawGetWidth(p, {
'''))
    # Members and contacts.
    edit(S('boxes/peer_list_box.cpp'),
        ('#include "boxes/peer_list_box.h"\n', '#include "boxes/peer_list_box.h"\n\n' + BADGES),
        ('''	const auto info = peer()->botVerifyDetails();
	if (!info) {
		return 0;
	}
''', '''	const auto info = peer()->botVerifyDetails();
	const auto sandMarks = [&](int left) {
		return SandBadges::Paint(
			p,
			peer(),
			QPoint(nameLeft + left, nameTop),
			st::semiboldFont->height,
			st::windowBoldFg->c);
	};
	if (!info) {
		return sandMarks(0);
	}
'''),
        ('	return skip;// ? skip + st::dialogsChatTypeSkip) : 0;\n', '	return skip + sandMarks(skip);\n'))
    # The header of a chat.
    edit(S('history/view/history_view_top_bar_widget.cpp'),
        ('#include "ui/effects/sand.h"\n', '#include "ui/effects/sand.h"\n' + BADGES),
        ('	const auto natural = useTitle\n		? (_title.maxWidth() + _sandBadge)\n', '	const auto sandMarks = useTitle\n		? SandBadges::Width(namePeer, font->height)\n		: 0;\n	const auto natural = useTitle\n		? (_title.maxWidth() + _sandBadge + sandMarks)\n'),
        ('''			.rectForName = QRect(
				nameLeft,
				nameTop,
				nameWidth,
				font->height),
''', '''			.rectForName = QRect(
				nameLeft + sandMarks,
				nameTop,
				nameWidth - sandMarks,
				font->height),
'''),
        ('''		p.setPen(st::windowBoldFg);
		_title.draw(p, {
			.position = { nameLeft, nameTop },
			.availableWidth = std::max(nameWidth - badge, 1),
''', '''		SandBadges::Paint(
			p,
			namePeer,
			QPoint(nameLeft, nameTop),
			font->height,
			st::windowBoldFg->c);
		p.setPen(st::windowBoldFg);
		_title.draw(p, {
			.position = { nameLeft + sandMarks, nameTop },
			.availableWidth = std::max(nameWidth - badge - sandMarks, 1),
'''))
    # The authors in groups.
    skip = '''	const auto sandMarks = SandMarksSkip(from, availableWidth);
	availableLeft += verificationSkip + sandMarks;
	availableWidth -= verificationSkip + sandMarks;
'''
    edit(S('history/view/history_view_message.cpp'),
        ('#include "history/view/history_view_message.h"\n', '#include "history/view/history_view_message.h"\n\n' + BADGES),
        ('[[nodiscard]] int RevealLineRight(', '''[[nodiscard]] int SandMarksSkip(
		PeerData *from,
		int availableWidth = kMaxWidth) {
	const auto skip = SandBadges::Width(from, st::msgNameFont->height);
	return (availableWidth > 2 * skip) ? skip : 0;
}

[[nodiscard]] int RevealLineRight('''),
        ('		+ FromNameVerificationSkip(FromNameVerificationId(from))\n		+ name.maxWidth()\n', '		+ FromNameVerificationSkip(FromNameVerificationId(from))\n		+ SandMarksSkip(from)\n		+ name.maxWidth()\n'),
        ('	availableLeft += verificationSkip;\n	availableWidth -= verificationSkip;\n', skip),
        ('			verificationSkip + nameWidth,\n', '			verificationSkip + sandMarks + nameWidth,\n'),
        ('''		trect.topLeft(),
		nameFg,
		context.now);
''', '''		trect.topLeft(),
		nameFg,
		context.now);
	if (sandMarks) {
		SandBadges::Paint(
			p,
			from,
			QPoint(trect.left() + verificationSkip, trect.top()),
			st::msgNameFont->height,
			nameFg);
	}
'''),
        ('		availableLeft += verificationSkip;\n		availableWidth -= verificationSkip;\n', ''.join('	' + line + '\n' for line in skip.splitlines())),
        ('		- FromNameVerificationSkip(FromNameVerificationId(from), nameLineWidth)\n', '		- FromNameVerificationSkip(FromNameVerificationId(from), nameLineWidth)\n		- SandMarksSkip(from, nameLineWidth)\n'))


def profile(S, edit):
    # Who the person is, above the description.
    edit(S('info/profile/info_profile_inner_widget.cpp'),
        ('#include "info/profile/info_profile_inner_widget.h"\n', '#include "info/profile/info_profile_inner_widget.h"\n\n' + BADGES),
        ('	if (!_savedMessages) {\n		AddDetailsBlocks(\n', '''	if (!_savedMessages && !_topic && !_sublist) {
		blocks.add(
			SandBadges::Card(result.data(), _peer),
			SandBadges::CardShown(_peer));
		blocks.addSeparator();
	}
	if (!_savedMessages) {
		AddDetailsBlocks(
'''))
    edit(S('info/profile/info_profile_top_bar.h'),
        ('	void sandPaintTint(QPainter &p, QRect clip);\n', '''	void sandPaintTint(QPainter &p, QRect clip);
	void sandPaintAll(QPainter &p, QRect clip);
	void sandPaintGift(
		QPainter &p,
		QRect clip,
		const Data::EmojiStatusCollectible &gift);
	void sandPlaceRing();
	SandRing::Widget *_sandRing = nullptr;
'''),
        ('namespace Info::Profile {\n', 'namespace SandRing {\nclass Widget;\n} // namespace SandRing\n\nnamespace Info::Profile {\n'))
    edit(S('info/profile/info_profile_top_bar.cpp'),
        ('#include "ui/effects/sand.h"\n', '#include "ui/effects/sand.h"\n' + BADGES + '#include "ui/effects/sand_ring.h"\n'),
        # The place of the badges before the name.
        ('	const auto titleWidth = width()\n', '''	const auto sandHeight = anim::interpolate(
		st::semiboldFont->height,
		_title->st().style.font->height * 4 / 5,
		progressCurrent);
	const auto sandMarks = _topic
		? 0
		: SandBadges::Width(_peer, sandHeight);
	badgesWidth += sandMarks;
	const auto titleWidth = width()
'''),
        ('	totalElementsWidth += botVerifySkip;\n', '	totalElementsWidth += botVerifySkip + sandMarks;\n'),
        ('	_title->moveToLeft(titleLeft, titleTop);\n', '''	_sandMarksPlace = sandMarks
		? QRect(
			titleLeft,
			titleTop + (_title->height() - sandHeight) / 2,
			sandMarks,
			sandHeight)
		: QRect();
	titleLeft += sandMarks;
	_title->moveToLeft(titleLeft, titleTop);
'''),
        ('			updateCollectibleStatus();\n		}\n', '			updateCollectibleStatus();\n		}\n		updateLabelsPosition();\n'),
        ('''	_hasGradientBg = (collectible != nullptr)
		|| (colorProfile && colorProfile->bg.size() > 1);
''', '''	_hasGradientBg = (colorProfile && colorProfile->bg.size() > 1);
'''),
        ('	adjustColors(collectible\n		? std::optional<QColor>(collectible->edgeColor)\n', '''	sandPlaceRing();
	adjustColors(collectible
		? std::optional<QColor>(Ui::BlendColors(
			collectible->edgeColor,
			Ui::Sand::Bg(),
			0.55))
'''),
        ('''			adjustColors(_sandTint.isValid()
				? std::optional<QColor>''', '''			adjustColors(effectiveCollectible()
				? std::optional<QColor>(Ui::BlendColors(
					effectiveCollectible()->edgeColor,
					Ui::Sand::Bg(),
					0.55))
				: _sandTint.isValid()
				? std::optional<QColor>'''),
        # One frame of the sand paints only its own small piece.
        ('	setupStoryOutline();\n', '''	setupStoryOutline();
	if (!_topic && !_savedMessages) {
		_sandRing = Ui::CreateChild<SandRing::Widget>(
			this,
			[=](QPainter &p, QRect clip) { sandPaintAll(p, clip); });
		_sandRing->setSlow(Ui::Sand::Weak());
		rpl::combine(
			_progress.value(),
			sizeValue(),
			_sandExtra.value()
		) | rpl::on_next([=] {
			sandPlaceRing();
		}, lifetime());
	}
'''),
        ('''void TopBar::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	const auto geometry = userpicGeometry();
	const auto clipBounds = e->region().boundingRect();
''', '''void TopBar::sandPlaceRing() {
	if (!_sandRing) {
		return;
	}
	const auto circle = sandCircle();
	const auto add = circle.width() * 9 / 20;
	const auto top = std::max(circle.y() - add, 0);
	const auto bottom = std::min(
		circle.y() + circle.height() + add,
		_title->y());
	const auto good = (Ui::Sand::ProfileSand() == 1)
		&& (_progress.current() > 0.985)
		&& !_sandOpen
		&& !_sandOpenAnimation.animating()
		&& (bottom > circle.y() + circle.height());
	const auto gift = effectiveCollectible();
	const auto color = [&] {
		if (!gift || !gift->centerColor.isValid()) {
			return Ui::Sand::Fg();
		}
		// Lighter than the gift, so the sand is seen on its color.
		const auto value = gift->centerColor.toHsl();
		return QColor::fromHslF(
			std::max(value.hslHueF(), 0.f),
			(value.hslSaturationF() > 0.08) ? 1.f : 0.f,
			0.8f);
	}();
	_sandRing->setColor(color, !_sandRing->isHidden());
	if (good) {
		_sandRing->setPlace(circle, QRect(
			circle.x() - add,
			top,
			circle.width() + 2 * add,
			bottom - top));
	}
	if (_sandRing->isHidden() == good) {
		_sandRing->setVisible(good);
		if (good) {
			_sandRing->raise();
		}
	}
	_sandRing->forget();
}

// The color of the gift is around the photo and goes down into the black.
void TopBar::sandPaintGift(
		QPainter &p,
		QRect clip,
		const Data::EmojiStatusCollectible &gift) {
	const auto ratio = style::DevicePixelRatio();
	const auto high = maximumHeight();
	const auto middle = st::infoProfileTopBarPhotoTop
		+ st::infoProfileTopBarPhotoSize / 2;
	const auto black = Ui::Sand::Bg();
	if (_cachedGradient.width() != width() * ratio
		|| _cachedGradient.height() != high * ratio) {
		_cachedGradient = QImage(
			QSize(width(), high) * ratio,
			QImage::Format_ARGB32_Premultiplied);
		_cachedGradient.setDevicePixelRatio(ratio);
		_cachedGradient.fill(black);
		auto q = QPainter(&_cachedGradient);
		const auto edge = gift.edgeColor;
		auto gradient = QRadialGradient(
			QPointF(width() / 2., middle),
			std::min(width() * 0.84, double(high - middle)));
		gradient.setColorAt(0., gift.centerColor);
		gradient.setColorAt(0.46, edge);
		gradient.setColorAt(0.76, Ui::BlendColors(edge, black, 0.62));
		gradient.setColorAt(1., black);
		q.fillRect(0, 0, width(), high, gradient);
	}
	const auto shift = sandCircle().center().y() - middle;
	p.save();
	if (clipTouchesRoundedCorners(clip)) {
		const auto radius = st::boxRadius;
		auto path = QPainterPath();
		path.addRoundedRect(
			rect() + QMargins{ 0, 0, 0, radius + 1 },
			radius,
			radius);
		p.setRenderHint(QPainter::Antialiasing);
		p.setClipPath(path);
	}
	if (shift < 0 || height() > high) {
		p.fillRect(clip, black);
	}
	p.drawImage(0, std::min(shift, 0), _cachedGradient);
	p.restore();
}

void TopBar::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	sandPaintAll(p, e->region().boundingRect());
	if (_sandRing) {
		_sandRing->forget();
	}
}

void TopBar::sandPaintAll(QPainter &p, QRect clipBounds) {
	const auto geometry = userpicGeometry();
'''),
        ('	if (_sandTint.isValid()) {\n		sandPaintTint(p, clipBounds);\n', '''	if (const auto gift = effectiveCollectible()) {
		sandPaintGift(p, clipBounds, *gift);
	} else if (_sandTint.isValid()) {
		sandPaintTint(p, clipBounds);
'''),
        ('''		Ui::Sand::PaintOrbit(
			p,
			this,
			sandCircle(),
			(1. - 2. * opened) * _progress.current());
''', '''		const auto shown = (1. - 2. * opened) * _progress.current();
		if (_sandRing && Ui::Sand::ProfileSand() == 1) {
			if (_sandRing->isHidden()) {
				_sandRing->paintStill(p, sandCircle(), shown);
			}
		} else {
			Ui::Sand::PaintOrbit(p, this, sandCircle(), shown);
		}
'''),
        ('void TopBar::sandApply() {\n', 'void TopBar::sandApply() {\n	sandPlaceRing();\n'),
        ('	paintTabSubtitle(p);\n}\n', '''	paintTabSubtitle(p);
	if (!_sandMarksPlace.isEmpty() && !_sandOpen) {
		const auto gift = effectiveCollectible();
		SandBadges::Paint(
			p,
			_peer,
			_sandMarksPlace.topLeft(),
			_sandMarksPlace.height(),
			(gift && gift->textColor.isValid())
				? gift->textColor
				: Ui::Sand::Fg());
	}
}
'''))
    edit(S('info/profile/info_profile_top_bar.h'),
        ('	SandRing::Widget *_sandRing = nullptr;\n', '	SandRing::Widget *_sandRing = nullptr;\n	QRect _sandMarksPlace;\n'))
