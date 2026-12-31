"""0.16: the cards of the profile, the cleaning and the picture without names."""
import os
import shutil


def apply(root, S, edit):
    here = os.path.dirname(os.path.abspath(__file__))
    for name in ('clean.h', 'clean.cpp'):
        shutil.copy(os.path.join(here, name), S('ui/effects/sand_' + name))
    edit(os.path.join(root, 'CMakeLists.txt'),
        ('    ui/effects/sand_marks.cpp\n', '    ui/effects/sand_clean.cpp\n    ui/effects/sand_clean.h\n    ui/effects/sand_marks.cpp\n'))
    edit(S('settings/sections/settings_main.cpp'),
        ('#include "ui/effects/sand_nav.h"\n', '#include "ui/effects/sand_nav.h"\n#include "ui/effects/sand_clean.h"\n#include "ui/effects/sand_picture.h"\n'),
        ('	SandSwitch(builder, u"sandgram/layout"_q', '''	builder.addButton({
		.id = u"sandgram/clean"_q,
		.title = rpl::single(Ui::Sand::Word("Cleaning", "Уборка")),
		.icon = { &st::menuIconClear },
		.label = rpl::single(Ui::Sand::Word("forgotten channels", "забытые каналы")),
		.onClick = [window = builder.controller()] {
			SandClean::Show(window);
		},
		.keywords = { u"sandgram"_q, u"clean"_q, u"уборка"_q, u"каналы"_q },
	});
	SandSwitch(builder, u"sandgram/no-names"_q, Ui::Sand::Word("Pictures without names", "Скрин без имён"), &st::menuIconPhoto, SandPicture::WithoutNames(), [](bool on) { SandPicture::SetWithoutNames(on); }, { u"sandgram"_q, u"picture"_q, u"скрин"_q });
	SandSwitch(builder, u"sandgram/layout"_q'''))
    cards(root, S, edit)
    rows(S, edit)


