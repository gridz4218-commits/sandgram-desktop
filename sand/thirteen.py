"""0.11: the New Year."""
import os
import shutil


def apply(root, S, edit):
    here = os.path.dirname(os.path.abspath(__file__))
    for name in ('newyear.h', 'newyear.cpp', 'holiday.h', 'holiday.cpp', 'pins.h', 'pins.cpp', 'soft.h'):
        shutil.copy(os.path.join(here, name), S('ui/effects/sand_' + name))
    edit(os.path.join(root, 'CMakeLists.txt'),
        ('    ui/effects/sand_picture.cpp\n', '    ui/effects/sand_holiday.cpp\n    ui/effects/sand_holiday.h\n    ui/effects/sand_newyear.cpp\n    ui/effects/sand_newyear.h\n    ui/effects/sand_pins.cpp\n    ui/effects/sand_pins.h\n    ui/effects/sand_soft.h\n    ui/effects/sand_picture.cpp\n'))
    # No marks of the selection on the picture of messages.
    edit(S('history/view/history_view_message.cpp'),
        ('	const auto selectionModeResult = delegate()->elementInSelectionMode(this);\n', '	const auto selectionModeResult = SandPicture::Shooting()\n		? SelectionModeResult()\n		: delegate()->elementInSelectionMode(this);\n'))
    # Midnight comes to every window by itself.
    edit(S('mainwidget.cpp'),
        ('#include "mainwidget.h"\n', '#include "mainwidget.h"\n\n#include "ui/effects/sand_newyear.h"\n'),
        ('		setupConnectingWidget();\n', '		setupConnectingWidget();\n		SandNewYear::Watch(controller->widget()->bodyWidget());\n'))
    edit(S('settings/sections/settings_main.cpp'),
        ('	const auto light = builder.addButton({\n', """	if (SandNewYear::Season()) {
		builder.addButton({
			.id = u"sandgram/fireworks"_q,
			.title = rpl::single(Ui::Sand::Word(
				"Show the fireworks",
				"Показать салют")),
			.icon = { &st::menuIconPremium },
			.onClick = [window = builder.controller()] {
				const auto body = window->widget()->bodyWidget();
				window->hideLayer();
				SandNewYear::Show(body, true);
			},
			.keywords = { u"sandgram"_q, u"new year"_q, u"fireworks"_q },
		});
	}
	const auto light = builder.addButton({
"""),
        ('#include "ui/effects/sand.h"\n', '#include "ui/effects/sand.h"\n#include "ui/effects/sand_newyear.h"\n'))
    # Keep the garland on the chat list. The clock sits above the mod button.
    edit(S('dialogs/dialogs_widget.cpp'),
        ('#include "ui/effects/sand_player.h"\n', '#include "ui/effects/sand_player.h"\n#include "ui/effects/sand_newyear.h"\n'),
        ('		Ui::Sand::RoundPanel(this);\n', '		Ui::Sand::RoundPanel(this);\n		SandNewYear::Garland(this);\n'))
    edit(S('window/window_filters_menu.cpp'),
        ('#include "window/window_filters_menu.h"', '''#include "window/window_filters_menu.h"
#include "ui/effects/sand_holiday.h"
#include "ui/effects/sand_newyear.h"
#include <QtCore/QDate>'''),
        ('	_parent->heightValue(\n', '''	const auto clockOwner = _outer.lifetime().make_state<
		base::unique_qptr<Ui::RpWidget>
	>(SandHoliday::CreateCountdown(&_outer, _session, [=] {
		_scroll.resize(_scroll.width(), std::max(0, _menu.y() - _scroll.y()));
	}));
	_parent->heightValue(
'''),
        ('''		_scroll.setGeometry(
			{ left, top, circle, std::max(menuTop - top, 0) });''',
         '''		auto limit = menuTop;
		if (const auto clock = clockOwner->get()) {
			const auto h = clock->height();
			const auto visible = menuTop - top >= h + st::windowFiltersButtonIconsOnly.minHeight
				&& SandNewYear::Season() && QDate::currentDate().month() == 12;
			if (visible) {
				limit -= h;
				clock->setGeometry(left, limit, circle, h);
			}
			clock->setVisible(visible);
		}
		_scroll.setGeometry(
			{ left, top, circle, std::max(limit - top, 0) });'''))
    # Snow lies on the messages.
    edit(S('history/view/history_view_message.cpp'),
        ('#include "ui/effects/sand_picture.h"\n', '#include "ui/effects/sand_picture.h"\n#include "ui/effects/sand_newyear.h"\n'),
        ('void Message::paintFromName(', """void Message::sandDrift(QPainter &p, QRect bubble) const {
	if (!SandNewYear::On(SandNewYear::Thing::Drifts)
		|| isAttachedToPrevious()
		|| SandPicture::Shooting()) {
		return;
	}
	SandNewYear::PaintDrift(
		p,
		bubble,
		quint64(data()->id.bare),
		Element::Hovered() == this);
}

void Message::paintFromName("""))
    edit(S('history/view/history_view_message.h'),
        ('	void paintFromName(', '	void sandDrift(QPainter &p, QRect bubble) const;\n	void paintFromName('))
    # Hats, only on this screen.
    edit(S('history/view/history_view_top_bar_widget.cpp'),
        ('	const auto &font = st::sandTopBarNameStyle.font;\n', """	if (photoPeer
		&& !photoPeer->isSelf()
		&& SandNewYear::On(SandNewYear::Thing::Hat)) {
		SandNewYear::PaintHat(p, photo);
	}
	const auto &font = st::sandTopBarNameStyle.font;
"""),
        ('#include "ui/effects/sand.h"\n', '#include "ui/effects/sand.h"\n#include "ui/effects/sand_newyear.h"\n'))
    edit(S('history/view/history_view_message.cpp'),
        ('	if (roll) {\n		p.restore();\n', '	if (bubble) {\n		sandDrift(p, g);\n	}\n	if (roll) {\n		p.restore();\n'))
    edit(S('info/profile/info_profile_top_bar.cpp'),
        ('#include "ui/effects/sand.h"\n', '#include "ui/effects/sand.h"\n#include "ui/effects/sand_newyear.h"\n'),
        ('		paintUserpic(p, geometry);\n		paintStoryOutline(p, geometry);\n', """		paintUserpic(p, geometry);
		paintStoryOutline(p, geometry);
		if (!_topicIconView
			&& !_savedMessages
			&& SandNewYear::On(SandNewYear::Thing::Hat)) {
			SandNewYear::PaintHat(p, geometry, 0.);
		}
"""))
    pins(S, edit)
    music(S, edit)


