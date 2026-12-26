"""0.08: the new chat screen, the menu, the updater, winter and one data folder."""
import os, shutil

here = os.path.dirname(os.path.abspath(__file__))


def apply(root, S, edit):
    names = ('update', 'menu', 'nav')
    for name in names:
        for kind in ('cpp', 'h'):
            shutil.copy(os.path.join(here, f'{name}.{kind}'), S(f'ui/effects/sand_{name}.{kind}'))
    edit(os.path.join(root, 'CMakeLists.txt'),
        ('    ui/effects/sand_demo.cpp\n', '    ui/effects/sand_demo.cpp\n' + ''.join(
            f'    ui/effects/sand_{name}.{kind}\n' for name in names for kind in ('cpp', 'h'))))
    chat(S, edit)
    data(S, edit)
    rail(root, S, edit)
    profile(S, edit)
    settings(S, edit)
    columns(S, edit)
    gifts(S, edit)


CHAT = r'''bool ChatWidget::sandHold(Api::SendOptions options) {
	using namespace SandTools;
	const auto field = _composeControls->sandField();
	if (_sandReleasing) {
		return false;
	} else if (_sandHeld) {
		// The second message or Enter sends the first one right now.
		const auto empty = field->getLastText().trimmed().isEmpty();
		if (empty && crl::now() - _sandHeldAt < 600) {
			// The same press came twice.
			return true;
		}
		sandRelease();
		if (empty) {
			return true;
		}
	}
	const auto text = _composeControls->getTextWithAppliedMarkdown();
	if (!On(Tool::Undo)
		|| !_canSendMessages
		|| options.scheduled
		|| options.shortcutId
		|| text.text.trimmed().isEmpty()
		|| text.text.startsWith('/')
		|| _composeControls->isEditingMessage()
		|| _composeControls->webPageDraft().removed
		|| _scroll->isHidden()
		|| showSlowmodeError()) {
		return false;
	}
	_sandHeldText = text;
	_sandHeldOptions = options;
	_sandHeldAt = crl::now();
	_composeControls->setText({});
	_sandHeld = base::make_unique_q<Held>(
		this,
		text.text,
		[=] { crl::on_main(this, [=] { sandTakeBack(true); }); },
		[=] { sandRelease(); });
	_sandHeld->show();
	sandPlace();
	return true;
}

void ChatWidget::sandRelease() {
	if (!_sandHeld) {
		return;
	}
	_sandHeld = nullptr;
	const auto text = base::take(_sandHeldText);
	const auto options = base::take(_sandHeldOptions);
	const auto typed = _composeControls->sandField()->getTextWithTags();
	auto sent = false;
	_sandReleasing = true;
	Ui::Sand::Pulse(this);
	sendTextWithTags(text, false, options, [&] { sent = true; });
	_sandReleasing = false;
	if (!sent) {
		// Something is wrong with it, so the text goes back to the field.
		auto back = text;
		if (!typed.text.isEmpty()) {
			back.text += '\n' + typed.text;
		}
		_composeControls->setText(back);
	} else if (!typed.text.isEmpty()) {
		_composeControls->setText(typed);
	}
}

void ChatWidget::sandTakeBack(bool animated) {
	if (!_sandHeld) {
		return;
	}
	const auto field = _composeControls->sandField();
	if (animated) {
		Ui::Sand::Fly(
			this,
			_sandHeld->picture(),
			_sandHeld->bubble(),
			QRect(field->mapTo(this, QPoint()), field->size()));
	}
	_sandHeld = nullptr;
	auto text = base::take(_sandHeldText);
	const auto typed = field->getTextWithTags();
	if (!typed.text.isEmpty()) {
		text.text += '\n' + typed.text;
	}
	_composeControls->setText(text);
	if (animated) {
		_composeControls->focus();
	}
}

void ChatWidget::sandLeave() {
	if (!_sandHeld) {
		return;
	}
	if (Core::Quitting() || !session().account().sessionExists()) {
		// The message is not lost, it becomes a draft.
		sandTakeBack(false);
		return;
	}
	_sandHeld = nullptr;
	auto message = Api::MessageToSend(
		prepareSendAction(base::take(_sandHeldOptions)));
	message.textWithTags = base::take(_sandHeldText);
	message.action.clearDraft = false;
	session().api().sendMessage(std::move(message));
}

void ChatWidget::sandCheckLayout() {
	using namespace SandTools;
	const auto field = _composeControls->sandField();
	const auto text = field->getTextWithTags();
	const auto fixed = (On(Tool::Layout)
		&& !field->isHidden()
		&& text.tags.isEmpty())
		? OtherLayout(text.text)
		: QString();
	if (fixed.isEmpty()) {
		if (_sandFix) {
			_sandFix->hide();
		}
		return;
	}
	if (!_sandFix) {
		_sandFix = base::make_unique_q<Pill>(this);
		_sandFix->setClickedCallback([=] {
			const auto now = OtherLayout(field->getLastText());
			if (!now.isEmpty()) {
				crl::on_main(this, [=] {
					_composeControls->setText({ now, {} });
					_composeControls->focus();
				});
			}
		});
	}
	_sandFix->setText(
		Ui::Sand::Word("Fix: ", "Исправить: ") + fixed,
		width() - 2 * field->mapTo(this, QPoint()).x());
	_sandFix->show();
	sandPlace();
}

void ChatWidget::sandPlace() {
	const auto bottom = _scroll->y() + _scroll->height();
	if (_sandHeld) {
		_sandHeld->place({ 0, _scroll->y(), width(), _scroll->height() });
		_sandHeld->raise();
	}
	if (_sandFix && !_sandFix->isHidden()) {
		_sandFix->move(
			_composeControls->sandField()->mapTo(this, QPoint()).x(),
			bottom - _sandFix->height() - Ui::Sand::Gap());
		_sandFix->raise();
	}
}

'''


