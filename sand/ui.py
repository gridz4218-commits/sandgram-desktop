"""Floating rounded panels, sand userpics and the white round send button."""
import os, re, sys


def apply(root, S, edit):
    lib = os.path.join(root, 'lib_ui', 'ui')

    def body(path, start, change):
        """Changes the text of one function, from its first line to the closing brace."""
        with open(path, encoding='utf-8', newline='') as f:
            text = f.read()
        crlf = '\r\n' in text
        text = text.replace('\r\n', '\n')
        if text.count(start) != 1:
            sys.exit(f'Not found once in {path}: {start!r}')
        a = text.index(start)
        b = text.index('\n}\n', a) + 3
        new = change(text[a:b])
        if new == text[a:b]:
            sys.exit(f'Nothing changed in {path}: {start!r}')
        text = text[:a] + new + text[b:]
        with open(path, 'w', encoding='utf-8', newline='') as f:
            f.write(text.replace('\n', '\r\n') if crlf else text)

    def swap(*pairs):
        def change(text):
            for old, new in pairs:
                if old not in text:
                    sys.exit(f'Not found in function: {old[:70]!r}')
                text = text.replace(old, new)
            return text
        return change

    def include(path, own):
        edit(path, (f'#include "{own}"\n', f'#include "{own}"\n\n#include "ui/effects/sand.h"\n'))

    # The window: black, with the chats list as a rounded panel.
    path = S('mainwidget.h')
    edit(path, ('	const base::unique_qptr<Ui::PlainShadow> _sideShadow;\n',
        '	const base::unique_qptr<Ui::PlainShadow> _sideShadow;\n	QWidget *_sandFrame = nullptr;\n'))
    path = S('mainwidget.cpp')
    include(path, 'mainwidget.h')
    edit(path,
        ('	if (_dialogs) {\n		setupConnectingWidget();\n',
         '	if (_dialogs) {\n		_sandFrame = Ui::Sand::CreateFrame(this);\n		setupConnectingWidget();\n'),
        ('		_dialogs->raiseWithTooltip();\n	}\n',
         '		_dialogs->raiseWithTooltip();\n	}\n	if (_sandFrame) {\n		_sandFrame->raise();\n	}\n'),
        ('			_dialogs->setGeometryToLeft(0, 0, dialogsWidth, height());\n		}\n		if (_firstSection) {\n			_firstSection->setGeometryToLeft(0, 0, dialogsWidth, height());\n		}\n',
         '''			const auto gap = Ui::Sand::Gap();
			const auto panel = QRect(
				gap,
				gap,
				dialogsWidth - gap,
				height() - 2 * gap);
			_dialogs->setGeometryToLeft(panel);
			if (_firstSection) {
				_firstSection->setGeometryToLeft(panel);
			}
			if (_sandFrame) {
				_sandFrame->setGeometry(panel);
			}
		}
'''),
        ('				st::lineWidth,\n				shadowHeight);\n		}\n		if (_thirdShadow) {',
         '				0,\n				shadowHeight);\n		}\n		if (_thirdShadow) {'),
        ('''		auto p = QPainter(this);
		_showAnimation->paintContents(p);
	}
}
''', '''		auto p = QPainter(this);
		_showAnimation->paintContents(p);
	} else {
		QPainter(this).fillRect(e->rect(), Qt::black);
	}
}
'''))
    body(path, 'void MainWidget::updateControlsGeometry() {', swap(
        ('	refreshResizeAreas();\n', '	if (_sandFrame) {\n		_sandFrame->setVisible(!isOneColumn() && !_showAnimation);\n	}\n	refreshResizeAreas();\n')))
    body(path, 'void MainWidget::hideAll() {', swap(
        ('	_history->hide();\n', '	if (_sandFrame) {\n		_sandFrame->hide();\n	}\n	_history->hide();\n')))
    body(path, 'void MainWidget::showAll() {', lambda t: t[:-2] + '	if (_sandFrame) {\n		_sandFrame->setVisible(!isOneColumn());\n	}\n}\n')
    wide = '(st::columnMinimalWidthLeft + Ui::Sand::Gap())'
    edit(path,
        ('auto minimalNormalWidth = st::columnMinimalWidthLeft\n', f'auto minimalNormalWidth = {wide}\n'),
        ('layout.dialogsWidth = st::columnMinimalWidthLeft;', f'layout.dialogsWidth = {wide};'))
    path = S('window/window_session_controller.cpp')
    include(path, 'window/window_session_controller.h')
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read()
    code = re.sub(r'(?m)^(?!\s*//)(.*)st::columnMinimalWidthLeft', lambda m: m.group(1) + wide, text)
    if code.count(wide) < 6:
        sys.exit('Column widths were not found')
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(code)
    edit(path, ('	return st::defaultDialogRow.padding.left()\n', '	return Ui::Sand::Gap()\n		+ st::defaultDialogRow.padding.left()\n'))

    # The chats list: folders in a pill, rounded rows.
    edit(S('core/core_settings.h'), ('_chatFiltersHorizontal = false;', '_chatFiltersHorizontal = true;'))
    edit(S('core/core_settings.cpp'), ('	_chatFiltersHorizontal = false;\n', '	_chatFiltersHorizontal = true;\n'))
    edit(S('dialogs/dialogs_loading_skeleton.cpp'),
        ('	if (session->api().initialDialogs().current() == Stage::FirstPage) {\n',
         '	if (session->api().initialDialogs().current() == Stage::FirstPage\n		|| !qEnvironmentVariableIsEmpty("SANDGRAM_DEMO")) {\n'))
    path = S('dialogs/dialogs_widget.cpp')
    edit(path,
        ('CreateChild<Ui::PlainShadow>(raw);\n		shadow->show();\n', 'CreateChild<Ui::PlainShadow>(raw);\n		shadow->hide();\n'),
        ('		_chatFilters->resizeToWidth(barw);', '		_chatFilters->resizeToWidth(barw - 2 * Ui::Sand::Gap());'),
        ('			_chatFilters->move(0, chatFiltersTop);', '			_chatFilters->move(Ui::Sand::Gap(), chatFiltersTop);'),
        ('				? (_chatFilters->height() * (1. - narrowRatio))\n',
         '				? ((_chatFilters->height()\n					+ (_chatFilters->height() ? Ui::Sand::Gap() : 0))\n					* (1. - narrowRatio))\n'),
        ('				QPoint(0, skip - _chatFilters->height()));',
         '				QPoint(\n					Ui::Sand::Gap(),\n					skip - _chatFilters->height() - Ui::Sand::Gap()));'),
        ('''		p.fillRect(above.intersected(r), bg);
''', '''		p.fillRect(above.intersected(r), bg);
		if (_chatFilters
			&& !_chatFilters->isHidden()
			&& _chatFilters->height() > 0
			&& _chatFilters->geometry().bottom() < _scroll->y()) {
			Ui::Sand::PaintPill(p, _chatFilters->geometry());
		}
'''))
    path = S('ui/widgets/chat_filters_tabs_slider.cpp')
    include(path, 'ui/widgets/chat_filters_tabs_slider.h')
    def tabs(text):
        text = text.replace('	const auto now = crl::now();\n', '''	const auto now = crl::now();
	if (activeIndex >= 0 && range.width > 0) {
		const auto add = _st.strictSkip / 2;
		const auto skip = 3 * st::lineWidth;
		const auto shift = (activeIndex < int(_sections.size()))
			? _sections[activeIndex].horizontalShift
			: 0;
		Ui::Sand::PaintSelected(p, myrtlrect(
			range.left + shift - add,
			skip,
			range.width + 2 * add,
			height() - 2 * skip), true);
	}
''', 1)
        a = text.index('		if (section.ripple) {')
        b = text.index('		const auto labelLeft', a)
        text = text[:a] + '		if (section.ripple) {\n			section.ripple.reset();\n		}\n' + text[b:]
        a = text.index('	if (_st.barSnapToLabel) {')
        return text[:a] + '}\n'
    body(path, 'void ChatsFiltersTabs::paintEvent(QPaintEvent *e) {', tabs)
    edit(path, ('	auto activeHorizontalShift = 0;\n', ''),
        ('		if (index == activeIndex) {\n			activeHorizontalShift = horizontalShift;\n		}\n', ''))
    edit(S('dialogs/dialogs.style'),
        ('	height: dialogsRowHeight;\n	padding: margins(10px, 8px, 10px, 8px);\n	photoSize: 46px;\n	nameLeft: 68px;\n	nameTop: 10px;\n	textLeft: 68px;\n',
         '	height: dialogsRowHeight;\n	padding: margins(14px, 8px, 16px, 8px);\n	photoSize: 46px;\n	nameLeft: 72px;\n	nameTop: 10px;\n	textLeft: 72px;\n'),
        ('dialogsSearchTabs: SettingsSlider(defaultSettingsSlider) {\n	padding: 9px;\n	height: 33px;',
         'dialogsSearchTabs: SettingsSlider(defaultSettingsSlider) {\n	padding: 12px;\n	height: 34px;'),
        ('	strictSkip: 18px;\n	labelTop: 7px;', '	strictSkip: 24px;\n	labelTop: 8px;'))
    path = S('dialogs/ui/dialogs_layout.cpp')
    edit(path, ('	p.fillRect(geometry, bg);\n	if (!(flags & Flag::TopicJumpRipple)) {\n',
        '''	const auto rounded = context.active || context.selected;
	if (rounded) {
		p.fillRect(geometry, context.currentBg);
		::Ui::Sand::PaintRow(p, geometry, QBrush(bg).color());
	} else {
		p.fillRect(geometry, bg);
	}
	if (!(flags & Flag::TopicJumpRipple)) {
		p.save();
		::Ui::Sand::ClipRow(p, geometry);
'''),
        ('		row->paintRipple(p, 0, 0, context.width, &ripple->c);\n	}\n\n	if (flags & Flag::SavedMessages) {',
         '		row->paintRipple(p, 0, 0, context.width, &ripple->c);\n		p.restore();\n	}\n\n	if (flags & Flag::SavedMessages) {'))

    # The bar above the messages: a floating pill.
    path = S('history/view/history_view_top_bar_widget.cpp')
    include(path, 'history/view/history_view_top_bar_widget.h')
    edit(path,
        ('	setAttribute(Qt::WA_OpaquePaintEvent);\n', ''),
        ('		setAttribute(Qt::WA_OpaquePaintEvent, !_animatingMode);\n', ''),
        ('	p.fillRect(QRect(0, 0, width(), st::topBarHeight), st::topBarBg);\n',
         '''	const auto bar = QRect(0, 0, width(), st::topBarHeight);
	if (rootChatsListBar() || communityChatsListBar()) {
		p.fillRect(bar, st::dialogsBg);
	} else {
		Ui::Sand::PaintPill(p, bar);
	}
'''),
        ('	_rightTaken = 0;\n	if (rootChatsListBar()',
         '	_rightTaken = (rootChatsListBar() || communityChatsListBar())\n		? 0\n		: Ui::Sand::Gap();\n	if (rootChatsListBar()'))

    # Usual chats: the bar, the messages field and the buttons.
    path = S('history/history_widget.cpp')
    body(path, 'void HistoryWidget::moveFieldControls() {', swap(
        ('	auto buttonsBottom = bottom - _attachToggle->height();\n	auto left = st::historySendRight;\n',
         '	const auto gap = Ui::Sand::Gap();\n	bottom -= gap;\n	auto buttonsBottom = bottom - _attachToggle->height();\n	auto left = gap + st::historySendRight;\n'),
        ('	auto right = st::historySendRight;\n', '	auto right = gap + st::historySendRight;\n'),
        ('_voiceRecordBar->moveToLeft(0, ', '_voiceRecordBar->moveToLeft(gap, '),
        ('	_fieldBarCancel->moveToRight(\n		0,\n', '	_fieldBarCancel->moveToRight(\n		gap,\n'),
        ('moveBottomRight(buttonsBottom, width())', 'moveBottomRight(buttonsBottom, width() - gap)'),
        ('	_attachBotsMenu->moveToLeft(\n			0,\n', '	_attachBotsMenu->moveToLeft(\n			gap,\n'),
        ('myrtlrect(\n		0,\n		bottom - _botStart->height(),\n		width(),\n', 'myrtlrect(\n		gap,\n		bottom - _botStart->height(),\n		width() - 2 * gap,\n'),
        ('	if (_sendRestriction) {\n		_sendRestriction->setGeometry(fullWidthButtonRect);\n	}\n',
         '''	const auto round = [&](QWidget *widget) {
		Ui::Sand::RoundWidget(widget, fullWidthButtonRect.height() / 2);
	};
	round(_botStart.data());
	round(_unblock.data());
	round(_joinChannel.data());
	round(_muteUnmute.data());
	round(_reportMessages.data());
	if (_sendRestriction) {
		_sendRestriction->setGeometry(fullWidthButtonRect);
		round(_sendRestriction.get());
	}
	Ui::Sand::RoundWidget(
		_voiceRecordBar.get(),
		st::historySendSize.height() / 2);
''')))
    body(path, 'void HistoryWidget::updateFieldSize() {', swap(
        ('	auto fieldWidth = width()\n', '	const auto gap = Ui::Sand::Gap();\n	auto fieldWidth = width() - 2 * gap\n'),
        ('_fieldDisabled->resize(width(), ', '_fieldDisabled->resize(width() - 2 * gap, ')))
    body(path, 'void HistoryWidget::updateControlsGeometry() {', swap(
        ('	_topBar->resizeToWidth(width);\n	_topBar->moveToLeft(0, 0);\n',
         '	const auto gap = Ui::Sand::Gap();\n	_topBar->resizeToWidth(width - 2 * gap);\n	_topBar->moveToLeft(gap, gap);\n'),
        ('	const auto innerWidth = width - tabsLeftSkip;\n', '	const auto innerWidth = width - tabsLeftSkip - 2 * gap;\n'),
        ('	_voiceRecordBar->resizeToWidth(width);\n', '	_voiceRecordBar->resizeToWidth(width - 2 * gap);\n'),
        ('	_topBars->move(tabsLeftSkip, ', '	_topBars->move(tabsLeftSkip + gap, '),
        ('		scrollAreaTop - _topBars->y() + st::lineWidth);\n',
         '		scrollAreaTop - _topBars->y() + st::lineWidth);\n	Ui::Sand::RoundWidget(_topBars.get(), 2 * gap);\n'),
        ('		width - topShadowLeft - topShadowRight,\n		st::lineWidth);', '		width - topShadowLeft - topShadowRight,\n		0);')))
    body(path, 'void HistoryWidget::updateHistoryGeometry(', swap(
        ('	if (isChoosingTheme()) {\n', '	if (!isChoosingTheme()) {\n		newScrollHeight -= Ui::Sand::Gap();\n	}\n	if (isChoosingTheme()) {\n')))
    body(path, 'int HistoryWidget::computeMaxFieldHeight() const {', swap(
        ('		- _topBar->height()\n', '		- _topBar->height()\n		- 2 * Ui::Sand::Gap()\n')))
    def field(text):
        head = '	p.fillRect(myrtlrect(0, backy, width(), backh), st::historyReplyBg);\n'
        a = text.index(head)
        rest = text[a + len(head):].replace('width()', 'fullWidth').replace('_fieldBarCancel->fullWidth', '_fieldBarCancel->width()')
        rest = re.sub(r'(\w+(?:\.|->))fullWidth', r'\1width()', rest)
        return text[:a] + '''	const auto gap = Ui::Sand::Gap();
	const auto fullWidth = width() - 2 * gap;
	Ui::Sand::PaintPill(
		p,
		myrtlrect(gap, backy, fullWidth, backh),
		st::historySendSize.height() / 2);
	p.translate(gap, 0);
''' + rest
    body(path, 'void HistoryWidget::drawField(QPainter &p, const QRect &rect) {', field)

    # Topics, comments and scheduled messages.
    path = S('history/view/history_view_chat_section.cpp')
    include(path, 'history/view/history_view_chat_section.h')
    edit(path,
        ('	_topBar->move(0, 0);\n	_topBar->resizeToWidth(width());\n',
         '	_topBar->move(Ui::Sand::Gap(), Ui::Sand::Gap());\n	_topBar->resizeToWidth(width() - 2 * Ui::Sand::Gap());\n'),
        ('	_composeControls->resizeToWidth(width());\n	recountChatWidth();\n',
         '	_composeControls->resizeToWidth(width() - 2 * Ui::Sand::Gap());\n	recountChatWidth();\n'),
        ('	_topBar->resizeToWidth(contentWidth);\n	_topBarShadow->resize(contentWidth, st::lineWidth);\n',
         '	const auto gap = Ui::Sand::Gap();\n	_topBar->resizeToWidth(contentWidth - 2 * gap);\n	_topBarShadow->resize(contentWidth, 0);\n'),
        ('			bottom -= _composeControls->heightCurrent();\n', '			bottom -= _composeControls->heightCurrent() + gap;\n'),
        ('	_composeControls->move(0, composeTop);\n', '	_composeControls->move(gap, composeTop);\n'),
        ('''	const auto aboveHeight = _topBar->height();
	const auto bg = e->rect().intersected(
		QRect(0, aboveHeight, width(), height() - aboveHeight));
''', '	const auto bg = e->rect();\n'))
    path = S('history/view/controls/history_view_compose_controls.cpp')
    include(path, 'history/view/controls/history_view_compose_controls.h')
    edit(path,
        ('		p.fillRect(rect(), st::historyComposeAreaBg);\n', ''),
        ('	} else {\n		p.fillRect(clip, _st.bg);\n	}\n', '	} else {\n		Ui::Sand::PaintPill(p, full, _st.attach.height / 2);\n	}\n'))

    # Search inside a chat.
    path = S('history/view/controls/history_view_compose_search.cpp')
    include(path, 'history/view/controls/history_view_compose_search.h')
    edit(path,
        ('	moveToLeft(0, 0);\n', '	moveToLeft(Ui::Sand::Gap(), Ui::Sand::Gap());\n'),
        ('''		auto p = QPainter(this);
		p.fillRect(r, st::dialogsBg);
	}, lifetime());

	_select->''', '''		auto p = QPainter(this);
		Ui::Sand::PaintPill(p, rect(), st::topBarHeight / 2);
	}, lifetime());

	_select->'''),
        ('	resize(parentWidget()->width(), height);', '	resize(parentWidget()->width() - 2 * Ui::Sand::Gap(), height);'),
        ('			geometry.width(),\n			st::lineWidth);', '			geometry.width(),\n			0);'),
        ('		auto p = QPainter(parent);\n		p.fillRect(r, st::dialogsBg);\n', '		auto p = QPainter(parent);\n'),
        ('		resize(r.width(), height);\n		moveToLeft(0, r.height() - height);\n',
         '		const auto gap = Ui::Sand::Gap();\n		resize(r.width() - 2 * gap, height);\n		moveToLeft(gap, r.height() - height - gap);\n'),
        ('''		auto p = QPainter(this);
		p.fillRect(r, st::dialogsBg);
''', '''		auto p = QPainter(this);
		Ui::Sand::PaintPill(p, rect());
'''))

    # The white round send button.
    path = S('ui/controls/send_button.h')
    with open(path, encoding='utf-8') as f:
        text = f.read()
    mark = '	void paintRecord(QPainter &p, bool over);\n'
    if mark not in text:
        sys.exit('SendButton::paintRecord was not found')
    edit(path, (mark, mark + '	[[nodiscard]] bool sandCircle() const;\n'))
    path = S('ui/controls/send_button.cpp')
    include(path, 'ui/controls/send_button.h')
    edit(path,
        ('void SendButton::paintEvent(QPaintEvent *e) {\n	auto p = QPainter(this);\n',
         '''bool SendButton::sandCircle() const {
	const auto type = _state.type;
	return !isDisabled()
		&& !_state.forbidden
		&& !_aiStyle
		&& (_st.sendIconFillPadding <= 0)
		&& _starsToSendText.isEmpty()
		&& (type == Type::Record
			|| type == Type::Round
			|| type == Type::Send
			|| type == Type::Save);
}

void SendButton::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	if (!_grabbingContent && sandCircle()) {
		const auto size = std::min(width(), height()) - style::ConvertScale(8);
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush((isDown() || isOver())
			? st::activeButtonBgOver
			: st::activeButtonBg);
		p.drawEllipse(QRectF(
			(width() - size) / 2.,
			(height() - size) / 2.,
			size,
			size));
	}
'''),
        ('	const auto color = (isDisabled() || !over)\n		? st::historyRecordVoiceFg->c\n		: st::historyRecordVoiceFgOver->c;\n	icon->',
         '	const auto color = sandCircle()\n		? st::activeButtonFg->c\n		: (isDisabled() || !over)\n		? st::historyRecordVoiceFg->c\n		: st::historyRecordVoiceFgOver->c;\n	icon->'),
        ('	const auto color = (isDisabled() || !over)\n		? st::historyRecordVoiceFg->c\n		: st::historyRecordVoiceFgOver->c;\n	const auto toVideo',
         '	const auto color = sandCircle()\n		? st::activeButtonFg->c\n		: (isDisabled() || !over)\n		? st::historyRecordVoiceFg->c\n		: st::historyRecordVoiceFgOver->c;\n	const auto toVideo'),
        ('	saveIcon.paintInCenter(p, rect());\n',
         '	if (sandCircle()) {\n		saveIcon.paintInCenter(p, rect(), st::activeButtonFg->c);\n	} else {\n		saveIcon.paintInCenter(p, rect());\n	}\n'),
        ('	} else {\n		sendIcon.paint(p, _st.sendIconPosition, width());\n',
         '	} else if (sandCircle()) {\n		sendIcon.paint(\n			p,\n			_st.sendIconPosition,\n			width(),\n			st::activeButtonFg->c);\n	} else {\n		sendIcon.paint(p, _st.sendIconPosition, width());\n'))

    # Userpics without a photo are made of sand.
    path = S('ui/empty_userpic.cpp')
    include(path, 'ui/empty_userpic.h')
    edit(path, ('			st::historyPeerUserpicFg);\n	} else {\n		p.setFont(font);\n',
        '			st::historyPeerUserpicFg);\n	} else if (Ui::Sand::PaintUserpic(p, QRect(x, y, size, size), _string)) {\n		return;\n	} else {\n		p.setFont(font);\n'))

    edit(S('intro/intro.style'), ('{{ "intro_qr_plane", activeButtonFg }}', '{{ "intro_qr_plane", windowBoldFg }}'))
