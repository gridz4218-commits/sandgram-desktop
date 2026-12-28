"""0.06: time and ticks, a round plus, the sand profile, rounded cards, sizes and soft transitions."""
import os, re, sys

ICONS = {
    'bookmark': '<path d="M7 4.500h10a1.500 1.500 0 0 1 1.500 1.500v13.500L12 15.200l-6.500 4.300V6A1.500 1.500 0 0 1 7 4.500z"/>',
}


def apply(root, S, edit):
    lib = lambda name: os.path.join(root, 'lib_ui', 'ui', *name.split('/'))

    def change(path, action):
        with open(path, encoding='utf-8', newline='') as f:
            text = f.read()
        crlf = '\r\n' in text
        old = text.replace('\r\n', '\n')
        new = action(old)
        if new == old:
            sys.exit(f'Nothing changed in {path}')
        with open(path, 'w', encoding='utf-8', newline='') as f:
            f.write(new.replace('\n', '\r\n') if crlf else new)

    def include(path, own, *more):
        lines = ''.join(f'#include "{name}"\n' for name in ('ui/effects/sand.h',) + more)
        edit(path, (f'#include "{own}"\n', f'#include "{own}"\n\n{lines}'))

    for name, body in ICONS.items():
        with open(os.path.join(root, 'Resources', 'icons', 'sand', name + '.svg'), 'w', encoding='utf-8', newline='\n') as f:
            f.write('<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24" fill="none" stroke="#FFFFFF" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round">' + body + '</svg>\n')

    sizes(S, edit)
    chat(S, edit, include)
    compose(S, edit)
    lists(S, edit, lib)
    cards(root, S, edit, include, lib)
    profile(S, edit, change, include)
    settings(S, edit)
    start(S, edit, include)
    edit(os.path.join(root, 'Resources', 'langs', 'lang.strings'),
        ('"Quit Telegram"', '"Quit Sandgram"'), ('"Open Telegram"', '"Open Sandgram"'))
    own_style(root, S, edit)


def sizes(S, edit):
    # Everything is a little smaller than in 0.05.
    edit(S('window/window.style'),
        ('windowFiltersWidth: 94px;', 'windowFiltersWidth: 78px;'),
        ('sandRailLeft: 16px;', 'sandRailLeft: 12px;'),
        ('sandRailWidth: 62px;', 'sandRailWidth: 54px;'),
        ('sandRailPadding: 6px;', 'sandRailPadding: 5px;'),
        ('sandRailCircle: 50px;', 'sandRailCircle: 44px;'),
        ('	iconPosition: point(-1px, -1px);\n	minHeight: 57px;', '	iconPosition: point(-1px, -1px);\n	minHeight: 50px;'),
        ('	iconPosition: point(-1px, -1px);\n	minHeight: 57px;', '	iconPosition: point(-1px, -1px);\n	minHeight: 50px;'),
        ('columnMinimalWidthLeft: 300px;', 'columnMinimalWidthLeft: 250px;'))
    edit(S('dialogs/dialogs.style'),
        ('dialogsUnreadFont: font(13px semibold);\ndialogsUnreadHeight: 22px;', 'dialogsUnreadFont: font(12px semibold);\ndialogsUnreadHeight: 20px;'),
        ('	font: font(16px semibold);', '	font: font(14px semibold);'),
        ('sandTitleFont: font(32px bold);\nsandTitleHeight: 62px;\nsandTitleLeft: 18px;\nsandTitleTop: 12px;',
         'sandTitleFont: font(25px bold);\nsandTitleHeight: 52px;\nsandTitleLeft: 14px;\nsandTitleTop: 8px;'),
        ('dialogsTextFont: font(14px);', 'dialogsTextFont: font(13px);'),
        ('dialogsRowHeight: 77px;', 'dialogsRowHeight: 64px;'),
        ('	padding: margins(16px, 10px, 18px, 10px);\n	photoSize: 56px;\n	nameLeft: 85px;\n	nameTop: 15px;\n	textLeft: 85px;\n	textTop: 40px;\n',
         '	padding: margins(14px, 9px, 16px, 9px);\n	photoSize: 46px;\n	nameLeft: 71px;\n	nameTop: 12px;\n	textLeft: 71px;\n	textTop: 34px;\n'),
        ('	photoSize: 56px;\n	photoPosition: point(16px, 10px);\n	namePosition: point(85px, 15px);\n	statusPosition: point(85px, 40px);',
         '	photoSize: 46px;\n	photoPosition: point(14px, 9px);\n	namePosition: point(71px, 12px);\n	statusPosition: point(71px, 34px);'),
        ('	height: 88px;\n	nameTop: 10px;\n	textTop: 34px;\n	tagTop: 60px;', '	height: 78px;\n	nameTop: 9px;\n	textTop: 31px;\n	tagTop: 54px;'),
        ('	height: 88px;\n	nameTop: 10px;\n	textTop: 34px;\n	topicsSkip: 8px;', '	height: 80px;\n	nameTop: 9px;\n	textTop: 32px;\n	topicsSkip: 8px;'),
        ('	height: 108px;\n	tagTop: 86px;', '	height: 98px;\n	tagTop: 78px;'),
        ('dialogsOnlineBadgeSize: 12px;', 'dialogsOnlineBadgeSize: 10px;'),
        ('	textMargins: margins(16px, 10px, 30px, 6px);', '	textMargins: margins(14px, 8px, 30px, 5px);'),
        ('	placeholderFont: font(14px);', '	placeholderFont: font(13px);'),
        ('	borderRadius: 20px;', '	borderRadius: 18px;'),
        ('	heightMin: 40px;', '	heightMin: 36px;'),
        ('dialogsCancelSearch: CrossButton {\n	width: 40px;\n	height: 40px;', 'dialogsCancelSearch: CrossButton {\n	width: 36px;\n	height: 36px;'),
        ('	cross: CrossAnimation {\n		size: 40px;\n		skip: 14px;', '	cross: CrossAnimation {\n		size: 36px;\n		skip: 12px;'),
        ('sandCompose: IconButton(dialogsMenuToggle) {\n', '''sandSaved: IconButton(dialogsMenuToggle) {
	width: 36px;
	height: 36px;
	icon: icon {{ "sand/bookmark-20x20", windowBoldFg }};
	iconOver: icon {{ "sand/bookmark-20x20", windowBoldFg }};
	rippleAreaSize: 36px;
}
sandCompose: IconButton(sandSaved) {
'''))
    edit(S('info/info.style'),
        ('sandTopBarHeight: 100px;\nsandTopBarPhoto: 64px;', 'sandTopBarHeight: 124px;\nsandTopBarPhoto: 58px;'),
        ('sandTopBarTop: 6px;', 'sandTopBarTop: 20px;'),
        ('sandTopBarStep: 49px;', 'sandTopBarStep: 47px;'),
        ('sandTopBarPill: 29px;', 'sandTopBarPill: 25px;'),
        ('sandTopBarNameStyle: TextStyle(semiboldTextStyle) {\n	font: font(14px semibold);', 'sandTopBarNameStyle: TextStyle(semiboldTextStyle) {\n	font: font(14px semibold);'))
    edit(S('ui/chat/chat.style'),
        ('msgPadding: margins(16px, 10px, 16px, 10px);\nsandTimeHeight: 26px;', 'msgPadding: margins(13px, 8px, 13px, 8px);\nsandTimeHeight: 24px;'),
        ('msgMargin: margins(20px, 9px, 56px, 3px);', 'msgMargin: margins(20px, 7px, 56px, 2px);'),
        ('bubbleRadiusSmall: 7px;\nbubbleRadiusLarge: 21px;', 'bubbleRadiusSmall: 6px;\nbubbleRadiusLarge: 17px;'))
    edit(S('chat_helpers/chat_helpers.style'),
        ('historyTextStyle: TextStyle(defaultTextStyle) {\n	font: font(16px);', 'historyTextStyle: TextStyle(defaultTextStyle) {\n	font: font(14px);'),
        ('	placeholderFont: font(16px);', '	placeholderFont: font(14px);'),
        ('	attach: historyAttach;\n	emoji: historyAttachEmoji;\n	suggestions: defaultEmojiSuggestions;\n	tabbed: defaultEmojiPan;\n	tabbedHeightMin: emojiPanMinHeight;',
         '	attach: sandAttach;\n	emoji: historyAttachEmoji;\n	suggestions: defaultEmojiSuggestions;\n	tabbed: defaultEmojiPan;\n	tabbedHeightMin: emojiPanMinHeight;'))