def chat(S, edit):
    # Telegram opens every chat with ChatWidget, not with the old HistoryWidget.
    edit(S('history/view/controls/history_view_compose_controls.h'),
        ('	[[nodiscard]] Ui::InputField *fieldForMention() const;\n', '	[[nodiscard]] Ui::InputField *fieldForMention() const;\n	[[nodiscard]] not_null<Ui::InputField*> sandField() const {\n		return _field.get();\n	}\n'))
    edit(S('history/view/history_view_chat_section.h'),
        ('#pragma once\n', '#pragma once\n\n#include "api/api_common.h"\n'),
        ('namespace HistoryView {\n', 'namespace SandTools {\nclass Pill;\nclass Held;\n} // namespace SandTools\n\nnamespace HistoryView {\n'),
        ('	SendPaymentHelper _sendPayment;\n', '''	[[nodiscard]] bool sandHold(Api::SendOptions options);
	void sandRelease();
	void sandTakeBack(bool animated);
	void sandLeave();
	void sandCheckLayout();
	void sandPlace();
	base::unique_qptr<SandTools::Pill> _sandFix;
	base::unique_qptr<SandTools::Held> _sandHeld;
	TextWithTags _sandHeldText;
	Api::SendOptions _sandHeldOptions;
	crl::time _sandHeldAt = 0;
	bool _sandReleasing = false;

	SendPaymentHelper _sendPayment;
'''))
    edit(S('history/view/history_view_chat_section.cpp'),
        ('#include "ui/effects/sand.h"\n', '#include "ui/effects/sand.h"\n#include "ui/effects/sand_tools.h"\n#include "main/main_account.h"\n#include "core/application.h"\n'),
        ('ChatWidget::~ChatWidget() {\n', 'ChatWidget::~ChatWidget() {\n	sandLeave();\n'),
        ('void ChatWidget::send(Api::SendOptions options) {\n	if (monoforumReplyMissing()) {\n		return;\n', 'void ChatWidget::send(Api::SendOptions options) {\n	if (monoforumReplyMissing() || sandHold(options)) {\n		return;\n'),
        ('	options.fromStickerSet = _composeControls->hasEmojiFromPack();\n', '	Ui::Sand::Pulse(this);\n	options.fromStickerSet = _composeControls->hasEmojiFromPack();\n'),
        ('	_composeControls->hasSendTextValue(\n', '	_composeControls->sandField()->changes(\n	) | rpl::on_next([=] {\n		sandCheckLayout();\n	}, lifetime());\n\n	_composeControls->hasSendTextValue(\n'),
        ('	_composeControlsTop = composeTop;\n', '	_composeControlsTop = composeTop;\n	if (_sandHeld || _sandFix) {\n		crl::on_main(this, [=] { sandPlace(); });\n	}\n'),
        ('void ChatWidget::send() {\n', CHAT + 'void ChatWidget::send() {\n'))