def pins(S, edit):
    # The bars stay hidden and only give their contents to the capsules.
    edit(S('history/view/history_view_translate_bar.h'),
        ('	[[nodiscard]] rpl::lifetime &lifetime() {', """	// Nothing is shown here, the phrase goes to the capsule.
	void setSand(Fn<void(QString, bool)> changed);
	void sandPress();
	void sandMenu(QPoint global);
	void sandHide();

	[[nodiscard]] rpl::lifetime &lifetime() {"""),
        ('	bool _shouldBeShown = false;\n', '	Fn<void(QString, bool)> _sandChanged;\n	Fn<void()> _sandMenu;\n	std::optional<QPoint> _sandMenuAt;\n	QString _sandPhrase;\n	bool _shouldBeShown = false;\n'))
    edit(S('history/view/history_view_translate_bar.cpp'),
        ('	settings->setClickedCallback([=] { showMenu(createMenu(settings)); });\n', '	settings->setClickedCallback([=] { showMenu(createMenu(settings)); });\n	_sandMenu = [=] { showMenu(createMenu(settings)); };\n'),
        ('		_shouldBeShown = !phrase.isEmpty();\n', """		_shouldBeShown = !phrase.isEmpty();
		_sandPhrase = phrase;
		if (_sandChanged) {
			_sandChanged(phrase, bool(history->translatedTo()));
		}
"""),
        ('	_menu->popup(_wrap.mapToGlobal(\n		QPoint(_wrap.width(), 0) + st::historyTranslateMenuPosition));\n', '	_menu->popup(_sandMenuAt\n		? *_sandMenuAt\n		: _wrap.mapToGlobal(\n			QPoint(_wrap.width(), 0) + st::historyTranslateMenuPosition));\n'),
        ('void TranslateBar::show() {\n', """void TranslateBar::setSand(Fn<void(QString, bool)> changed) {
	hide();
	_sandChanged = std::move(changed);
	_sandChanged(_sandPhrase, bool(_history->translatedTo()));
}

void TranslateBar::sandPress() {
	static_cast<Ui::AbstractButton*>(_wrap.entity())->clicked(
		Qt::KeyboardModifiers(),
		Qt::LeftButton);
}

void TranslateBar::sandMenu(QPoint global) {
	_sandMenuAt = global;
	_sandMenu();
}

void TranslateBar::sandHide() {
	showHiddenToast(_history->peer);
	_history->peer->saveTranslationDisabled(true);
}

void TranslateBar::show() {
"""))
    edit(S('history/view/controls/history_view_top_controls.h'),
        ('	void setAnimatingMode(bool enabled);\n', '	void setAnimatingMode(bool enabled);\n	void setSandUnder(Fn<void(QPainter&, QRect)> under);\n	void sandScrolled();\n'),
        ('	void setupRootView();\n', '	void setupSandRow(SandPins::Row *row, int *height);\n	void sandList();\n	void sandJump(FullMsgId id);\n	void sandMenu();\n	void setupRootView();\n'),
        ('	std::unique_ptr<Ui::GroupCallBar> _groupCallBar;\n', '	const std::unique_ptr<SandPins::Row> _sandRoot;\n	const std::unique_ptr<SandPins::Row> _sandPins;\n	int _sandRootHeight = 0;\n	int _sandPinsHeight = 0;\n	bool _sandMany = false;\n	Fn<void()> _sandOpenAll;\n	base::unique_qptr<Ui::PopupMenu> _sandMenu;\n	std::unique_ptr<Ui::GroupCallBar> _groupCallBar;\n'),
        ('namespace HistoryView {\n', 'namespace Ui {\nclass PopupMenu;\n} // namespace Ui\n\nnamespace SandPins {\nclass Row;\n} // namespace SandPins\n\nnamespace HistoryView {\n'))
    edit(S('history/view/controls/history_view_top_controls.cpp'),
        ('#include "ui/chat/pinned_bar.h"\n', '#include "ui/chat/pinned_bar.h"\n#include "ui/effects/sand.h"\n#include "ui/effects/sand_pins.h"\n'),
        ('#include "styles/style_chat_helpers.h"\n', '#include "styles/style_chat_helpers.h"\n#include "styles/style_menu_icons.h"\n'),
        (', _topBars(std::make_unique<Ui::RpWidget>(_wrap.get())) {\n', """, _topBars(std::make_unique<Ui::RpWidget>(_wrap.get()))
, _sandRoot(std::make_unique<SandPins::Row>(_topBars.get()))
, _sandPins(std::make_unique<SandPins::Row>(_topBars.get())) {
	setupSandRow(_sandRoot.get(), &_sandRootHeight);
	setupSandRow(_sandPins.get(), &_sandPinsHeight);
	_sandRoot->setPressed([=] {
		if (_showAtStart) {
			_showAtStart();
		}
	});
	_sandPins->setPressed([=] { sandList(); });
	_sandPins->setMenu([=] { sandMenu(); });
	_sandPins->setTranslatePressed([=] { _translateBar->sandPress(); });
	_sandPins->setTranslateMenu([=] {
		_translateBar->sandMenu(QCursor::pos());
	});
	_sandPins->setTranslateHide([=] { _translateBar->sandHide(); });
"""),
        ('void TopControls::move(int x, int y) {\n', """void TopControls::setupSandRow(SandPins::Row *row, int *height) {
	row->show();
	row->heightValue() | rpl::on_next([=](int now) {
		if (now == *height) {
			return;
		}
		const auto was = this->height();
		*height = now;
		updateLayout();
		applyHeightChangeWithTopMoved(was, this->height());
	}, row->lifetime());
}

void TopControls::setSandUnder(Fn<void(QPainter&, QRect)> under) {
	_sandRoot->setUnder(_parent, under);
	_sandPins->setUnder(_parent, under);
}

void TopControls::sandScrolled() {
	if (_sandRootHeight) {
		_sandRoot->update();
	}
	if (_sandPinsHeight) {
		_sandPins->update();
	}
}

void TopControls::sandJump(FullMsgId id) {
	const auto jump = crl::guard(_wrap.get(), [=] {
		const auto item = _history->owner().message(id);
		if (!item || !_pinnedTracker) {
			return;
		}
		if (_showAtPosition) {
			_showAtPosition(item->position());
		}
		const auto group = _history->owner().groups().find(item);
		_pinnedClickedId = group ? group->items.front()->fullId() : id;
		_minPinnedId = std::nullopt;
		updatePinnedViewer();
	});
	if (_history->owner().message(id)) {
		jump();
	} else {
		_history->session().api().requestMessageData(
			_history->owner().peer(id.peer),
			id.msg,
			jump);
	}
}

void TopControls::sandList() {
	if (!_pinnedTracker) {
		return;
	}
	const auto id = _pinnedTracker->currentMessageId().message;
	if (!_sandMany) {
		if (id) {
			sandJump(id);
		}
		return;
	}
	const auto fullHistory = !_repliesRootId && !_topic && !_sublist;
	const auto migrated = migratedPeer();
	SandPins::ShowList(
		_parent,
		_sandPins->capsule().translated(
			_sandPins->mapTo(_parent.get(), QPoint())),
		&_history->session(),
		SparseIdsMergedSlice::Key(
			_history->peer->id,
			activeThread()->topicRootId(),
			fullHistory ? PeerId(0) : _monoforumPeerId,
			migrated ? migrated->id : PeerId(0),
			ServerMaxMsgId - 1),
		id,
		crl::guard(_wrap.get(), [=](FullMsgId id) { sandJump(id); }),
		crl::guard(_wrap.get(), [=] {
			if (_sandOpenAll) {
				_sandOpenAll();
			}
		}));
}

void TopControls::sandMenu() {
	if (!_pinnedBar || !_pinnedTracker) {
		return;
	}
	_sandMenu = base::make_unique_q<Ui::PopupMenu>(
		_wrap.get(),
		st::popupMenuWithIcons);
	_sandMenu->addAction(
		tr::lng_settings_events_pinned(tr::now),
		[=] {
			if (_sandOpenAll) {
				_sandOpenAll();
			}
		},
		&st::menuIconPin);
	_sandMenu->addAction(
		(_history->peer->canPinMessages()
			? tr::lng_pinned_unpin(tr::now)
			: Ui::Sand::Word("Hide", "Скрыть")),
		[=] {
			if (_pinnedBar) {
				hidePinnedMessage();
			}
		},
		(_history->peer->canPinMessages()
			? &st::menuIconUnpin
			: &st::menuIconCancel));
	_sandMenu->popup(QCursor::pos());
}

void TopControls::move(int x, int y) {
"""),
        ('	_repliesRootView->setContent(rpl::combine(\n', '	_repliesRootView->hide();\n	_repliesRootView->setContent(rpl::combine(\n'),
        ('		return show ? std::move(content) : Ui::MessageBarContent();\n', '		_sandRoot->setContent(show ? content : Ui::MessageBarContent());\n		return show ? std::move(content) : Ui::MessageBarContent();\n'),
        ('void TopControls::resetRepliesRootView() {\n', 'void TopControls::resetRepliesRootView() {\n	_sandRoot->setContent({});\n'),
        ('			const auto next = shown ? st::historyReplyHeight : 0;\n', '			const auto next = 0;\n'),
        ('	_translateBarHeight = 0;\n	_translateBar->heightValue(\n', """	_translateBar->setSand([=](QString phrase, bool translated) {
		_sandPins->setTranslate(phrase, translated);
	});
	_translateBarHeight = 0;
	_translateBar->heightValue(
"""),
        ('		if (_pinnedBar) {\n			_pinnedBar->setContent(rpl::single(Ui::MessageBarContent()));\n', '		if (_pinnedBar) {\n			_sandPins->setButton(nullptr);\n			_sandPins->setContent({});\n			_pinnedBar->setContent(rpl::single(Ui::MessageBarContent()));\n'),
        ('	auto pinnedRefreshed = Info::Profile::SharedMediaCountValue(\n', '	_pinnedBar->hide();\n	auto pinnedRefreshed = Info::Profile::SharedMediaCountValue(\n'),
        ('		return (fullHistory || show || content.count > 1)\n', """		const auto visible = (fullHistory || show || content.count > 1);
		_sandPins->setContent(visible ? content : Ui::MessageBarContent());
		return visible
"""),
        ('	if (customButton) {\n		_pinnedBarHasCustomButton = true;\n', """	_sandMany = many;
	_sandOpenAll = openSection;
	if (customButton) {
		_pinnedBarHasCustomButton = true;
		auto sand = CreatePinnedBarCustomButton(_sandPins.get(), item, context);
		_sandPins->setButton(
			base::unique_qptr<Ui::RpWidget>(sand.release()));
"""),
        ('	_pinnedBarHasCustomButton = false;\n	const auto close = !many;\n', '	_pinnedBarHasCustomButton = false;\n	_sandPins->setButton(nullptr);\n	const auto close = !many;\n'),
        ('void TopControls::resetPinnedState() {\n', 'void TopControls::resetPinnedState() {\n	_sandPins->setButton(nullptr);\n	_sandPins->setContent({});\n'),
        ('	_topBars->move(0, 0);\n', """	_topBars->move(0, 0);
	const auto row = [&](SandPins::Row *row, int height) {
		row->move(0, top);
		row->resizeToWidth(_width);
		top += height;
	};
	row(_sandPins.get(), _sandPinsHeight);
	row(_sandRoot.get(), _sandRootHeight);
"""))
    edit(S('history/view/history_view_chat_section.cpp'),
        ('	_topBar->setSandUnder([=](QPainter &p, QRect clip) {\n', '	const auto sandUnder = [=](QPainter &p, QRect clip) {\n'),
        ('			Ui::Sand::PaintUnder(p, _inner, part, part.topLeft() + shift);\n		}\n	});\n', '			Ui::Sand::PaintUnder(p, _inner, part, part.topLeft() + shift);\n		}\n	};\n	_topBar->setSandUnder(sandUnder);\n	_topControls->setSandUnder(sandUnder);\n'),
        ('	_scroll->scrolls() | rpl::on_next([=] {\n		_topBar->update();\n', '	_scroll->scrolls() | rpl::on_next([=] {\n		_topBar->update();\n		_topControls->sandScrolled();\n'))