def chat(S, edit, include):
    # Usual chats: the day with the time, the time between groups and by hover, the state below.
    edit(S('history/view/history_view_element.h'),
        ('	[[nodiscard]] bool sandTimeShown() const {\n', '	void setSandTime(Element *previous);\n	[[nodiscard]] bool sandTimeShown() const {\n'))
    path = S('history/view/history_view_element.cpp')
    edit(path,
        ('bool Element::sandHidesInfo() const {\n', '''void Element::setSandTime(Element *previous) {
	const auto item = data();
	const auto time = previous
		&& (_context == Context::History)
		&& !displayDate()
		&& !isHidden()
		&& !item->isEmpty()
		&& !item->isService()
		&& !item->isSponsored()
		&& !item->isPost()
		&& (std::abs(previous->data()->date() - item->date()) >= 900);
	if (_sandTime != time) {
		_sandTime = time;
		setPendingResize();
	}
}

bool Element::sandHidesInfo() const {
'''))
    edit(S('history/view/history_view_message.cpp'),
        ('			&& (Element::Moused() == this)\n			&& !selectionTranslation\n', '			&& delegate()->elementUnderCursor(this)\n			&& !selectionTranslation\n'))
    path = S('history/view/history_view_list_widget.cpp')
    include(path, 'history/view/history_view_list_widget.h', 'ui/effects/sand_words.h')
    edit(path,
        ('				view->setDisplayDate(!HidesDates(_context));\n				view->setAttachToPrevious(false);\n', '				view->setDisplayDate(!HidesDates(_context));\n				view->setSandTime(nullptr);\n				view->setAttachToPrevious(false);\n'),
        ('			auto attached = next->computeIsAttachToPrevious(view);\n', '			next->setSandTime(view);\n			auto attached = next->computeIsAttachToPrevious(view);\n'),
        ('				if (const auto date = view->Get<HistoryView::DateBadge>()) {\n					date->paint(p, context.st, dateY, width, _isChatWide);\n', '''				if (dateInPlace
					&& (_context == Context::History)
					&& !view->data()->isService()) {
					// The day and the time of the first message.
					const auto day = view->dateTime().date();
					const auto today = QDate::currentDate();
					const auto name = (day == today)
						? SandWords::Today()
						: (day.addDays(1) == today)
						? SandWords::Yesterday()
						: langDayOfMonthFull(day);
					const auto text = name + ' ' + QLocale().toString(
						view->dateTime().time(),
						QLocale::ShortFormat);
					const auto area = QRect(
						0,
						dateY + st::msgServiceMargin.top(),
						width,
						dateHeight);
					auto pill = QRect(
						0,
						0,
						st::sandTimeFont->width(text) + st::sandTimeFont->height,
						st::sandTimeFont->height * 3 / 2);
					pill.moveCenter(area.center());
					Ui::Sand::PaintPill(p, pill);
					p.setFont(st::sandTimeFont);
					p.setPen(Ui::Sand::Sub());
					p.drawText(area, Qt::AlignCenter, text);
				} else if (const auto date = view->Get<HistoryView::DateBadge>()) {
					date->paint(p, context.st, dateY, width, _isChatWide);
'''),
        ('	paintDates(p, context, clip);\n	paintForumThreadBars(p, context, clip);\n', '	paintDates(p, context, clip);\n	paintForumThreadBars(p, context, clip);\n	paintSandState(p);\n'),
        ('void ListWidget::paintForumThreadBars(\n		QPainter &p,\n', '''void ListWidget::paintSandState(QPainter &p) {
	p.setOpacity(1.);
	if (_context != Context::History || _items.empty() || !loadedAtBottom()) {
		return;
	}
	const auto view = _items.back().get();
	const auto item = view->data();
	const auto history = item->history();
	if (!item->out()
		|| item->isService()
		|| history->peer->isSelf()
		|| view->isHidden()
		|| !view->hidesBottomInfo()) {
		return;
	}
	const auto text = item->isSending()
		? SandWords::Sending()
		: item->unread(history)
		? SandWords::Sent()
		: SandWords::Read();
	p.setFont(st::sandTimeFont);
	p.setPen(Ui::Sand::Sub());
	p.drawText(
		QRect(
			0,
			itemTop(view) + view->height(),
			width() - st::msgMargin.left() - st::msgPadding.top() / 2,
			st::sandTimeFont->height),
		Qt::AlignRight | Qt::AlignTop,
		text);
}

void ListWidget::paintForumThreadBars(
		QPainter &p,
'''),
        ('	update(0, top + range.top, width(), range.height);\n', '	const auto last = !_items.empty() && (_items.back().get() == view);\n	update(\n		0,\n		top + range.top,\n		width(),\n		range.height + (last ? st::historyPaddingBottom : 0));\n'))
    edit(S('history/view/history_view_list_widget.h'),
        ('	void paintForumThreadBars(\n', '	void paintSandState(QPainter &p);\n	void paintForumThreadBars(\n'))

    # The header of a new chat appears softly.
    path = S('history/view/history_view_top_bar_widget.h')
    edit(path, ('	int _sandBadge = 0;\n', '	int _sandBadge = 0;\n	Ui::Animations::Simple _sandShown;\n	Ui::Animations::Simple _sandLeft;\n	std::optional<bool> _sandOnline;\n	QRect _sandCapsule;\n'))
    path = S('history/view/history_view_top_bar_widget.cpp')
    edit(path,
        ('	_sandUserpic = {};\n	_sandBadge = 0;\n', '	_sandUserpic = {};\n	_sandBadge = 0;\n	_sandOnline = std::nullopt;\n	_sandLeft.stop();\n	_sandShown.stop();\n	Ui::Sand::WakeRing(this);\n	_sandShown.start([=] { update(); }, 0., 1., 260, anim::easeOutCubic);\n'),
        ('	const auto photoPeer = namePeer ? namePeer : peer;\n', '	const auto photoPeer = namePeer ? namePeer : peer;\n	const auto shown = _sandShown.value(1.);\n	p.setOpacity(0.15 + 0.85 * shown);\n	const auto opaque = gsl::finally([&] { p.setOpacity(1.); });\n'))