def data(S, edit):
    # The account stays after an update: one folder for all versions.
    edit(S('logs.cpp'),
        ('#include "logs.h"\n', '#include "logs.h"\n\n#include "ui/effects/sand_update.h"\n'),
        ('		cForceWorkingDir(cExeDir());\n', """		const auto custom = launcher.arguments().contains(u"-workdir"_q);
		const auto sand = custom
			? QString()
			: SandUpdate::DataFolder(cExeDir(), psAppDataPath());
		cForceWorkingDir(sand.isEmpty() ? cExeDir() : sand);
"""))
    edit(S('core/application.cpp'),
        ('#include "ui/effects/sand_tools.h"\n', '#include "ui/effects/sand_tools.h"\n#include "ui/effects/sand_update.h"\n'),
        ('	SandTools::Start();\n', '	SandTools::Start();\n	SandUpdate::Start();\n'))


def rail(root, S, edit):
    # Numbers in place of the dots.
    path = os.path.join(root, 'lib_ui', 'ui', 'widgets', 'side_bar_button.cpp')
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read().replace('\r\n', '\n')
    a = text.index('		if (_iconCacheBadgeWidth && !_active) {\n')
    b = text.index('		return;\n', a)
    text = text[:a] + """		if (_iconCacheBadgeWidth) {
			const auto high = style::ConvertScale(17);
			auto font = st::semiboldFont->f;
			font.setPixelSize(style::ConvertScale(11));
			p.setFont(font);
			const auto text = _badge.toString();
			const auto wide = std::max(
				p.fontMetrics().horizontalAdvance(text)
					+ style::ConvertScale(8),
				high);
			const auto ring = style::ConvertScale(2);
			const auto pill = QRect(
				width() - wide - ring,
				circle.y() + ring,
				wide,
				high);
			auto hq = PainterHighQualityEnabler(p);
			p.setPen(Qt::NoPen);
			p.setBrush(st::sideBarBg);
			const auto outer = pill.marginsAdded({ ring, ring, ring, ring });
			p.drawRoundedRect(outer, outer.height() / 2., outer.height() / 2.);
			p.setBrush(_badgeMuted ? st::sideBarBgRipple : st::activeButtonBg);
			p.drawRoundedRect(pill, high / 2., high / 2.);
			p.setPen(_badgeMuted ? st::windowBoldFg : st::activeButtonFg);
			p.drawText(pill, Qt::AlignCenter, text);
		}
""" + text[b:]
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(text)

    # One button at the bottom: the own photo with a small gear.
    edit(S('window/window_filters_menu.cpp'),
        ('#include "ui/effects/sand_badges.h"\n', '#include "ui/effects/sand_badges.h"\n#include "ui/effects/sand_menu.h"\n#include "ui/painter.h"\n'),
        ('			_outer.height() - st::sandRailTop - st::sandRailBottom));\n', """			_outer.height() - st::sandRailTop - st::sandRailBottom));
		Ui::Sand::PaintDrift(p, QRect(
			st::sandRailLeft,
			st::sandRailTop,
			st::sandRailWidth,
			_outer.height() - st::sandRailTop - st::sandRailBottom), 1);
"""),
        ('		const auto menuTop = _sandMe.y() - _menu.height();\n', '		const auto menuTop = _sandMe.y() - st::sandRailPadding;\n		_menu.hide();\n'),
        ('		_session->widget()->showMainMenu();\n', '		SandMenu::Show(\n			_session,\n			_sandMe.mapToGlobal(_sandMe.rect().center()));\n'),
        ('		if (_sandOthers > 0) {\n			// Something new in another account.\n', """		{
			const auto size = style::ConvertScale(18);
			const auto gear = QRect(
				_sandMe.width() - size,
				_sandMe.height() - size,
				size,
				size);
			const auto ring = style::ConvertScale(2);
			Ui::Sand::PaintCircle(p, gear, Ui::Sand::Rail());
			Ui::Sand::PaintCircle(
				p,
				gear.marginsRemoved({ ring, ring, ring, ring }),
				Ui::Sand::Accent());
			auto hq = PainterHighQualityEnabler(p);
			const auto center = QRectF(gear).center();
			auto pen = QPen(Ui::Sand::OnAccent());
			pen.setWidthF(style::ConvertScale(13) / 10.);
			pen.setCapStyle(Qt::RoundCap);
			p.setPen(pen);
			p.setBrush(Qt::NoBrush);
			const auto radius = style::ConvertScale(5) / 2.;
			p.drawEllipse(center, radius, radius);
			for (auto i = 0; i != 6; ++i) {
				p.save();
				p.translate(center);
				p.rotate(i * 60.);
				p.drawLine(
					QPointF(0., radius),
					QPointF(0., radius + style::ConvertScale(15) / 10.));
				p.restore();
			}
		}
		if (_sandOthers > 0) {
			// Something new in another account.
"""))