def cards(root, S, edit):
    # Ten pixels between the cards of the profile, the corners lie over the
    # rows, so the first and the last row are not higher than the others.
    lib = lambda name: os.path.join(root, 'lib_ui', 'ui', *name.split('/'))
    edit(lib('wrap/vertical_blocks.h'),
        ('		bool closingDivider = false;\n	};\n', '		bool closingDivider = false;\n		bool sandTight = false;\n	};\n'))
    edit(lib('wrap/vertical_blocks.cpp'),
        ('class Divider final : public RpWidget {\npublic:\n	Divider(QWidget *parent, int skip, bool text);\n', '''class SandCorners final : public QWidget {
public:
	SandCorners(QWidget *layout, QWidget *wrap)
	: QWidget(layout)
	, _wrap(wrap) {
		setAttribute(Qt::WA_TransparentForMouseEvents);
		setAttribute(Qt::WA_NoSystemBackground);
		setFocusPolicy(Qt::NoFocus);
		layout->installEventFilter(this);
		wrap->installEventFilter(this);
		hide();
	}

	void setSides(bool above, bool below) {
		if (_above != above || _below != below) {
			_above = above;
			_below = below;
			place();
			update();
		}
	}

protected:
	bool eventFilter(QObject *object, QEvent *e) override {
		const auto type = e->type();
		if (object == _wrap) {
			if (type == QEvent::Move
				|| type == QEvent::Resize
				|| type == QEvent::ShowToParent
				|| type == QEvent::HideToParent) {
				place();
			}
		} else if (type == QEvent::ChildAdded
			&& static_cast<QChildEvent*>(e)->child() != this) {
			QMetaObject::invokeMethod(this, [=] { raise(); }, Qt::QueuedConnection);
		}
		return QWidget::eventFilter(object, e);
	}
	void paintEvent(QPaintEvent *e) override {
		const auto radius = Radius();
		auto p = QPainter(this);
		p.setRenderHint(QPainter::Antialiasing);
		const auto side = [&](int top, int card) {
			auto path = QPainterPath();
			path.addRect(0, top, width(), radius);
			auto round = QPainterPath();
			round.addRoundedRect(
				QRectF(0, card, width(), 3 * radius),
				radius,
				radius);
			p.fillPath(path.subtracted(round), st::boxDividerBg->c);
		};
		if (_above) {
			side(0, -2 * radius);
		}
		if (_below) {
			side(height() - radius, height() - radius);
		}
	}

private:
	[[nodiscard]] static int Radius() {
		return style::ConvertScale(22);
	}
	void place() {
		if (!_wrap || !_wrap->height() || !_wrap->isVisibleTo(parentWidget())) {
			hide();
			return;
		}
		const auto radius = Radius();
		setGeometry(
			0,
			_wrap->y() - radius,
			parentWidget()->width(),
			_wrap->height() + 2 * radius);
		const auto left = QRect(0, 0, radius, height());
		const auto area = left.united(QRect(0, 0, width(), height()));
		setMask(QRegion(area).subtracted(
			QRect(radius, 0, width() - 2 * radius, height())));
		show();
		raise();
	}

	const QPointer<QWidget> _wrap;
	bool _above = false;
	bool _below = false;

};

class Divider final : public RpWidget {
public:
	Divider(QWidget *parent, int skip, bool text);

	void setTight(QWidget *layout, QWidget *wrap) {
		_corners = new SandCorners(layout, wrap);
		_corners->setSides(
			_above == Neighbor::Content,
			_below == Neighbor::Content);
		resizeToWidth(widthNoMargins());
	}
'''),
        ('	bool _resizing = false;\n\n};\n', '	bool _resizing = false;\n	QPointer<SandCorners> _corners;\n\n};\n'),
        ('	_above = above;\n	_below = below;\n	resizeToWidth(widthNoMargins());\n', '''	_above = above;
	_below = below;
	if (_corners) {
		_corners->setSides(
			_above == Neighbor::Content,
			_below == Neighbor::Content);
	}
	resizeToWidth(widthNoMargins());
'''),
        ('int Divider::topSkip() const {\n	return (_above == Neighbor::Content)', 'int Divider::topSkip() const {\n	return (!_corners && _above == Neighbor::Content)'),
        ('int Divider::bottomSkip() const {\n	return (_below == Neighbor::Content)', 'int Divider::bottomSkip() const {\n	return (!_corners && _below == Neighbor::Content)'),
        ('		return top + st::boxDividerHeight + bottomSkip();\n', '		return top\n			+ (_corners ? style::ConvertScale(10) : st::boxDividerHeight)\n			+ bottomSkip();\n'),
        ('	wrap->hide(anim::type::instant);\n	items.push_back({ .kind = kind, .divider = wrap });\n', '	if (args.sandTight && !text) {\n		wrap->entity()->setTight(layout, wrap);\n	}\n	wrap->hide(anim::type::instant);\n	items.push_back({ .kind = kind, .divider = wrap });\n'),
        ('#include <QtGui/QPainter>\n', '#include <QtGui/QPainter>\n#include <QtGui/QPainterPath>\n'))
    edit(S('info/info_content_widget.cpp'),
        ('		Ui::Sand::Cards(_innerWrap->entity());\n', '''		Ui::Sand::Cards(
			_innerWrap->entity(),
			(_controller->section().type() == Section::Type::Profile) ? 22 : 14);
'''))
    edit(S('info/profile/info_profile_inner_widget.cpp'),
        ('		.skip = skip,\n		.duration = st::infoSlideDuration,\n', '		.skip = skip,\n		.duration = st::infoSlideDuration,\n		.sandTight = true,\n'))