def compose(S, edit):
    # The plus is a separate circle, the field is a pill to the right of it.
    edit(S('history/view/controls/history_view_compose_controls.h'),
        ('	void updateControlsGeometry(QSize size);\n', '	void updateControlsGeometry(QSize size);\n	[[nodiscard]] int sandPillLeft() const;\n'))
    edit(S('history/view/controls/history_view_compose_controls.cpp'),
        ('void ComposeControls::updateControlsGeometry(QSize size) {\n', '''int ComposeControls::sandPillLeft() const {
	return (_backgroundRect || !_attachToggle)
		? 0
		: (_attachToggle->width() + Ui::Sand::Gap());
}

void ComposeControls::updateControlsGeometry(QSize size) {
	const auto sandLeft = sandPillLeft();
	const auto sandLead = _backgroundRect
		? 0
		: (Ui::Sand::Lead(_botMenu || _sendAs)
			+ (_attachToggle ? Ui::Sand::Gap() : 0));
'''),
        ('		- ((_attachToggle || _sendAs) ? _st.padding.left() : _st.fieldLeft)\n', '		- (sandLeft\n			? 0\n			: (_attachToggle || _sendAs)\n			? _st.padding.left()\n			: _st.fieldLeft)\n		- sandLead\n'),
        ('	left += (_attachToggle || _sendAs) ? _st.padding.left() : _st.fieldLeft;\n	if (_botMenu) {\n		const auto skip = st::historyBotMenuSkip;\n		_botMenu->moveToLeft(left + skip, buttonsTop + skip);\n		left += skip + _botMenu->width();\n	}\n',
         '''	left += sandLeft
		? 0
		: (_attachToggle || _sendAs)
		? _st.padding.left()
		: _st.fieldLeft;
	const auto placeBotMenu = [&] {
		if (_botMenu) {
			const auto skip = st::historyBotMenuSkip;
			_botMenu->moveToLeft(left + skip, buttonsTop + skip);
			left += skip + _botMenu->width();
		}
	};
	if (_backgroundRect) {
		placeBotMenu();
	}
'''),
        ('		_attachToggle->moveToLeft(left, buttonsTop);\n		left += _attachToggle->width();\n	}\n', '		_attachToggle->moveToLeft(left, buttonsTop);\n		left += _attachToggle->width();\n	}\n	left += sandLead;\n	if (!_backgroundRect) {\n		placeBotMenu();\n	}\n'),
        ('	_header->resizeToWidth(size.width());\n	_header->moveToLeft(\n		0,\n', '	_header->resizeToWidth(size.width() - sandLeft);\n	_header->moveToLeft(\n		sandLeft,\n'),
        ('		size.height() - _voiceRecordBar->height());\n}\n\nvoid ComposeControls::updateControlsVisibility() {', '		size.height() - _voiceRecordBar->height());\n	if (!_backgroundRect) {\n		Ui::Sand::RoundWidget(\n			_voiceRecordBar.get(),\n			_st.attach.height / 2);\n	}\n}\n\nvoid ComposeControls::updateControlsVisibility() {'),
        ('		paintBackground(p, _wrap->rect(), clip);\n', '''		const auto left = sandPillLeft();
		if (left > 0) {
			const auto size = _st.attach.height;
			Ui::Sand::PaintCircle(p, QRect(
				0,
				_wrap->height() - size,
				_attachToggle->width(),
				size));
		}
		paintBackground(
			p,
			_wrap->rect().marginsRemoved({ left, 0, 0, 0 }),
			clip);
'''),
        ('void ComposeControls::updateAiButtonGeometry() {\n	if (_aiButton->isHidden()) {\n		return;\n	}\n	const auto anchorLeft = _attachToggle ? _attachToggle->x() : _field->x();\n',
         'void ComposeControls::updateAiButtonGeometry() {\n	if (_aiButton->isHidden()) {\n		return;\n	}\n	const auto anchorLeft = (_attachToggle && _backgroundRect)\n		? _attachToggle->x()\n		: _field->x();\n'))
    path = S('history/view/history_view_chat_section.cpp')
    edit(path,
        ('	_composeControls->resizeToWidth(width() - 2 * Ui::Sand::Gap());\n', '	_composeControls->resizeToWidth(width() - 2 * Ui::Sand::Side(width()));\n'),
        ('	const auto gap = Ui::Sand::Gap();\n', '	const auto gap = Ui::Sand::Gap();\n	const auto side = Ui::Sand::Side(contentWidth);\n'),
        ('	_composeControls->move(gap, composeTop);\n', '	_composeControls->move(side, composeTop);\n'))


def lists(S, edit, lib):
    # The white circle slides between the folders.
    edit(lib('widgets/side_bar_button.cpp'),
        ('style::ConvertScale(50)', 'style::ConvertScale(44)'),
        ('''			if (_active) {
				p.setBrush(st::activeButtonBg);
				p.drawEllipse(circle);
			} else if (isOver() || isDown()) {
''', '''			if (!_active && (isOver() || isDown())) {
'''))
    edit(S('window/window_filters_menu.h'),
        ('	int _sandOthers = 0;\n', '	int _sandOthers = 0;\n	Ui::Animations::Simple _sandCircle;\n	int _sandCircleFrom = -1;\n'),
        ('	void setupSandMe();\n', '	void setupSandMe();\n	[[nodiscard]] int sandCircleTop() const;\n'))
    path = S('window/window_filters_menu.cpp')
    edit(path,
        ('		const auto i = _filters.find(_activeFilterId);\n', '		const auto sandFrom = sandCircleTop();\n		const auto i = _filters.find(_activeFilterId);\n'),
        ('			j->second->setActive(true);\n			scrollToButton(j->second);\n', '''			j->second->setActive(true);
			scrollToButton(j->second);
			if (sandFrom >= 0) {
				_sandCircleFrom = sandFrom;
				_sandCircle.stop();
				_sandCircle.start(
					[=] { _list->update(); },
					0.,
					1.,
					240,
					anim::easeOutCubic);
			}
'''),
        ('	_list->setAccessibleName(tr::lng_filters_title(tr::now));\n', '''	_list->setAccessibleName(tr::lng_filters_title(tr::now));
	_list->paintRequest(
	) | rpl::on_next([=] {
		const auto top = sandCircleTop();
		if (top >= 0) {
			auto p = QPainter(_list);
			const auto size = st::sandRailCircle;
			const auto height = st::windowFiltersButtonIconsOnly.minHeight;
			Ui::Sand::PaintCircle(
				p,
				QRect(
					(_list->width() - size) / 2,
					top + (height - size) / 2,
					size,
					size),
				Ui::Sand::Accent());
		}
	}, _list->lifetime());
'''),
        ('void FiltersMenu::setupSandMe() {\n', '''int FiltersMenu::sandCircleTop() const {
	const auto i = _filters.find(_activeFilterId);
	if (i == end(_filters)) {
		return -1;
	}
	const auto top = i->second->y();
	return _sandCircle.animating()
		? anim::interpolate(_sandCircleFrom, top, _sandCircle.value(1.))
		: top;
}

void FiltersMenu::setupSandMe() {
'''))

    # The chosen chat changes softly, a folder appears from the black.
    edit(S('dialogs/dialogs_inner_widget.h'),
        ('	FilterId _filterId = 0;\n', '	FilterId _filterId = 0;\n	Key _sandChat;\n	Key _sandChatWas;\n	Ui::Animations::Simple _sandChatChange;\n	Ui::Animations::Simple _sandFolder;\n'))
    edit(S('dialogs/dialogs_inner_widget.cpp'),
        ('	const auto videoPaused = _controller->isGifPausedAtLeastFor(\n', '''	if (_sandChat != activeEntry.key) {
		_sandChatWas = std::exchange(_sandChat, activeEntry.key);
		_sandChatChange.stop();
		_sandChatChange.start([=] { update(); }, 0., 1., 180);
	}
	const auto sandChange = _sandChatChange.value(1.);
	const auto sandFolder = gsl::finally([&] {
		if (_sandFolder.animating()) {
			auto color = QBrush(currentBg()).color();
			color.setAlphaF(1. - _sandFolder.value(1.));
			p.resetTransform();
			p.setOpacity(1.);
			p.fillRect(e->rect(), color);
		}
	});
	const auto videoPaused = _controller->isGifPausedAtLeastFor(
'''),
        ('		} else {\n			Ui::RowPainter::Paint(p, row, videoUserpic, context);\n		}\n', '''		} else {
			const auto now = (sandChange < 1.) && mayBeActive && active;
			const auto was = (sandChange < 1.)
				&& !active
				&& _sandChatWas
				&& (row->key() == _sandChatWas);
			if (now || was) {
				// The white row melts into the black one and back.
				const auto opacity = p.opacity();
				const auto tags = context.chatsFilterTags;
				context.active = false;
				Ui::RowPainter::Paint(p, row, videoUserpic, context);
				p.setOpacity(opacity * (now ? sandChange : (1. - sandChange)));
				context.active = true;
				context.chatsFilterTags = nullptr;
				Ui::RowPainter::Paint(p, row, videoUserpic, context);
				p.setOpacity(opacity);
				context.chatsFilterTags = tags;
				context.active = active;
			} else {
				Ui::RowPainter::Paint(p, row, videoUserpic, context);
			}
		}
'''),
        ('	saveChatsFilterScrollState(_filterId);\n	if (_openedFolder) {\n', '	saveChatsFilterScrollState(_filterId);\n	_sandFolder.stop();\n	_sandFolder.start([=] { update(); }, 0., 1., 220, anim::easeOutCubic);\n	if (_openedFolder) {\n'))

    # Saved messages next to the search, as in 0.02.
    path = S('dialogs/dialogs_widget.cpp')
    edit(path,
        (', _savedMessages(_searchControls, st::dialogsMenuToggle)\n', ', _savedMessages(_searchControls, st::sandSaved)\n'),
        ('	_savedMessages->setIconOverride(&st::menuIconSavedMessages, &st::menuIconSavedMessages);\n', ''),
        ('	_savedMessages->hide();\n	_sandCompose->setAccessibleName', '	_savedMessages->setVisible(_layout != Layout::Child);\n	_searchControls->paintRequest(\n	) | rpl::on_next([=] {\n		if (!_savedMessages->isHidden()) {\n			auto p = QPainter(_searchControls);\n			Ui::Sand::PaintCircle(p, _savedMessages->geometry());\n		}\n	}, _searchControls->lifetime());\n	_sandCompose->setAccessibleName'),
        ('	const auto savedReserve = 0;\n', '	const auto savedReserve = (_layout != Layout::Child\n		&& narrowRatio < 0.5)\n		? (_savedMessages->width() + st::dialogsFilterPadding.x())\n		: 0;\n'),
        ('		filterTop + (_search->height() - _savedMessages->height()) / 2);\n', '		filterTop + (_search->height() - _savedMessages->height()) / 2);\n	_savedMessages->setVisible((_layout != Layout::Child)\n		&& (narrowRatio < 0.5));\n'))