def profile(S, edit):
    # Everyone's ID, a press copies it.
    edit(S('info/profile/info_profile_actions.cpp'),
        ('#include "info/profile/info_profile_actions.h"\n', '#include "info/profile/info_profile_actions.h"\n\n#include "ui/effects/sand.h"\n'),
        ('	raw->toggleOn(tracker.atLeastOneShownValue());\n', """	if (!_topic) {
		const auto id = QString::number(
			_peer->id.value & PeerId::kChatTypeMask);
		addInfoOneLine(
			rpl::single(Ui::Sand::Word("ID", "ID, нажми и скопируется")),
			rpl::single(tr::link(id, u"internal:~peer_id~:copy:"_q + id)),
			QString());
	}
	raw->toggleOn(tracker.atLeastOneShownValue());
"""))


def settings(S, edit):
    path = S('settings/sections/settings_main.cpp')
    edit(path,
        ('#include "ui/effects/sand_tools.h"\n', '#include "ui/effects/sand_tools.h"\n#include "ui/effects/sand_update.h"\n'),
        ('	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word("Useful", "Полезное")));\n', UPDATE + '	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word("Useful", "Полезное")));\n'))
    edit(S('history/view/history_view_chat_section.cpp'),
        ('void ChatWidget::paintEvent(QPaintEvent *e) {\n', 'void ChatWidget::paintEvent(QPaintEvent *e) {\n	const auto sandDrift = gsl::finally([&] {\n		if (Ui::Sand::Winter()\n			&& !_composeControls->sandField()->isHidden()\n			&& !animatingShow()) {\n			auto p = QPainter(this);\n			const auto side = Ui::Sand::Side(width());\n			Ui::Sand::PaintDrift(p, QRect(\n				side + style::ConvertScale(52),\n				_composeControlsTop,\n				width() - 2 * side - style::ConvertScale(52),\n				style::ConvertScale(44)), 2);\n		}\n	});\n'))