ROW = r'''
namespace {

// The name of a row is on the left, its value is on the right of it.
class SandRow final : public Ui::RpWidget {
public:
	SandRow(QWidget *parent) : RpWidget(parent) {
	}

	void setup(not_null<Ui::FlatLabel*> label, not_null<Ui::FlatLabel*> text) {
		const auto px = [](int value) { return style::ConvertScale(value); };
		label->setProperty("sandLabel", true);
		rpl::combine(
			widthValue(),
			label->heightValue(),
			text->heightValue()
		) | rpl::on_next([=](int width, int one, int two) {
			if (width <= 0) {
				return;
			}
			const auto left = px(104);
			label->resizeToWidth(left - px(16) - px(8));
			if (_width != width) {
				_width = width;
				text->resizeToWidth(std::max(width - left - px(16), px(40)));
			}
			const auto high = std::max({
				px(45),
				label->height() + px(26),
				text->height() + px(26) });
			// The height goes first, the buttons are centered by it.
			resize(width, high);
			label->moveToLeft(px(16), px(13), width);
			text->moveToLeft(left, px(13), width);
		}, lifetime());
	}

protected:
	void paintEvent(QPaintEvent *e) override {
		// A thin line above every row but the first one.
		auto top = y();
		for (auto w = parentWidget(); w; w = w->parentWidget()) {
			if (w->property("sandRows").toBool()) {
				break;
			}
			top += w->y();
		}
		if (top > style::ConvertScale(6)) {
			const auto side = style::ConvertScale(16);
			auto color = Ui::Sand::Fg();
			color.setAlphaF(0.08);
			QPainter(this).fillRect(
				side,
				0,
				width() - 2 * side,
				std::max(style::ConvertScale(1), 1),
				color);
		}
	}

private:
	int _width = 0;

};

} // namespace

not_null<Ui::RpWidget*> AddSandRow(
		not_null<Ui::VerticalLayout*> layout,
		Fn<object_ptr<Ui::FlatLabel>(not_null<QWidget*>)> label,
		Fn<object_ptr<Ui::FlatLabel>(not_null<QWidget*>)> text) {
	const auto row = layout->add(object_ptr<SandRow>(layout));
	const auto name = label(row).release();
	const auto value = text(row).release();
	name->show();
	value->show();
	row->setup(name, value);
	return row;
}

TextWithLabel CreateSandRow(
		QWidget *parent,
		rpl::producer<TextWithEntities> &&label,
		rpl::producer<TextWithEntities> &&text,
		bool oneLine,
		const style::PopupMenu &stMenu) {
	auto result = object_ptr<Ui::SlideWrap<Ui::VerticalLayout>>(
		parent,
		object_ptr<Ui::VerticalLayout>(parent));
	result->setDuration(st::infoSlideDuration);
	const auto slide = result.data();
	auto shown = std::move(
		text
	) | rpl::before_next([=](const TextWithEntities &value) {
		if (value.text.isEmpty()) {
			slide->hide(anim::type::normal);
		}
	}) | rpl::filter([](const TextWithEntities &value) {
		return !value.text.isEmpty();
	}) | rpl::after_next([=](const TextWithEntities &value) {
		slide->show(anim::type::normal);
	});
	auto subtext = (Ui::FlatLabel*)nullptr;
	auto labeled = (Ui::FlatLabel*)nullptr;
	AddSandRow(result->entity(), [&](not_null<QWidget*> row) {
		auto made = object_ptr<Ui::FlatLabel>(
			row,
			std::move(label),
			st::sandRowLabel);
		subtext = made.data();
		return made;
	}, [&](not_null<QWidget*> row) {
		auto made = object_ptr<Ui::FlatLabel>(
			row,
			std::move(shown),
			oneLine ? st::sandRowOne : st::sandRowText,
			stMenu);
		labeled = made.data();
		return made;
	});
	labeled->setSelectable(true);
	result->finishAnimating();
	return { std::move(result), labeled, subtext };
}
'''

STYLE = '''
sandRowPalette: TextPalette(defaultTextPalette) {
	linkFg: windowFg;
}
sandRowText: FlatLabel(defaultFlatLabel) {
	palette: sandRowPalette;
	style: TextStyle(defaultTextStyle) {
		font: font(14px semibold);
		lineHeight: 19px;
	}
}
sandRowOne: FlatLabel(sandRowText) {
	maxHeight: 20px;
}
sandRowLabel: FlatLabel(defaultFlatLabel) {
	textFg: windowSubTextFg;
	style: TextStyle(defaultTextStyle) {
		font: font(14px);
		lineHeight: 19px;
	}
}
sandRowCopy: IconButton(defaultIconButton) {
	width: 34px;
	height: 34px;
	icon: icon {{ "menu/copy", windowSubTextFg }};
	iconOver: icon {{ "menu/copy", windowFg }};
	rippleAreaPosition: point(0px, 0px);
	rippleAreaSize: 34px;
	ripple: defaultRippleAnimation;
}
'''