def cards(root, S, edit, include, lib):
    with open(lib('widgets/sand_gap.h'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('''/*
Sandgram: the black space between two rounded cards.
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include "ui/style/style_core_scale.h"
#include "styles/palette.h"

#include <QtGui/QPainter>
#include <QtWidgets/QWidget>

namespace Ui {

// Nothing continues above or below a divider at the very edge.
[[nodiscard]] inline bool SandGapAtEdge(const QWidget *widget, bool top) {
	for (auto w = widget; w && w->parentWidget(); w = w->parentWidget()) {
		if (w->property("sandCards").toBool()) {
			return true;
		}
		const auto parent = w->parentWidget();
		if (top ? (w->y() > 0) : (w->y() + w->height() < parent->height())) {
			return false;
		} else if (w->isWindow()) {
			break;
		}
	}
	return false;
}

inline void PaintSandGap(
		QPainter &p,
		const QWidget *widget,
		QRect rect,
		const QColor &bg,
		bool above,
		bool below) {
	p.fillRect(rect, bg);
	const auto radius = style::ConvertScale(14);
	if (rect.height() < 2 * radius + 4) {
		return;
	}
	p.save();
	p.setClipRect(rect, Qt::IntersectClip);
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);
	p.setBrush(st::windowBg->c);
	const auto card = [&](int y) {
		p.drawRoundedRect(
			QRect(rect.x(), y, rect.width(), 3 * radius),
			radius,
			radius);
	};
	if (above && !SandGapAtEdge(widget, true)) {
		card(rect.y() - 2 * radius);
	}
	if (below && !SandGapAtEdge(widget, false)) {
		card(rect.y() + rect.height() - radius);
	}
	p.restore();
}

} // namespace Ui
''')
    path = lib('widgets/box_content_divider.cpp')
    edit(path,
        ('#include "styles/style_layers.h"\n', '#include "ui/widgets/sand_gap.h"\n#include "styles/style_layers.h"\n'),
        ('''	p.fillRect(e->rect(), _st.bg);
	if (_parts & RectPart::Top) {
		paintTop(p);
	}
	if (_parts & RectPart::Bottom) {
		paintBottom(p);
	}
''', '''	PaintSandGap(
		p,
		this,
		rect(),
		_st.bg->c,
		(_parts & RectPart::Top),
		(_parts & RectPart::Bottom));
'''))
    path = lib('wrap/vertical_blocks.cpp')
    edit(path,
        ('#include "ui/widgets/labels.h"\n', '#include "ui/widgets/labels.h"\n#include "ui/widgets/sand_gap.h"\n'),
        ('''	p.fillRect(0, top, width(), bottom - top, _st.bg);
	if (_above != Neighbor::Divider) {
		_st.top.fill(p, QRect(0, top, width(), _st.top.height()));
	}
	if (_below != Neighbor::Divider) {
		_st.bottom.fill(p, QRect(
			0,
			bottom - _st.bottom.height(),
			width(),
			_st.bottom.height()));
	}
''', '''	PaintSandGap(
		p,
		this,
		QRect(0, top, width(), bottom - top),
		_st.bg->c,
		(_above != Neighbor::Divider),
		(_below != Neighbor::Divider));
'''))
    edit(lib('widgets/widgets.style'),
        ('boxDividerHeight: 8px;', 'boxDividerHeight: 38px;'),
        ('defaultBoxDividerLabelPadding: margins(22px, 8px, 22px, 16px);', 'defaultBoxDividerLabelPadding: margins(18px, 22px, 18px, 26px);'))
    edit(lib('basic.style'), ('defaultVerticalListSkip: 6px;', 'defaultVerticalListSkip: 1px;'))
    edit(lib('layers/layers.style'), ('boxRadius: 8px;', 'boxRadius: 16px;'))

    path = S('info/info_content_widget.h')
    edit(path,
        ('	void setScrollTopSkip(int scrollTopSkip);\n', '	[[nodiscard]] int sandSide() const;\n	void setScrollTopSkip(int scrollTopSkip);\n'))
    path = S('info/info_content_widget.cpp')
    include(path, 'info/info_content_widget.h')
    edit(path,
        ('		_bg = (value == Wrap::Layer)\n			? st::boxBg\n			: st::profileBg;\n', '		_bg = sandSide()\n			? st::boxDividerBg\n			: (value == Wrap::Layer)\n			? st::boxBg\n			: st::profileBg;\n'),
        ('void ContentWidget::resizeEvent(QResizeEvent *e) {\n', '''int ContentWidget::sandSide() const {
	const auto type = _controller->section().type();
	return (type == Section::Type::Profile
		|| type == Section::Type::Settings)
		? Ui::Sand::CardSide()
		: 0;
}

void ContentWidget::resizeEvent(QResizeEvent *e) {
'''),
        ('	_innerWrap->move(0, 0);\n', '	_innerWrap->move(0, 0);\n	if (sandSide()) {\n		Ui::Sand::Cards(_innerWrap->entity());\n	}\n'),
        ('	_innerWrap->setPadding({ 0, reserve, 0, addedToBottom });\n', '	const auto side = sandSide();\n	_innerWrap->setPadding({\n		side,\n		reserve,\n		side,\n		addedToBottom + side,\n	});\n'),
        ('	filler->setTargetWidget(base::unique_qptr<Ui::RpWidget>(result));\n', '	filler->setTargetWidget(base::unique_qptr<Ui::RpWidget>(result));\n	if (sandSide()) {\n		Ui::Sand::Cards(result);\n	}\n'))
    edit(S('info/info_flexible_scroll.cpp'),
        ('	inner->widthValue(\n	) | rpl::on_next([=](int w) {\n		pinnedToTop->resize(w, pinnedToTop->height());\n', '	scroll->widthValue(\n	) | rpl::on_next([=](int w) {\n		pinnedToTop->resize(w, pinnedToTop->height());\n'))
    edit(S('info/profile/info_profile_widget.cpp'),
        ('			_pinnedToTop->resizeToWidth(w);\n', '			_pinnedToTop->resizeToWidth(w + 2 * sandSide());\n'),
        ('			_pinnedToBottom->resizeToWidth(s.width());\n', '			_pinnedToBottom->resizeToWidth(s.width() + 2 * sandSide());\n'))
    edit(S('info/settings/info_settings_widget.cpp'),
        ('			_pinnedToTop->resizeToWidth(w);\n', '			_pinnedToTop->resizeToWidth(w + 2 * sandSide());\n'),
        ('			_pinnedToBottom->resizeToWidth(s.width());\n', '			_pinnedToBottom->resizeToWidth(s.width() + 2 * sandSide());\n'),
        ('			_inner->moveToLeft(0, std::min(0, current));\n', '			_inner->moveToLeft(sandSide(), std::min(0, current));\n'))

    # The bottom of the layer and the bars are black too.
    path = S('info/info_layer_widget.cpp')
    include(path, 'info/info_layer_widget.h')
    edit(path,
        ('''				Ui::FillRoundRect(p, bottom, st::boxBg, {
					.p = { QPixmap(), QPixmap(), corners.p[2], corners.p[3] }
				});
''', '''				p.save();
				p.setClipRect(bottom);
				Ui::Sand::PaintPanel(
					p,
					bottom.marginsAdded({ 0, 2 * radius, 0, 0 }),
					Ui::Sand::Bg(),
					radius);
				p.restore();
'''),
        ('		const auto &color = rounding ? rounding->color() : st::boxBg;\n', '		const auto &color = rounding ? rounding->color() : st::boxDividerBg;\n'),
        ('''			Ui::FillRoundRect(p, top, st::boxBg, {
				.p = { corners.p[0], corners.p[1], QPixmap(), QPixmap() }
			});
		}
		p.fillRect(0, radius, width(), height() - 2 * radius, st::boxBg);
''', '''			p.save();
			p.setClipRect(top);
			Ui::Sand::PaintPanel(
				p,
				top.marginsAdded({ 0, 0, 0, 2 * radius }),
				Ui::Sand::Bg(),
				radius);
			p.restore();
		}
		p.fillRect(0, radius, width(), height() - 2 * radius, Ui::Sand::Bg());
'''),
        ('	const auto &corners = Ui::CachedCornerPixmaps(Ui::BoxCorners);\n', ''))
    edit(S('info/info.style'),
        ('	titlePosition: point(24px, 17px);\n	titleWithSubtitlePosition: point(16px, 9px);\n	subtitlePosition: point(16px, 30px);\n	bg: boxBg;',
         '	titlePosition: point(24px, 13px);\n	titleWithSubtitlePosition: point(16px, 9px);\n	subtitlePosition: point(16px, 30px);\n	bg: boxDividerBg;'),
        ('infoLayerTopBar: InfoTopBar(infoTopBar) {\n	height: infoLayerTopBarHeight;\n	back: infoLayerTopBarBack;\n	title: boxTitle;', 'sandLayerTitle: FlatLabel(boxTitle) {\n	maxHeight: 30px;\n	style: TextStyle(defaultTextStyle) {\n		font: font(21px bold);\n	}\n}\ninfoLayerTopBar: InfoTopBar(infoTopBar) {\n	height: infoLayerTopBarHeight;\n	back: infoLayerTopBarBack;\n	title: sandLayerTitle;'),
        ('infoProfileSkip: 7px;', 'infoProfileSkip: 3px;'))


def profile(S, edit, change, include):
    edit(S('info/profile/info_profile_top_bar.style'),
        ('infoProfileTopBarTitleTop: 113px;\ninfoProfileTopBarStatusTop: 134px;\ninfoProfileTopBarPhotoTop: 24px;', 'infoProfileTopBarTitleTop: 146px;\ninfoProfileTopBarStatusTop: 176px;\ninfoProfileTopBarPhotoTop: 30px;'),
        ('infoProfileTopBarPhotoSize: 80px;', 'infoProfileTopBarPhotoSize: 100px;'))
    edit(S('info/info.style'),
        ('infoProfileTopBarHeightMax: 180px + infoLayerTopBarHeight;', 'infoProfileTopBarHeightMax: 236px + infoLayerTopBarHeight;'),
        ('infoProfileTopBarActionButtonSize: 52px;', 'infoProfileTopBarActionButtonSize: 68px;'))

    # Round buttons with a word below, the first one is white.
    path = S('info/profile/info_profile_top_bar_action_button.h')
    edit(path,
        ('	void setDragHover(bool hover);\n', '	void setDragHover(bool hover);\n	void setSandPrimary();\n'),
        ('	bool _dragHover = false;\n', '	bool _dragHover = false;\n	bool _sandPrimary = false;\n	[[nodiscard]] QRect sandCircle() const;\n'))
    path = S('info/profile/info_profile_top_bar_action_button.cpp')
    include(path, 'info/profile/info_profile_top_bar_action_button.h')
    def button(text):
        a = text.index('void TopBarActionButton::paintEvent(QPaintEvent *e) {')
        b = text.index('void TopBarActionButton::onStateChanged(')
        text = text[:a] + '''void TopBarActionButton::setSandPrimary() {
	_sandPrimary = !_isToggle;
	update();
}

QRect TopBarActionButton::sandCircle() const {
	const auto progress = std::min(
		float64(height()) / st::infoProfileTopBarActionButtonSize,
		1.);
	const auto size = int(style::ConvertScale(46) * progress);
	return QRect((width() - size) / 2, 0, size, size);
}

void TopBarActionButton::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);

	const auto progress = std::min(
		float64(height()) / st::infoProfileTopBarActionButtonSize,
		1.);
	const auto circle = sandCircle();
	if (circle.isEmpty()) {
		return;
	}
	p.setOpacity(progress);
	const auto over = _overAnimation.value((isOver() || _dragHover) ? 1. : 0.);
	{
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(_dragHover
			? QPen(Ui::Sand::Accent(), st::lineWidth * 2)
			: QPen(Qt::NoPen));
		p.setBrush(_sandPrimary
			? anim::color(st::activeButtonBg, st::activeButtonBgOver, over)
			: anim::color(
				anim::with_alpha(Ui::Sand::Panel(), 0.92),
				anim::with_alpha(Ui::Sand::Hover(), 0.96),
				over));
		p.drawEllipse(circle);
	}
	const auto rippleColor = _sandPrimary
		? QColor(0, 0, 0, 36)
		: QColor(255, 255, 255, 36);
	paintRipple(p, circle.x(), circle.y(), &rippleColor);

	if (_lottie || _icon) {
		const auto iconSize = st::infoProfileTopBarActionButtonIconSize;
		const auto color = _sandPrimary
			? Ui::Sand::OnAccent()
			: Ui::Sand::Fg();
		p.save();
		p.translate(QRectF(circle).center());
		p.scale(progress, progress);
		p.translate(-iconSize / 2., -iconSize / 2.);
		if (_lottie) {
			_lottie->paint(p, 0, 0, color);
		} else {
			_icon->paint(p, 0, 0, iconSize, color);
		}
		p.restore();
	}

	const auto available = width();
	const auto font = FittingFont(_text, available);
	const auto textTop = circle.height()
		+ int(style::ConvertScale(5) * progress);
	p.setOpacity(std::clamp(progress * 2. - 1., 0., 1.));
	p.setFont(font);
	p.setPen(Ui::Sand::Sub());
	p.drawText(
		QRect(
			0,
			textTop,
			width(),
			font->height),
		font->elided(_text, available, Qt::ElideMiddle),
		style::al_top);
}

''' + text[b:]
        return (text
            .replace('	return Ui::RippleAnimation::RoundRectMask(size(), st::boxRadius);\n', '	const auto size = style::ConvertScale(46);\n	return Ui::RippleAnimation::EllipseMask({ size, size });\n')
            .replace('	return mapFromGlobal(QCursor::pos());\n', '	return mapFromGlobal(QCursor::pos()) - sandCircle().topLeft();\n'))
    change(path, button)

    path = S('info/profile/info_profile_top_bar.h')
    edit(path,
        ('namespace Data {\n', 'namespace Data {\nclass PhotoMedia;\n'),
        ('	[[nodiscard]] QRect userpicGeometry() const;\n', '''	[[nodiscard]] QRect userpicGeometry() const;
	[[nodiscard]] QRect sandCircle() const;
	[[nodiscard]] float64 sandOpened() const;
	void sandToggle();
	void sandApply();
	void sandLoadPhoto();
	void sandRefreshPhoto();
	bool sandRefreshTint();
	void sandPaintTint(QPainter &p, QRect clip);
	void paintSandPhoto(QPainter &p, float64 opened);
'''),
        ('	base::unique_qptr<Ui::AbstractButton> _userpicButton;\n', '''	base::unique_qptr<Ui::AbstractButton> _userpicButton;

	bool _sandOpen = false;
	Ui::Animations::Simple _sandOpenAnimation;
	rpl::variable<int> _sandExtra = 0;
	QImage _sandPhoto;
	int _sandPhotoReady = 0;
	QColor _sandTint;
	InMemoryKey _sandTintKey;
	std::shared_ptr<Data::PhotoMedia> _sandPhotoMedia;
'''))
    edit(S('info/profile/info_profile_pills.cpp'),
        ('	return _pillsReserve.value() | rpl::map([=] {\n', '	return rpl::merge(\n		_pillsReserve.value(),\n		_sandExtra.changes()\n	) | rpl::map([=] {\n'))
    path = S('info/profile/info_profile_top_bar.cpp')
    include(path, 'info/profile/info_profile_top_bar.h', 'data/data_photo_media.h', 'data/data_file_origin.h')

    def bar(text):
        def body(text, start, new):
            a = text.index(start)
            b = text.index('\n}\n', a) + 3
            return text[:a] + new + text[b:]
        # Strictly black and white, without coloured profiles.
        text = body(text, 'std::optional<Data::ColorProfileSet> TopBar::effectiveColorProfile() const {', 'std::optional<Data::ColorProfileSet> TopBar::effectiveColorProfile() const {\n	return std::nullopt;\n}\n')
        a = text.index('auto TopBar::effectiveCollectible() const')
        b = text.index('\n}\n', a) + 3
        text = text[:a] + 'auto TopBar::effectiveCollectible() const\n-> std::shared_ptr<Data::EmojiStatusCollectible> {\n	return _localCollectible\n		? _localCollectible\n		: _peer->emojiStatusId().collectible;\n}\n' + text[b:]
        text = text.replace('QRect TopBar::userpicGeometry() const {\n', '''float64 TopBar::sandOpened() const {
	const auto value = _sandOpenAnimation.value(_sandOpen ? 1. : 0.);
	return value * value * (3. - 2. * value);
}

QRect TopBar::userpicGeometry() const {
	const auto circle = sandCircle();
	const auto opened = sandOpened();
	if (opened <= 0.) {
		return circle;
	}
	const auto side = [&](int from, int to) {
		return anim::interpolate(from, to, opened);
	};
	return QRect(
		side(circle.x(), 0),
		side(circle.y(), 0),
		side(circle.width(), width()),
		side(circle.height(), height()));
}

void TopBar::sandToggle() {
	_sandOpen = !_sandOpen;
	if (_sandOpen) {
		sandRefreshPhoto();
	}
	_sandOpenAnimation.start(
		[=] { sandApply(); },
		_sandOpen ? 0. : 1.,
		_sandOpen ? 1. : 0.,
		760);
	sandApply();
}

void TopBar::sandApply() {
	const auto opened = sandOpened();
	const auto extra = int(base::SafeRound(st::sandProfileExtra * opened));
	const auto applied = _sandExtra.current();
	if (applied != extra) {
		QWidget::setMaximumHeight(QWidget::maximumHeight() - applied + extra);
		_sandExtra = extra;
	}
	for (const auto &gift : _pinnedToTopGifts) {
		if (gift.button) {
			gift.button->setVisible(opened <= 0.);
		}
	}
	updateLabelsPosition();
	update();
}

// The large photo is loaded together with the profile, not on a click.
void TopBar::sandLoadPhoto() {
	if (_topicIconView || _savedMessages) {
		return;
	}
	sandRefreshPhoto();
	sandRefreshTint();
	rpl::merge(
		_peer->session().downloaderTaskFinished() | rpl::to_empty,
		_peer->session().changes().peerUpdates(
			_peer,
			Data::PeerUpdate::Flag::Photo
				| Data::PeerUpdate::Flag::FullInfo
		) | rpl::to_empty
	) | rpl::on_next([=] {
		const auto was = _sandPhotoReady;
		sandRefreshPhoto();
		if (_sandPhotoReady != was) {
			_userpicUniqueKey = InMemoryKey();
			update();
		}
		if (sandRefreshTint()) {
			adjustColors(_sandTint.isValid()
				? std::optional<QColor>(Ui::BlendColors(
					_sandTint,
					Ui::Sand::Bg(),
					0.55))
				: std::nullopt);
		}
	}, lifetime());
}

// The profile takes the color of the photo, black and white stays black.
bool TopBar::sandRefreshTint() {
	const auto key = _peer->userpicUniqueKey(_userpicView);
	if (_sandTintKey == key) {
		return false;
	}
	_sandTintKey = key;
	static const auto Demo = !qEnvironmentVariableIsEmpty("SANDGRAM_DEMO");
	const auto tint = (Demo && peerToUser(_peer->id).bare == 1003)
		? QColor(214, 122, 74)
		: _peer->hasUserpic()
		? Ui::Sand::MainColor(
			PeerData::GenerateUserpicImage(_peer, _userpicView, 64, 0))
		: QColor();
	if (_sandTint == tint) {
		return false;
	}
	_sandTint = tint;
	return true;
}

void TopBar::sandPaintTint(QPainter &p, QRect clip) {
	const auto gradient = Ui::Sand::TintGradient(_sandTint, height());
	if (!clipTouchesRoundedCorners(clip)) {
		p.fillRect(clip, gradient);
		return;
	}
	auto path = QPainterPath();
	const auto radius = st::boxRadius;
	path.addRoundedRect(
		rect() + QMargins{ 0, 0, 0, radius + 1 },
		radius,
		radius);
	auto hq = PainterHighQualityEnabler(p);
	p.fillPath(path, gradient);
}

void TopBar::sandRefreshPhoto() {
	constexpr auto kSide = 640;
	const auto id = _peer->userpicPhotoId();
	const auto known = id && (id != PeerData::kUnknownPhotoId);
	if (known) {
		const auto photo = _peer->owner().photo(id);
		if (!_sandPhotoMedia || _sandPhotoMedia->owner() != photo) {
			_sandPhotoMedia = photo->createMediaView();
			_sandPhoto = QImage();
			_sandPhotoReady = 0;
		}
		// The places of the files may come later, with the full info.
		if (_sandPhotoReady < 2) {
			for (const auto size : {
				Data::PhotoSize::Large,
				Data::PhotoSize::Thumbnail,
			}) {
				_sandPhotoMedia->wanted(size, _peer->userpicPhotoOrigin());
			}
			if (const auto large = _sandPhotoMedia->image(
					Data::PhotoSize::Large)) {
				_sandPhoto = large->original();
				_sandPhotoReady = 2;
			} else if (_sandPhotoReady < 1) {
				if (const auto middle = _sandPhotoMedia->image(
						Data::PhotoSize::Thumbnail)) {
					_sandPhoto = middle->original();
					_sandPhotoReady = 1;
				}
			}
		}
	} else if (_sandPhotoMedia) {
		_sandPhotoMedia = nullptr;
		_sandPhoto = QImage();
		_sandPhotoReady = 0;
	}
	if (!_sandPhotoReady && (_sandOpen || _sandPhoto.isNull())) {
		_sandPhoto = (id || _peer->hasUserpic())
			? PeerData::GenerateUserpicImage(_peer, _userpicView, kSide, 0)
			: Ui::Sand::SquareUserpic(_peer->name(), kSide);
	}
}

void TopBar::paintSandPhoto(QPainter &p, float64 opened) {
	constexpr auto kLeave = 0.2;
	constexpr auto kArrive = 0.74;
	const auto shown = _progress.current();
	p.save();
	if (_roundEdges) {
		auto path = QPainterPath();
		const auto radius = st::boxRadius;
		path.addRoundedRect(
			rect() + QMargins{ 0, 0, 0, radius + 1 },
			radius,
			radius);
		p.setClipPath(path);
	}
	if (opened < 1.) {
		p.setOpacity(shown);
		Ui::Sand::PaintCrumble(p, _sandPhoto, sandCircle(), rect(), opened);
		if (opened < kLeave) {
			p.setOpacity(shown * (1. - opened / kLeave));
			paintUserpic(p, sandCircle());
		}
	}
	if (opened > kArrive && !_sandPhoto.isNull()) {
		auto hq = PainterHighQualityEnabler(p);
		p.setOpacity(shown * (opened - kArrive) / (1. - kArrive));
		const auto size = std::max(width(), height());
		const auto to = QRect(
			(width() - size) / 2,
			(height() - size) / 2,
			size,
			size);
		const auto side = std::min(_sandPhoto.width(), _sandPhoto.height());
		p.drawImage(to, _sandPhoto, QRect(
			(_sandPhoto.width() - side) / 2,
			(_sandPhoto.height() - side) / 2,
			side,
			side));
	}
	// The name and the buttons stay readable on any photo.
	auto shade = QLinearGradient(0, 0, 0, height());
	shade.setColorAt(0., anim::with_alpha(Ui::Sand::Bg(), 0.43));
	shade.setColorAt(0.22, anim::with_alpha(Ui::Sand::Bg(), 0.));
	shade.setColorAt(0.45, anim::with_alpha(Ui::Sand::Bg(), 0.08));
	shade.setColorAt(0.72, anim::with_alpha(Ui::Sand::Bg(), 0.69));
	shade.setColorAt(1., anim::with_alpha(Ui::Sand::Bg(), 1.));
	p.setOpacity(shown * opened);
	p.fillRect(rect(), shade);
	p.restore();
}

QRect TopBar::sandCircle() const {
''', 1)
        text = text.replace('				openPhoto();\n			}\n		}\n	}, _userpicButton->lifetime());\n', '				sandToggle();\n			}\n		}\n	}, _userpicButton->lifetime());\n')
        text = text.replace('const auto hasLeftButton = _peer->userpicPhotoId() || _hasStories;', 'const auto hasLeftButton = !_topicIconView || _hasStories;')
        text = text.replace('''		paintPinnedToTopGifts(p, clipBounds, geometry);
	}

	if (clipBounds.intersects(geometry)) {
''', '''		if (!_sandOpen && !_sandOpenAnimation.animating()) {
			paintPinnedToTopGifts(p, clipBounds, geometry);
		}
	}

	const auto opened = sandOpened();
	if (!_topicIconView && !_savedMessages && opened < 0.5) {
		Ui::Sand::PaintOrbit(
			p,
			this,
			sandCircle(),
			(1. - 2. * opened) * _progress.current());
	}
	if (_sandOpen || _sandOpenAnimation.animating()) {
		paintSandPhoto(p, opened);
	} else if (clipBounds.intersects(geometry)) {
''')
        for name in ('Title', 'Status'):
            text = text.replace(f'st::infoProfileTopBar{name}Top,\n', f'st::infoProfileTopBar{name}Top + _sandExtra.current(),\n')
        text = text.replace('		_st.titleWithSubtitlePosition.y(),\n		st::infoProfileTopBarTitleTop', '		_st.titleWithSubtitlePosition.y() - style::ConvertScale(4),\n		st::infoProfileTopBarTitleTop')
        text = text.replace(', _title(this, nameValue(), _st.title)\n', ', _title(this, nameValue(), st::sandProfileTitle)\n')
        text = text.replace('	const auto shadowRaw = _actionsShadow.get();\n', '	if (!buttons.empty()) {\n		buttons.front()->setSandPrimary();\n	}\n	const auto shadowRaw = _actionsShadow.get();\n', 1)
        text = text.replace('	shadowRaw->show();\n	_actions->show();\n', '	shadowRaw->hide();\n	_actions->show();\n')
        text = text.replace('	shadowRaw->stackUnder(_actions.get());\n', '')
        text = text.replace('	const auto menu = _userpicButton->lifetime().make_state<', '	_userpicButton->lower();\n	const auto menu = _userpicButton->lifetime().make_state<', 1)
        return text.replace('''				Ui::EmptyUserpic::ExternalName().isEmpty()
					? _peer->name()
					: _peer->name(),
''', '				_peer->name(),\n')
    change(path, bar)


def settings(S, edit):
    # Wallpapers are always covered by the sand.
    path = S('settings/sections/settings_chat.cpp')
    edit(path,
        ('	BuildCloudThemesSection(builder);\n	BuildChatBackgroundSection(builder);\n', '	BuildCloudThemesSection(builder);\n'),
        ('	AddPeerColorButton(\n		container,\n		controller->uiShow(),\n		controller->session().user(),\n		st::settingsColorButton);\n\n	const auto settings = &Core::App().settings();\n	if (settings->systemDarkMode().has_value()) {', '	const auto settings = &Core::App().settings();\n	if (false && settings->systemDarkMode().has_value()) {'))
    edit(S('window/window_main_menu.cpp'),
        ('	_nightThemeToggle = addAction(\n', '	constexpr auto kSandAlwaysDark = true;\n	if (kSandAlwaysDark) {\n		return;\n	}\n	_nightThemeToggle = addAction(\n'))

    path = S('settings/sections/settings_main.cpp')
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read()
    crlf = '\r\n' in text
    text = text.replace('\r\n', '\n')
    a = text.index('void BuildSandgram(SectionBuilder &builder) {')
    b = text.index('const auto kSandgramMeta = BuildHelper({')
    text = text[:a] + SECTION + text[b:]
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(text.replace('\n', '\r\n') if crlf else text)
    # The size is the first thing in the Sandgram section.
    edit(path,
        ('	builder.addDivider();\n	builder.addSkip();\n\n	builder.add([](const WidgetContext &ctx) {\n		const auto window = &ctx.controller->window();\n', '	builder.add([](const WidgetContext &ctx) {\n		const auto window = &ctx.controller->window();\n'),
        ('		BuildInterfaceScale(builder);\n		BuildPremiumSection(builder);\n', '		BuildPremiumSection(builder);\n'),
        ('	BuildInterfaceScale(builder);\n	BuildPremiumSection(builder);\n', '	BuildPremiumSection(builder);\n'))


def start(S, edit, include):
    """The first screen is black, the theme is only what was chosen."""
    path = S('intro/intro_widget.cpp')
    include(path, 'intro/intro_widget.h')
    edit(path, ('	p.fillRect(e->rect(), st::windowBg);\n', '	p.fillRect(e->rect(), Ui::Sand::Bg());\n'))
    edit(S('intro/intro_step.cpp'),
        ('	auto transparent = st::windowBg->c;\n', '	auto transparent = Ui::Sand::Bg();\n'),
        ('	gradient.setColorAt(1., st::windowBg->c);\n', '	gradient.setColorAt(1., Ui::Sand::Bg());\n'))
    path = S('intro/intro_code_input.cpp')
    include(path, 'intro/intro_code_input.h')
    edit(path, ('	p.fillRect(rect(), st::windowBg);\n', '	p.fillRect(rect(), Ui::Sand::Bg());\n'))
    edit(S('intro/intro.style'),
        ('introCountry: InputField(defaultInputField) {\n', 'introCountry: InputField(defaultInputField) {\n	textBg: transparent;\n'))
    edit(S('settings/settings_intro.cpp'), ('_st.bg', 'st::boxBg'))

    # Telegram follows the dark mode of Windows and refuses other themes.
    edit(S('core/core_settings.cpp'),
        (', _videoQuality({ .height = kInitialVideoQuality }) {\n}\n', ', _videoQuality({ .height = kInitialVideoQuality }) {\n	_systemDarkModeEnabled = false;\n}\n'))
    edit(S('settings/sections/settings_chat.cpp'),
        ('			Window::Theme::ToggleNightModeWithConfirmation(\n				window,\n				[=, path = scheme.path] { ToggleNightMode(path); keep();});\n',
         '			Core::App().settings().setSystemDarkModeEnabled(false);\n			Core::App().saveSettingsDelayed();\n			ToggleNightMode(scheme.path);\n			keep();\n'))

    # The connection circle is inside of the rounded panel.
    edit(S('window/window_connecting_widget.cpp'),
        ('		_widget->moveToLeft(0, anim::interpolate(\n', '		const auto shift = style::ConvertScale(12);\n		_widget->moveToLeft(shift, anim::interpolate(\n'),
        ('			height - _widget->height() - skip,\n', '			height - _widget->height() - skip - shift,\n'))


SECTION = r"""
class SandFigures final : public Ui::RpWidget {
public:
	SandFigures(QWidget *parent, not_null<rpl::variable<int>*> form);

protected:
	int resizeGetHeight(int newWidth) override;

private:
	static constexpr auto kInRow = 4;

	const not_null<rpl::variable<int>*> _form;
	std::vector<not_null<Ui::AbstractButton*>> _tiles;
	Ui::Animations::Simple _change;
	int _was = -1;

};

SandFigures::SandFigures(
	QWidget *parent,
	not_null<rpl::variable<int>*> form)
: RpWidget(parent)
, _form(form)
, _was(form->current()) {
	const auto count = Ui::Sand::FormCount();
	for (auto index = 0; index <= count; ++index) {
		const auto i = (index < count) ? index : Ui::Sand::kTreeForm;
		const auto tile = Ui::CreateChild<Ui::AbstractButton>(this);
		_tiles.push_back(tile);
		tile->setAccessibleName(Ui::Sand::FormName(i));
		tile->setClickedCallback([=] {
			_was = _form->current();
			Ui::Sand::SetForcedForm(i);
			*_form = i;
		});
		tile->paintRequest(
		) | rpl::on_next([=] {
			auto p = QPainter(tile);
			const auto change = _change.value(1.);
			const auto now = (_form->current() == i);
			const auto white = now
				? change
				: (_was == i)
				? (1. - change)
				: 0.;
			const auto usual = tile->isOver()
				? Ui::Sand::Hover()
				: Ui::Sand::Panel();
			Ui::Sand::PaintPanel(
				p,
				tile->rect(),
				anim::color(usual, Ui::Sand::Accent(), white),
				style::ConvertScale(14));
			const auto size = style::ConvertScale(50);
			const auto circle = QRect(
				(tile->width() - size) / 2,
				style::ConvertScale(8),
				size,
				size);
			Ui::Sand::PaintCircle(p, circle, Ui::Sand::Bg());
			Ui::Sand::PaintForm(p, circle, i);
			const auto &font = st::sandTimeFont;
			p.setFont(font);
			p.setPen(anim::color(
				Ui::Sand::Sub(),
				Ui::Sand::OnAccent(),
				white));
			p.drawText(
				QRect(
					0,
					circle.y() + size + style::ConvertScale(5),
					tile->width(),
					font->height),
				font->elided(Ui::Sand::FormName(i), tile->width()),
				style::al_top);
		}, tile->lifetime());
	}
	_form->changes() | rpl::on_next([=] {
		_change.stop();
		_change.start([=] {
			for (const auto &tile : _tiles) {
				tile->update();
			}
		}, 0., 1., 180);
	}, lifetime());
}

int SandFigures::resizeGetHeight(int newWidth) {
	const auto gap = style::ConvertScale(8);
	const auto width = (newWidth - (kInRow - 1) * gap) / kInRow;
	const auto height = style::ConvertScale(82);
	for (auto i = 0; i != int(_tiles.size()); ++i) {
		_tiles[i]->setGeometry(
			(i % kInRow) * (width + gap),
			(i / kInRow) * (height + gap),
			width,
			height);
	}
	const auto rows = (int(_tiles.size()) + kInRow - 1) / kInRow;
	return rows * height + (rows - 1) * gap;
}

void BuildInterfaceScale(SectionBuilder &builder);

void BuildSandgram(SectionBuilder &builder) {
	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word("Interface size", "Размер интерфейса")));
	BuildInterfaceScale(builder);
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word("Background shape", "Фигура на фоне")));
	const auto form = std::make_shared<rpl::variable<int>>(
		Ui::Sand::ForcedForm());
	builder.add([=](const WidgetContext &ctx) {
		auto widget = object_ptr<SandFigures>(ctx.container, form.get());
		widget->lifetime().add([form] {});
		const auto side = style::ConvertScale(12);
		const auto bottom = style::ConvertScale(6);
		return SectionBuilder::WidgetToAdd{
			.widget = std::move(widget),
			.margin = { side, 0, side, bottom },
		};
	});
	const auto automatic = builder.addButton({
		.id = u"sandgram/sand-form"_q,
		.title = rpl::single(Ui::Sand::Word("Own shape for every chat", "Своя фигура у каждого чата")),
		.icon = { &st::menuIconPalette },
		.toggled = form->value() | rpl::map([](int value) {
			return (value < 0);
		}),
		.keywords = { u"sandgram"_q, u"sand"_q, u"background"_q, u"фон"_q },
	});
	if (automatic) {
		automatic->toggledChanges() | rpl::on_next([=](bool on) {
			if (on == (form->current() < 0)) {
				return;
			}
			Ui::Sand::SetForcedForm(on ? -1 : 0);
			*form = Ui::Sand::ForcedForm();
		}, automatic->lifetime());
	}
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word("Sand", "Песок")));
	const auto motion = builder.addButton({
		.id = u"sandgram/interactive-sand"_q,
		.title = rpl::single(Ui::Sand::Word("React to mouse and scroll", "Реакция на мышь и прокрутку")),
		.icon = { &st::menuIconManage },
		.toggled = rpl::single(Ui::Sand::InteractiveSand()),
		.keywords = { u"sandgram"_q, u"mouse"_q, u"scroll"_q },
	});
	if (motion) {
		motion->toggledValue() | rpl::on_next([](bool on) {
			Ui::Sand::SetInteractiveSand(on);
		}, motion->lifetime());
	}
	const auto sparks = builder.addButton({
		.id = u"sandgram/typing-sparks"_q,
		.title = rpl::single(Ui::Sand::Word("Sparks while typing", "Искры при наборе текста")),
		.icon = { &st::menuIconEdit },
		.toggled = rpl::single(Ui::Sand::TypingSparks()),
		.keywords = { u"sandgram"_q, u"typing"_q, u"sparks"_q },
	});
	if (sparks) {
		sparks->toggledValue() | rpl::on_next([](bool on) {
			Ui::Sand::SetTypingSparks(on);
		}, sparks->lifetime());
	}
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word("Chat list", "Список чатов")));
	const auto lines = builder.addButton({
		.id = u"sandgram/chat-list-view"_q,
		.title = rpl::single(Ui::Sand::Word("Three lines", "Три строки")),
		.icon = { &st::menuIconChatBubble },
		.toggled = rpl::single(Ui::Sand::ThreeLineChatList()),
		.keywords = { u"sandgram"_q, u"chat list"_q, u"lines"_q },
	});
	if (lines) {
		lines->toggledValue() | rpl::on_next([](bool on) {
			Ui::Sand::SetThreeLineChatList(on);
		}, lines->lifetime());
	}
	builder.addSkip();
	builder.addDividerText(rpl::single(Ui::Sand::Word("Sandgram 0.15 by woyd", "Sandgram 0.15, автор woyd")));
}

"""


def own_style(root, S, edit):
    """All own names live in one file, so a new one does not rebuild everything."""
    names, blocks = set(), []
    keep = ('sandAttach', 'sandLayerTitle')
    for path in ('window/window.style', 'dialogs/dialogs.style', 'info/info.style', 'ui/chat/chat.style'):
        full = S(path)
        with open(full, encoding='utf-8', newline='') as f:
            text = f.read()
        crlf = '\r\n' in text
        text = text.replace('\r\n', '\n')
        def take(m):
            if m.group(1) in keep:
                return m.group(0)
            names.add(m.group(1))
            blocks.append(m.group(0))
            return ''
        text = re.sub(r'(?m)^(sand\w+): (?:[^\n{]*;\n|[^\n]*\{\n(?:.*\n)*?\}\n)', take, text)
        with open(full, 'w', encoding='utf-8', newline='') as f:
            f.write(text.replace('\n', '\r\n') if crlf else text)
    head = '''/*
Sandgram: own sizes and buttons.
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
using "ui/basic.style";
using "ui/widgets/widgets.style";
using "ui/layers/layers.style";
using "dialogs/dialogs.style";
using "info/info.style";

sandProfileExtra: 150px;
sandProfileTitle: FlatLabel(infoTopBarTitle) {
	maxHeight: 30px;
	style: TextStyle(defaultTextStyle) {
		font: font(21px bold);
	}
}
'''
    with open(S('ui/effects/sand.style'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(head + ''.join(blocks))
    names |= {'sandProfileExtra', 'sandProfileTitle'}
    edit(os.path.join(root, 'cmake', 'td_ui.cmake'), ('    chat_helpers/chat_helpers.style\n', '    chat_helpers/chat_helpers.style\n    ui/effects/sand.style\n'))
    used = re.compile(r'\bst::(' + '|'.join(sorted(names)) + r')\b')
    for folder, _, files in os.walk(os.path.dirname(S('mainwidget.cpp'))):
        for name in files:
            if not name.endswith('.cpp'):
                continue
            full = os.path.join(folder, name)
            with open(full, encoding='utf-8', newline='') as f:
                text = f.read()
            if used.search(text):
                end = '\r\n' if '\r\n' in text else '\n'
                text = re.sub(r'(?m)^(#include "[^"]+"\r?\n)', lambda m: m.group(1) + end + '#include "styles/style_sand.h"' + end, text, count=1)
                with open(full, 'w', encoding='utf-8', newline='') as f:
                    f.write(text)