def columns(S, edit):
    # Settings: sections are on the left, their contents are on the right.
    edit(S('settings/sections/settings_main.h'),
        ('[[nodiscard]] Type MainId();\n', '[[nodiscard]] Type MainId();\n[[nodiscard]] Type SandgramId();\n'))
    edit(S('settings/sections/settings_main.cpp'),
        ('Type MainId() {\n', 'Type SandgramId() {\n	return SandgramSection::Id();\n}\n\nType MainId() {\n'))
    edit(S('info/info_layer_widget.h'),
        ('class LayerWidget\n', 'class LayerWidget;\n\n} // namespace Info\n\nnamespace SandNav {\nclass Column;\n} // namespace SandNav\n\nnamespace Info {\n\nclass LayerWidget\n'),
        ('	object_ptr<WrapWidget> _contentWrap;\n', '	object_ptr<WrapWidget> _contentWrap;\n	QPointer<SandNav::Column> _sandNav;\n'),
        ('	[[nodiscard]] QRect countGeometry(int newWidth);\n', '	[[nodiscard]] QRect countGeometry(int newWidth);\n	[[nodiscard]] int sandNavWidth() const;\n'))
    path = S('info/info_layer_widget.cpp')
    edit(path,
        ('#include "ui/effects/sand.h"\n', '#include "ui/effects/sand.h"\n#include "ui/effects/sand_nav.h"\n#include "info/info_controller.h"\n'),
        ('	controller->registerActiveLayerSection(_contentWrap.data());\n', """	const auto section = _contentWrap->controller()->section();
	if (section.type() == Section::Type::Settings) {
		_sandNav = Ui::CreateChild<SandNav::Column>(
			this,
			controller,
			section.settingsType());
	}
	controller->registerActiveLayerSection(_contentWrap.data());
"""),
        ('		resizeToWidth(MaxVisibleSize(parentSize).width());\n', """		const auto nav = sandNavWidth();
		if (_sandNav) {
			_sandNav->setVisible(nav > 0);
		}
		resizeToWidth(MaxVisibleSize(parentSize).width() + nav);
"""),
        ('int LayerWidget::resizeGetHeight(int newWidth) {\n', """int LayerWidget::sandNavWidth() const {
	if (!_sandNav || !parentWidget()) {
		return 0;
	}
	const auto nav = SandNav::Column::Width();
	const auto needed = st::infoDesiredWidth
		+ nav
		+ 2 * st::infoMinimalLayerMargin;
	return (parentWidget()->width() >= needed) ? nav : 0;
}

int LayerWidget::resizeGetHeight(int newWidth) {
"""),
        ('	accumulate_min(desiredHeight, maxVisibleHeight - newBottom);\n', """	accumulate_min(desiredHeight, maxVisibleHeight - newBottom);
	const auto nav = sandNavWidth();
	if (nav) {
		// The window does not jump when another section is chosen.
		desiredHeight = maxVisibleHeight - newBottom;
	}
"""),
        ('	const auto contentLeft = 0;\n', '	const auto contentLeft = nav;\n'),
        ('	const auto contentWidth = newWidth;\n', '	const auto contentWidth = newWidth - nav;\n'),
        ('	auto additionalScroll = std::min(scrollTillBottom, newBottom);\n', '	auto additionalScroll = nav\n		? 0\n		: std::min(scrollTillBottom, newBottom);\n'),
        ('	return QRect(newLeft, newTop, newWidth, desiredHeight);\n', """	if (nav) {
		_sandNav->setGeometry(0, 0, nav, desiredHeight);
	}
	return QRect(newLeft, newTop, newWidth, desiredHeight);
"""),
        ('	const auto clip = e->rect();\n	const auto radius = st::boxRadius;\n', """	const auto clip = e->rect();
	const auto radius = st::boxRadius;
	if (sandNavWidth()) {
		Ui::Sand::PaintPanel(p, rect(), Ui::Sand::Bg(), radius);
	}
"""))