def rows(S, edit):
    style = S('info/profile/info_profile_actions.style')
    edit(style,
        ('infoProfileLabeledButtonQrRightSkip: 0px;\n', 'infoProfileLabeledButtonQrRightSkip: 7px;\n' + STYLE))
    edit(S('info/profile/info_profile_text.h'),
        ('} // namespace Profile\n', '''// The same on one line, as a row of a card.
TextWithLabel CreateSandRow(
	QWidget *parent,
	rpl::producer<TextWithEntities> &&label,
	rpl::producer<TextWithEntities> &&text,
	bool oneLine,
	const style::PopupMenu &stMenu = st::defaultPopupMenu);

not_null<Ui::RpWidget*> AddSandRow(
	not_null<Ui::VerticalLayout*> layout,
	Fn<object_ptr<Ui::FlatLabel>(not_null<QWidget*>)> label,
	Fn<object_ptr<Ui::FlatLabel>(not_null<QWidget*>)> text);

} // namespace Profile
'''),
        ('class VerticalLayout;\n', 'class RpWidget;\nclass VerticalLayout;\n'))
    edit(S('info/profile/info_profile_text.cpp'),
        ('#include "info/profile/info_profile_text.h"\n', '#include "info/profile/info_profile_text.h"\n\n#include "ui/effects/sand.h"\n#include "ui/painter.h"\n#include "ui/rp_widget.h"\n#include "styles/style_info_profile_actions.h"\n'),
        ('} // namespace Profile\n', ROW.lstrip('\n') + '\n} // namespace Profile\n'))

    path = S('info/profile/info_profile_actions.cpp')
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read().replace('\r\n', '\n')

    def once(old, new, count=1):
        nonlocal text
        if text.count(old) != count:
            raise SystemExit(f'rows: {text.count(old)} of {old[:70]!r}')
        text = text.replace(old, new)

    def word(en, ru):
        return f'rpl::single(Ui::Sand::Word("{en}", "{ru}"))'

    start = text.index('BlockPart DetailsFiller::makeInfo() {')
    finish = text.index('BlockPart DetailsFiller::makePersonalChannel(', start)
    before, info, after = text[:start], text[start:finish], text[finish:]

    text = info
    once('	const auto result = raw->entity();\n', '	const auto result = raw->entity();\n	result->setProperty("sandRows", true);\n')
    once('''		auto line = CreateTextWithLabel(
			result,
			v::text::take_marked(std::move(label)),
			std::move(text),
			st::infoLabel,
			textSt,
			padding,
			stMenu);
''', '''		auto line = CreateSandRow(
			result,
			v::text::take_marked(std::move(label)),
			std::move(text),
			(&textSt == &st::infoLabeledOneLine),
			stMenu);
''')
    once('''			int rightSkip) {
		const auto parent = label->parentWidget();
''', '''			int rightSkip) {
		if (label->property("sandLabel").toBool()) {
			return;
		}
		const auto parent = label->parentWidget();
''')
    once('	const auto peerIdRaw = QString::number(_peer->id.value);\n', '''	const auto peerIdRaw = QString::number(_peer->id.value);
	const auto sandCopy = [=](
			not_null<Ui::FlatLabel*> label,
			Fn<QString()> value) {
		const auto button = Ui::CreateChild<Ui::IconButton>(
			label->parentWidget(),
			st::sandRowCopy);
		button->setAccessibleName(tr::lng_context_copy_text(tr::now));
		button->show();
		button->setClickedCallback([=] {
			TextUtilities::SetClipboardText({ value() });
			if (const auto strong = weak.get()) {
				strong->showToast(Ui::Sand::Word("Copied", "Скопировано"));
			}
		});
		fitLabelToButton(
			button,
			label,
			st::infoProfileLabeledButtonQrRightSkip);
		return button;
	};
''')
    # About, name, phone, ID.
    a = text.index('		const auto phoneLine = addInfoOneLine(')
    b = text.index('		auto label = user->isBot()\n', a)
    phone = text[a:b].replace('tr::lng_info_mobile_label()', word('Phone', 'Телефон'))
    text = text[:a] + text[b:]
    a = text.index('		const auto qrButton = Ui::CreateChild<Ui::IconButton>(')
    b = text.index('		const auto rightSkip = st::infoProfileLabeledButtonQrRightSkip;\n', a)
    more = f'''		const auto moreLine = addInfoLine(
			{word("Also", "Ещё")},
			SandMoreUsernames(_peer));
		moreLine.text->overrideLinkClickHandler(callback);
		moreLine.text->setContextMenuHook(lnkHook);

'''
    text = text[:a] + more + phone + '''		const auto qrButton = sandCopy(usernameLine.text, [=] {
			return '@' + user->username();
		});
''' + text[b:]
    once('			UsernamesSubtext(_peer, tr::lng_info_username_label()),\n', '			' + word('Username', 'Имя') + ',\n')
    once('		usernameLine.text->setContextMenuHook(lnkHook);\n', '''		const auto withQr = [=, show = controller->uiShow()](
				Ui::FlatLabel::ContextMenuRequest request) {
			lnkHook(request);
			request.menu->addAction(
				tr::lng_group_invite_context_qr(tr::now),
				[=] { Ui::DefaultShowFillPeerQrBoxCallback(show, user); });
		};
		usernameLine.text->setContextMenuHook(withQr);
''')
    once('''		fitLabelToButton(qrButton, usernameLine.text, rightSkip);
		fitLabelToButton(qrButton, usernameLine.subtext, rightSkip);
		qrButton->setClickedCallback(showQr);
''', '')
    # The link of a channel or a group.
    once('				: UsernamesSubtext(_peer, tr::lng_info_link_label())),\n', '				: ' + word('Link', 'Ссылка') + ' | rpl::map(tr::marked)),\n')
    a = text.index('			const auto qr = Ui::CreateChild<Ui::IconButton>(')
    b = text.index('			UsernamesValue(_peer) | rpl::on_next([=](const auto &u) {\n				qr->setVisible', a)
    text = text[:a] + '''			const auto qr = sandCopy(linkLine.text, [=, peer = _peer] {
				return peer->session().createInternalLinkFull(
					peer->username()) + addToLink;
			});
''' + text[b:]
    a = text.index('			const auto rightSkip = st::infoProfileLabeledButtonQrRightSkip;\n			fitLabelToButton(qr, linkLine.text, rightSkip);\n')
    b = text.index('				return false;\n			});\n', a) + len('				return false;\n			});\n')
    text = text[:a] + '''			const auto peer = _peer;
			linkLine.text->setContextMenuHook([=, show = controller->uiShow()](
					Ui::FlatLabel::ContextMenuRequest request) {
				lnkHook(request);
				request.menu->addAction(
					tr::lng_group_invite_context_qr(tr::now),
					[=] { Ui::DefaultShowFillPeerQrBoxCallback(show, peer); });
			});
''' + text[b:]
    once('''		addInfoOneLine(
			rpl::single(Ui::Sand::Word("ID", "ID, нажми и скопируется")),
			rpl::single(tr::link(id, u"internal:~peer_id~:copy:"_q + id)),
			QString());
''', '''		const auto idLine = addInfoOneLine(
			rpl::single(u"ID"_q),
			rpl::single(tr::link(id, u"internal:~peer_id~:copy:"_q + id)),
			QString());
		sandCopy(idLine.text, [=] { return id; });
''')
    info = text

    text = before
    once('[[nodiscard]] rpl::producer<TextWithEntities> TopicSubtext(\n', '''// The other names of the same person or channel.
[[nodiscard]] rpl::producer<TextWithEntities> SandMoreUsernames(
		not_null<PeerData*> peer) {
	return UsernamesValue(
		peer
	) | rpl::map([](std::vector<TextWithEntities> usernames) {
		auto result = TextWithEntities();
		for (auto i = 1; i < int(usernames.size()); ++i) {
			auto &username = usernames[i];
			if (i > 1) {
				result.append(u", "_q);
			}
			const auto data = username.entities.empty()
				? QString()
				: username.entities.front().data();
			result.append(tr::link('@' + base::take(username.text), data));
		}
		return result;
	});
}

[[nodiscard]] rpl::producer<TextWithEntities> TopicSubtext(
''')
    once('''	auto notesLine = CreateTextWithLabel(
		notesContainer,
		tr::lng_info_notes_label(TextWithEntities::Simple),
		rpl::duplicate(notesText),
		st::infoLabel,
		st::infoLabeled,
		st::infoProfileLabeledPadding);
''', '''	auto notesLine = CreateSandRow(
		notesContainer,
		tr::lng_info_notes_label(TextWithEntities::Simple),
		rpl::duplicate(notesText),
		false);
''')
    once('		tr::lng_info_notes_private(tr::now),\n', '		QString(),\n')
    # The birthday is a row too.
    a = text.index('[[nodiscard]] object_ptr<Ui::SlideWrap<>> CreateBirthday(')
    head, day = text[:a], text[a:]
    text = day
    once('			st::infoHoursOuter),\n		st::infoProfileLabeledPadding - st::infoHoursOuterMargin);\n', '			st::infoHoursOuter));\n')
    once('		object_ptr<Ui::VerticalLayout>(button),\n		st::infoHoursOuterMargin);\n', '		object_ptr<Ui::VerticalLayout>(button));\n')
    once('		giftIcon->moveToRight(\n			0,\n', '		giftIcon->moveToRight(\n			style::ConvertScale(12),\n')
    a = text.index('	layout->add(object_ptr<Ui::FlatLabel>(\n		layout,\n		std::move(nonEmptyText),')
    b = text.index('	result->finishAnimating();\n\n	Ui::ResizeFitChild(button, outer);\n', a)
    text = text[:a] + '''	AddSandRow(layout, [&](not_null<QWidget*> row) {
		return object_ptr<Ui::FlatLabel>(
			row,
			std::move(label),
			st::sandRowLabel);
	}, [&](not_null<QWidget*> row) {
		return object_ptr<Ui::FlatLabel>(
			row,
			std::move(nonEmptyText),
			st::sandRowText,
			st::defaultPopupMenu,
			Ui::Text::MarkedContext{
				.customEmojiFactory = user->owner().customEmojiManager().factory(
					Data::CustomEmojiManager::SizeTag::Normal),
			});
	});
''' + text[b:]
    before = head + text
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(before + info + after)