def music(S, edit):
    # The section of music: a note in the left capsule, the list is over the chats.
    edit(S('dialogs/dialogs_widget.cpp'),
        ('		_sandPlayer = SandPlayer::CreateBar(this, controller, [=] {\n			crl::on_main(this, [=] { updateControlsGeometry(); });\n		});\n', """		_sandPlayer = SandPlayer::CreateBar(this, controller, [=] {
			crl::on_main(this, [=] { updateControlsGeometry(); });
		});
		SandPlayer::SetupSection(this, controller);
"""),
        ('	putBottomButton(_sandPlayer);\n', '	putBottomButton(_sandPlayer);\n	if (_sandPlayer) {\n		SandPlayer::PlaceSection(this, bottomSkip);\n	}\n'))
    edit(S('window/window_filters_menu.h'),
        ('	[[nodiscard]] int sandCircleTop() const;\n', '	[[nodiscard]] int sandCircleTop() const;\n	void setupSandMusic();\n	void sandMoveCircle(int from);\n'),
        ('	int _sandCircleFrom = -1;\n', '	int _sandCircleFrom = -1;\n	Ui::AbstractButton *_sandMusic = nullptr;\n	Ui::Animations::Simple _sandMusicActive;\n	bool _sandMusicShown = false;\n'))
    edit(S('window/window_filters_menu.cpp'),
        ('#include "ui/effects/sand.h"\n', '#include "ui/effects/sand.h"\n#include "ui/effects/sand_player.h"\n'),
        ('int FiltersMenu::sandCircleTop() const {\n	const auto i = _filters.find(_activeFilterId);\n	if (i == end(_filters)) {\n		return -1;\n	}\n	const auto top = i->second->y();\n', """void FiltersMenu::sandMoveCircle(int from) {
	if (from < 0) {
		return;
	}
	_sandCircleFrom = from;
	_sandCircle.stop();
	_sandCircle.start(
		[=] { _container->update(); },
		0.,
		1.,
		260,
		anim::easeOutQuint);
}

void FiltersMenu::setupSandMusic() {
	_sandMusic = _container->add(object_ptr<Ui::AbstractButton>(_container));
	const auto height = st::windowFiltersButtonIconsOnly.minHeight;
	const auto raw = _sandMusic;
	raw->resize(st::sandRailCircle, height);
	raw->setAccessibleName(Ui::Sand::Word("Music", "Музыка"));
	raw->setClickedCallback([=] {
		SandPlayer::SetSection(_session, !_sandMusicShown);
	});
	raw->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(raw);
		const auto size = style::ConvertScale(24);
		const auto active = _sandMusicActive.value(_sandMusicShown ? 1. : 0.);
		const auto quiet = raw->isOver() ? Ui::Sand::Fg() : Ui::Sand::Sub();
		SandPlayer::PaintNote(
			p,
			QRect(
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

	SandPlayer::SectionValue(
		_session
	) | rpl::on_next([=](bool shown) {
		if (_sandMusicShown == shown) {
			return;
		}
		const auto from = sandCircleTop();
		_sandMusicShown = shown;
		const auto i = _filters.find(_activeFilterId);
		if (i != end(_filters)) {
			i->second->setActive(!shown);
		}
		_sandMusicActive.start(
			[=] { raw->update(); },
			shown ? 0. : 1.,
			shown ? 1. : 0.,
			200);
		sandMoveCircle(from);
	}, raw->lifetime());
}

int FiltersMenu::sandCircleTop() const {
	const auto i = _filters.find(_activeFilterId);
	if (!_sandMusicShown && (i == end(_filters))) {
		return -1;
	}
	const auto top = _sandMusicShown
		? _sandMusic->y()
		: (_list->y() + i->second->y());
"""),
        ('			if (sandFrom >= 0) {\n				_sandCircleFrom = sandFrom;\n				_sandCircle.stop();\n				_sandCircle.start(\n					[=] { _list->update(); },\n					0.,\n					1.,\n					240,\n					anim::easeOutCubic);\n			}\n', '			SandPlayer::SetSection(_session, false);\n			sandMoveCircle(sandFrom);\n'),
        ('			_session->setActiveChatsFilter(id);\n		} else {\n', '			_session->setActiveChatsFilter(id);\n			SandPlayer::SetSection(_session, false);\n		} else {\n'),
        ('		active->second->setActive(true);\n', '		active->second->setActive(!_sandMusicShown);\n'),
        ('	_list->paintRequest(\n	) | rpl::on_next([=] {\n		const auto top = sandCircleTop();\n		if (top >= 0) {\n			auto p = QPainter(_list);\n', '	setupSandMusic();\n	_container->paintRequest(\n	) | rpl::on_next([=] {\n		const auto top = sandCircleTop();\n		if (top >= 0) {\n			auto p = QPainter(_container);\n'),
        ('					(_list->width() - size) / 2,\n', '					(_container->width() - size) / 2,\n'))