def gifts(S, edit):
    # Pinned gifts live in bubbles on one ring around the photo. The ring
    # stands still until somebody turns it.
    edit(S('info/profile/info_profile_top_bar.h'),
        ('	[[nodiscard]] QRect sandCircle() const;\n', """	[[nodiscard]] QRect sandCircle() const;
	[[nodiscard]] float64 sandGiftAngle(int position) const;
	void sandGiftEvent(int position, not_null<QEvent*> e);
	void sandGiftStep();
	Ui::Animations::Basic _sandGiftMotion;
	QPoint _sandGiftPress;
	QPointF _sandGiftAt;
	int _sandGiftPulled = -1;
	float64 _sandGiftPull = 0.;
	float64 _sandGiftTurn = 0.05;
	float64 _sandGiftSpeed = 0.;
	crl::time _sandGiftTime = 0;
	bool _sandGiftHolds = false;
	bool _sandGiftMoved = false;
"""),
        ('	void paintPinnedToTopGifts(\n', '	void paintPinnedToTopGifts(\n		bool front,\n'),
        ('		QImage bg;\n		QImage lastFrame;\n', '		QImage bg;\n		QColor tint;\n		QImage lastFrame;\n'))
    path = S('info/profile/info_profile_top_bar.cpp')
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read().replace('\r\n', '\n')
    def once(old, new):
        nonlocal text
        if text.count(old) != 1:
            raise SystemExit(f'gifts: {text.count(old)} of {old[:60]!r}')
        text = text.replace(old, new)
    once('#include "info/profile/info_profile_top_bar.h"\n', '#include "info/profile/info_profile_top_bar.h"\n\n#include <QtWidgets/QApplication>\n')
    once('			paintPinnedToTopGifts(p, clipBounds, geometry);\n', '			paintPinnedToTopGifts(false, p, clipBounds, geometry);\n')
    once('		paintStoryOutline(p, geometry);\n	}\n\n	paintTabSubtitle(p);\n', """		paintStoryOutline(p, geometry);
	}
	if (!_sandOpen && !_sandOpenAnimation.animating()) {
		paintPinnedToTopGifts(true, p, clipBounds, geometry);
		p.setOpacity(1.);
	}

	paintTabSubtitle(p);
""")
    a = text.index('	auto giftPos = QPointF();\n	auto delayValue = 0.;\n	switch (position) {\n')
    b = text.index('	const auto delayFraction = 0.2;\n', a)
    text = text[:a] + """	const auto angle = sandGiftAngle(position);
	auto giftPos = QPointF(
		acx + std::cos(angle) * style::ConvertScale(112),
		acy + std::sin(angle) * style::ConvertScale(47));
	if (position == _sandGiftPulled) {
		giftPos += (_sandGiftAt - giftPos) * _sandGiftPull;
	}
	const auto delayValue = (position % 3) * 0.8;
	Q_UNUSED(aw);
	Q_UNUSED(ah);

""" + text[b:]
    once('QPointF TopBar::calculateGiftPosition(\n', GIFTS + 'QPointF TopBar::calculateGiftPosition(\n')
    once('void TopBar::paintPinnedToTopGifts(\n		QPainter &p,\n', 'void TopBar::paintPinnedToTopGifts(\n		bool front,\n		QPainter &p,\n')
    once("""		const auto giftPos = calculateGiftPosition(
			gift.position,
			progress,
			userpicRect);

		const auto alpha = progress;
""", """		const auto pulled = (gift.position == _sandGiftPulled)
			&& (_sandGiftPull > 0.02);
		const auto depth = std::sin(sandGiftAngle(gift.position));
		if ((pulled || depth >= 0.) != front) {
			continue;
		}
		const auto giftPos = calculateGiftPosition(
			gift.position,
			progress,
			userpicRect);

		const auto alpha = progress;
""")
    a = text.index('			auto target = QRectF(resultPos, QSizeF(frameSize, frameSize));\n')
    b = text.index('				p.drawImage(resultPos, frameToRender);\n			}\n', a)
    b = text.index('			}\n', b) + len('			}\n')
    text = text[:a] + """			Q_UNUSED(resultPos);
			const auto scale = (1. + depth * 0.13)
				* (pulled ? (1. + 0.15 * _sandGiftPull) : 1.);
			const auto radius = frameSize * 0.76 * scale;
			const auto side = frameSize * scale;
			const auto target = QRectF(
				giftPos.x() - radius * 1.2,
				giftPos.y() - radius * 1.2,
				radius * 2.4,
				radius * 2.4);
			if (target.intersects(QRectF(clip))) {
				auto hq = PainterHighQualityEnabler(p);
				Ui::Sand::PaintBubble(
					p,
					giftPos,
					radius,
					gift.tint,
					gift.position * 1.7 + _sandGiftTurn * 3.,
					std::abs(_sandGiftSpeed) / 6. + (pulled ? _sandGiftPull * 0.5 : 0.));
				p.drawImage(
					QRectF(
						giftPos.x() - side / 2.,
						giftPos.y() - side / 2.,
						side,
						side),
					frameToRender);
			}
""" + text[b:]
    once('		entry.position = positions[i];\n', '		if (const auto &unique = gift.info.unique) {\n			entry.tint = unique->backdrop.centerColor;\n		}\n		entry.position = i;\n')
    once('		entry.button->setClickedCallback([=, giftData = gift, peer = _peer] {\n', """		entry.button->events(
		) | rpl::on_next([=](not_null<QEvent*> e) {
			sandGiftEvent(i, e);
		}, entry.button->lifetime());
		entry.button->setClickedCallback([=, giftData = gift, peer = _peer] {
			if (_sandGiftMoved) {
				return;
			}
""")
    once('	ranges::shuffle(positions);\n', '	Q_UNUSED(positions);\n')
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(text)


GIFTS = r"""float64 TopBar::sandGiftAngle(int position) const {
	const auto count = std::max(int(_pinnedToTopGifts.size()), 1);
	return _sandGiftTurn + position * 2. * M_PI / std::max(count, 3);
}

void TopBar::sandGiftEvent(int position, not_null<QEvent*> e) {
	const auto type = e->type();
	if (type == QEvent::MouseButtonPress) {
		const auto mouse = static_cast<QMouseEvent*>(e.get());
		_sandGiftPress = mouse->globalPosition().toPoint();
		_sandGiftHolds = (mouse->button() == Qt::LeftButton);
		_sandGiftMoved = false;
	} else if (type == QEvent::MouseMove && _sandGiftHolds) {
		const auto point = static_cast<QMouseEvent*>(
			e.get())->globalPosition().toPoint();
		if (!_sandGiftMoved
			&& (point - _sandGiftPress).manhattanLength()
				< QApplication::startDragDistance()) {
			return;
		}
		_sandGiftMoved = true;
		_sandGiftPulled = position;
		_sandGiftAt = QPointF(mapFromGlobal(point));
		_sandGiftAt.setX(std::clamp(_sandGiftAt.x(), 0., width() * 1.));
		_sandGiftAt.setY(std::clamp(_sandGiftAt.y(), 0., height() * 1.));
		if (!_sandGiftMotion.animating()) {
			_sandGiftTime = crl::now();
			_sandGiftMotion.init([=] { sandGiftStep(); return true; });
			_sandGiftMotion.start();
		}
	} else if (type == QEvent::MouseButtonRelease) {
		_sandGiftHolds = false;
	}
}

void TopBar::sandGiftStep() {
	const auto now = crl::now();
	const auto passed = std::clamp(
		(now - std::exchange(_sandGiftTime, now)) / 1000.,
		0.001,
		0.05);
	if (_sandGiftHolds) {
		_sandGiftPull += (1. - _sandGiftPull) * std::min(passed * 16., 1.);
		const auto center = QRectF(userpicGeometry()).center();
		const auto x = (_sandGiftAt.x() - center.x())
			/ style::ConvertScale(112);
		const auto y = (_sandGiftAt.y() - center.y())
			/ style::ConvertScale(47);
		if (x * x + y * y > 0.2) {
			// The whole ring follows the bubble in the hand.
			const auto full = 2. * M_PI;
			auto delta = std::atan2(y, x) - sandGiftAngle(_sandGiftPulled);
			delta -= full * std::round(delta / full);
			const auto step = delta * std::min(passed * 13., 1.);
			_sandGiftTurn += step;
			_sandGiftSpeed += (std::clamp(step / passed, -8., 8.)
				- _sandGiftSpeed) * 0.3;
		}
	} else {
		_sandGiftPull *= std::exp(-passed * 9.);
		_sandGiftSpeed *= std::exp(-passed * 1.7);
		_sandGiftTurn += _sandGiftSpeed * passed;
		if (_sandGiftPull < 0.005 && std::abs(_sandGiftSpeed) < 0.03) {
			_sandGiftPull = 0.;
			_sandGiftSpeed = 0.;
			_sandGiftPulled = -1;
			_sandGiftMotion.stop();
		}
	}
	if (!_sandGiftHolds) {
		updateGiftButtonsGeometry(_progress.current(), userpicGeometry());
	}
	update();
}

"""


UPDATE = r"""	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word("Update", "Обновление")));
	builder.addButton({
		.id = u"sandgram/update"_q,
		.title = SandUpdate::Value() | rpl::map(SandUpdate::Text),
		.icon = { &st::menuIconDownload },
		.label = SandUpdate::Value() | rpl::map(SandUpdate::Action),
		.onClick = [] { SandUpdate::Next(); },
		.keywords = { u"sandgram"_q, u"update"_q },
	});
	{
		const auto snow = std::make_shared<rpl::variable<int>>(
			Ui::Sand::Winter());
		builder.addButton({
			.id = u"sandgram/winter"_q,
			.title = rpl::single(Ui::Sand::Word("Winter", "Зимний режим")),
			.icon = { &st::menuIconNightMode },
			.label = snow->value() | rpl::map([](int level) {
				return (level == 0)
					? Ui::Sand::Word("off", "выключен")
					: (level == 1)
					? Ui::Sand::Word("some snow", "немного снега")
					: (level == 2)
					? Ui::Sand::Word("snow", "снег")
					: Ui::Sand::Word("a lot of snow", "сильный снег");
			}),
			.onClick = [=] {
				*snow = (snow->current() + 1) % 4;
				Ui::Sand::SetWinter(snow->current());
			},
			.keywords = { u"sandgram"_q, u"winter"_q, u"snow"_q },
		});
	}
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
"""
