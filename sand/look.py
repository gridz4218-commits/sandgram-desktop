"""The 0.05 look: a tall capsule of folders, white chosen chat, header in the middle, soft bubbles."""
import os, re, sys

# Thin line icons, 24 by 24.
ICONS = {
    'all': '<path d="M9.5 4C5.9 4 3 6.4 3 9.4c0 1.7.9 3.1 2.300 4.100 0 .8-.4 1.600-1 2.200 1.300-.1 2.500-.5 3.300-1.100"/><path d="M14.5 9c-3.300 0-6 2.200-6 5s2.700 5 6 5c.7 0 1.400-.1 2-.3.9.7 2 1.100 3.300 1.200-.6-.6-1-1.400-1.100-2.200 1.100-.9 1.800-2.200 1.800-3.700 0-2.800-2.700-5-6-5z"/>',
    'person': '<circle cx="12" cy="8.3" r="3.8"/><path d="M4.8 19.5c.7-3.600 3.600-5.500 7.200-5.500s6.500 1.900 7.200 5.500"/>',
    'group': '<circle cx="9" cy="9" r="3.2"/><path d="M3 18.5c.5-3 2.900-4.700 6-4.700s5.500 1.700 6 4.700M15.5 6.200a3 3 0 0 1 0 5.700M17.5 14.300c1.900.6 3.100 2 3.500 4.200"/>',
    'channel': '<path d="M4 10v4c0 .8.7 1.500 1.500 1.500H8l8.500 4V4.500L8 8.500H5.500C4.700 8.500 4 9.200 4 10zM8 15.500l1 4M19.500 9.500c.7 1.500.7 3.500 0 5"/>',
    'bot': '<rect x="4.5" y="8" width="15" height="11" rx="4"/><path d="M12 8V4.500M9.300 12.800v1.200M14.700 12.800v1.200"/>',
    'sliders': '<path d="M4 7h9M18 7h2M4 12h3M12 12h8M4 17h8M17 17h3"/><circle cx="15.5" cy="7" r="2.2"/><circle cx="9.5" cy="12" r="2.2"/><circle cx="14.5" cy="17" r="2.2"/>',
    'find': '<circle cx="10.8" cy="10.8" r="6.3"/><path d="M15.5 15.5L20 20"/>',
    'pen': '<path d="M5 19l.9-4L16 4.900a2.100 2.100 0 0 1 3 3L8.900 18 5 19z"/>',
    'plus': '<path d="M12 5v14M5 12h14"/>',
    'call': '<path d="M6.600 3.800L9 3.500l1.600 4-1.900 1.500c1 2.300 2.800 4.200 5.200 5.300l1.600-2 4 1.800-.3 2.500c-.2 1.700-1.700 2.800-3.300 2.600C9.600 18.400 5 13.700 4 7.200c-.2-1.700.9-3.200 2.600-3.400z"/>',
    'video': '<rect x="3" y="6.5" width="12" height="11" rx="3"/><path d="M15 11l5.500-3v8L15 13"/>',
    'more': '<circle cx="5.5" cy="12" r="1.2"/><circle cx="12" cy="12" r="1.2"/><circle cx="18.5" cy="12" r="1.2"/>',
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

    folder = os.path.join(root, 'Resources', 'icons', 'sand')
    os.makedirs(folder, exist_ok=True)
    for name, body in ICONS.items():
        with open(os.path.join(folder, name + '.svg'), 'w', encoding='utf-8', newline='\n') as f:
            f.write('<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24" fill="none" stroke="#FFFFFF" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round">' + body + '</svg>\n')

    def restyle(path, name, icon, size=24):
        """Replaces the picture of an icon in the styles, the colour stays."""
        change(path, lambda text: re.sub(
            r'(?m)^(' + name + r': icon \{\{ ")[^"]+(")',
            lambda m: f'{m.group(1)}sand/{icon}-{size}x{size}{m.group(2)}', text))

    # Styles.
    for name, icon in (('All', 'all'), ('Private', 'person'), ('Groups', 'group'), ('Channels', 'channel'), ('Bots', 'bot')):
        restyle(S('ui/filter_icons.style'), f'folders{name}(?:Active)?', icon)
    edit(S('window/window.style'),
        ('windowFiltersWidth: 72px;', '''windowFiltersWidth: 94px;
sandRailLeft: 16px;
sandRailTop: 6px;
sandRailBottom: 16px;
sandRailWidth: 62px;
sandRailPadding: 6px;
sandRailCircle: 50px;'''),
        ('windowFiltersButtonIconsOnly: SideBarButton(windowFiltersButton) {\n	iconPosition: point(-1px, -1px);\n	minHeight: 54px;',
         'windowFiltersButtonIconsOnly: SideBarButton(windowFiltersButton) {\n	iconPosition: point(-1px, -1px);\n	minHeight: 57px;'),
        ('	icon: icon {{ "dialogs/dialogs_menu", sideBarIconFg }};\n	iconPosition: point(-1px, -1px);\n	minHeight: 54px;',
         '	icon: icon {{ "sand/sliders-24x24", sideBarIconFg }};\n	iconPosition: point(-1px, -1px);\n	minHeight: 57px;'),
        ('columnMinimalWidthLeft: 260px;', 'columnMinimalWidthLeft: 300px;'),
        ('windowDefaultWidth: 800px;', 'windowDefaultWidth: 1100px;'),
        ('windowBigDefaultWidth: 1024px;', 'windowBigDefaultWidth: 1240px;'))
    edit(S('core/core_settings.h'), ('kDefaultDialogsWidthRatio = 5. / 14;', 'kDefaultDialogsWidthRatio = 0.3;'))
    edit(S('dialogs/dialogs.style'),
        ('dialogsUnreadFont: font(12px bold);\ndialogsUnreadHeight: 19px;\ndialogsUnreadPadding: 5px;',
         '''dialogsUnreadFont: font(13px semibold);
dialogsUnreadHeight: 22px;
dialogsUnreadPadding: 6px;

sandNameStyle: TextStyle(semiboldTextStyle) {
	font: font(16px semibold);
}
sandTitleFont: font(32px bold);
sandTitleHeight: 62px;
sandTitleLeft: 18px;
sandTitleTop: 12px;'''),
        ('dialogsTextFont: normalFont;\ndialogsTextStyle: defaultTextStyle;',
         'dialogsTextFont: font(14px);\ndialogsTextStyle: TextStyle(defaultTextStyle) {\n	font: dialogsTextFont;\n}'),
        ('dialogsRowHeight: 62px;', 'dialogsRowHeight: 77px;'),
        ('	photoSize: 46px;                     // == st::defaultDialogRow.photoSize\n	photoPosition: point(10px, 8px);     // == st::defaultDialogRow.padding left/top (10,8)\n	namePosition: point(68px, 10px);     // == st::defaultDialogRow.nameLeft / nameTop\n	statusPosition: point(68px, 34px);',
         '	photoSize: 56px;\n	photoPosition: point(16px, 10px);\n	namePosition: point(85px, 15px);\n	statusPosition: point(85px, 40px);'),
        ('	height: 72px;\n	textTop: 30px;\n	tagTop: 52px;', '	height: 88px;\n	nameTop: 10px;\n	textTop: 34px;\n	tagTop: 60px;'),
        ('	height: 80px;\n	textTop: 32px;\n	topicsSkip: 8px;', '	height: 88px;\n	nameTop: 10px;\n	textTop: 34px;\n	topicsSkip: 8px;'),
        ('	height: 96px;\n	tagTop: 77px;', '	height: 108px;\n	tagTop: 86px;'),
        ('dialogsOnlineBadgeStroke: 2px;\ndialogsOnlineBadgeSize: 10px;', 'dialogsOnlineBadgeStroke: 3px;\ndialogsOnlineBadgeSize: 12px;'),
        ('	textMargins: margins(12px, 8px, 30px, 5px);\n\n	placeholderFg: placeholderFg;',
         '	textMargins: margins(16px, 10px, 30px, 6px);\n\n	placeholderFg: placeholderFg;'),
        ('	placeholderFont: normalFont;\n\n	borderFg: filterInputInactiveBg;\n	borderFgActive: windowBgRipple;',
         '	placeholderFont: font(14px);\n\n	borderFg: filterInputInactiveBg;\n	borderFgActive: filterInputActiveBg;'),
        ('	borderRadius: 18px;\n	borderDenominator: 2;\n\n	style: defaultTextStyle;\n\n	heightMin: 35px;',
         '	borderRadius: 20px;\n	borderDenominator: 2;\n\n	style: dialogsTextStyle;\n\n	heightMin: 40px;'),
        ('dialogsCancelSearch: CrossButton {\n	width: 35px;\n	height: 35px;', 'dialogsCancelSearch: CrossButton {\n	width: 40px;\n	height: 40px;'),
        ('	cross: CrossAnimation {\n		size: 35px;\n		skip: 12px;', '	cross: CrossAnimation {\n		size: 40px;\n		skip: 14px;'),
        ('dialogsCalendar: IconButton {\n', '''sandCompose: IconButton(dialogsMenuToggle) {
	icon: icon {{ "sand/pen-20x20", windowBoldFg }};
	iconOver: icon {{ "sand/pen-20x20", windowBoldFg }};
}
dialogsCalendar: IconButton {
'''))
    edit(S('info/info.style'),
        ('topBarHeight: 54px;', '''topBarHeight: 54px;
sandTopBarHeight: 100px;
sandTopBarPhoto: 64px;
sandTopBarTop: 6px;
sandTopBarStep: 49px;
sandTopBarRight: 14px;
sandTopBarPill: 29px;
sandTopBarNameStyle: TextStyle(semiboldTextStyle) {
	font: font(14px semibold);
}'''),
        ('topBarCloseChoose: IconButton(topBarSearch) {', '''sandTopBarSearch: IconButton(topBarSearch) {
	icon: icon {{ "sand/find-20x20", windowBoldFg }};
	iconOver: icon {{ "sand/find-20x20", windowBoldFg }};
	iconPosition: point(10px, 17px);
}
sandTopBarCall: IconButton(sandTopBarSearch) {
	icon: icon {{ "sand/call-20x20", windowBoldFg }};
	iconOver: icon {{ "sand/call-20x20", windowBoldFg }};
}
sandTopBarVideo: IconButton(sandTopBarSearch) {
	icon: icon {{ "sand/video-20x20", windowBoldFg }};
	iconOver: icon {{ "sand/video-20x20", windowBoldFg }};
}
sandTopBarMenu: IconButton(sandTopBarSearch) {
	icon: icon {{ "sand/more-20x20", windowBoldFg }};
	iconOver: icon {{ "sand/more-20x20", windowBoldFg }};
}
topBarCloseChoose: IconButton(topBarSearch) {'''))
    edit(S('ui/chat/chat.style'),
        ('msgPadding: margins(11px, 8px, 11px, 8px);', 'msgPadding: margins(16px, 10px, 16px, 10px);\nsandTimeHeight: 26px;\nsandTimeFont: font(12px);'),
        ('msgMargin: margins(16px, 6px, 56px, 2px);', 'msgMargin: margins(20px, 9px, 56px, 3px);'),
        ('bubbleRadiusSmall: roundRadiusLarge;\nbubbleRadiusLarge: 16px;', 'bubbleRadiusSmall: 7px;\nbubbleRadiusLarge: 21px;'),
        ('historyPhotoLeft: 14px;', 'historyPhotoLeft: 18px;'),
        ('historyPaddingBottom: 8px;', 'historyPaddingBottom: 26px;'))
    edit(S('chat_helpers/chat_helpers.style'),
        ('historyTextStyle: TextStyle(defaultTextStyle) {\n', 'historyTextStyle: TextStyle(defaultTextStyle) {\n	font: font(16px);\n'),
        ('	placeholderFont: normalFont;\n	placeholderShift: -50px;\n	border: 0px;\n	borderActive: 0px;\n	duration: 100;\n}\nhistoryComposeFieldMaxHeight',
         '	placeholderFont: font(16px);\n	placeholderShift: -50px;\n	border: 0px;\n	borderActive: 0px;\n	duration: 100;\n}\nhistoryComposeFieldMaxHeight'),
        ('historyAttach: IconButton(defaultIconButton) {\n	width: 44px;\n	height: 46px;', 'historyAttach: IconButton(defaultIconButton) {\n	width: 44px;\n	height: 48px;'),
        ('	rippleAreaPosition: point(2px, 3px);\n	rippleAreaSize: 40px;\n	ripple: defaultRippleAnimationBgOver;\n}\n\nhistoryMessagesTTL',
         '''	rippleAreaPosition: point(2px, 4px);
	rippleAreaSize: 40px;
	ripple: defaultRippleAnimationBgOver;
}
sandAttach: IconButton(historyAttach) {
	width: 48px;
	icon: icon {{ "sand/plus-24x24", windowBoldFg }};
	iconOver: icon {{ "sand/plus-24x24", windowBoldFg }};
	rippleAreaPosition: point(0px, 0px);
	rippleAreaSize: 48px;
}

historyMessagesTTL'''),
        ('historySendSize: size(44px, 46px);', 'historySendSize: size(46px, 48px);'),
        ('	sendIconPosition: point(10px, 11px);\n	inner: IconButton(historyAttach) {\n		icon: historySendIcon;',
         '	sendIconPosition: point(11px, 12px);\n	inner: IconButton(historyAttach) {\n		width: 46px;\n		icon: historySendIcon;'),
        ('historyComposeButton: FlatButton {\n	color: windowActiveTextFg;\n	overColor: windowActiveTextFg;\n\n	bgColor: historyComposeButtonBg;\n	overBgColor: historyComposeButtonBgOver;\n\n	width: -32px;\n	height: 46px;\n\n	textTop: 14px;',
         'historyComposeButton: FlatButton {\n	color: windowActiveTextFg;\n	overColor: windowActiveTextFg;\n\n	bgColor: historyComposeButtonBg;\n	overBgColor: historyComposeButtonBgOver;\n\n	width: -32px;\n	height: 48px;\n\n	textTop: 15px;'))

    # Folders: only round icons, the chosen one is white.
    path = lib('widgets/side_bar_button.cpp')
    edit(path, ('#include "ui/widgets/side_bar_button.h"\n', '#include "ui/widgets/side_bar_button.h"\n\n#include "styles/palette.h"\n'),
        ('void SideBarButton::paintEvent(QPaintEvent *e) {\n	auto p = QPainter(this);\n	const auto clip = e->rect();\n',
        '''void SideBarButton::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	const auto clip = e->rect();
	if (!_showText && !testAttribute(Qt::WA_OpaquePaintEvent)) {
		const auto size = std::min(width(), style::ConvertScale(50));
		const auto circle = QRect(
			(width() - size) / 2,
			(height() - size) / 2,
			size,
			size);
		{
			auto hq = PainterHighQualityEnabler(p);
			p.setPen(Qt::NoPen);
			if (_active) {
				p.setBrush(st::activeButtonBg);
				p.drawEllipse(circle);
			} else if (isOver() || isDown()) {
				p.setBrush(st::sideBarBgActive);
				p.drawEllipse(circle);
			}
		}
		if (_lock.locked) {
			p.setOpacity(kPremiumLockedOpacity);
		}
		paintIcon(p, QPoint(iconLeft(), iconTop()), width());
		if (_iconCacheBadgeWidth && !_active) {
			auto hq = PainterHighQualityEnabler(p);
			const auto dot = style::ConvertScale(9);
			const auto ring = style::ConvertScale(5) / 2.;
			const auto skip = style::ConvertScale(10);
			const auto rect = QRectF(
				circle.x() + circle.width() - skip - dot,
				circle.y() + skip,
				dot,
				dot);
			p.setBrush((isOver() || isDown())
				? st::sideBarBgActive->c
				: st::sideBarBg->c);
			p.drawEllipse(rect.marginsAdded({ ring, ring, ring, ring }));
			p.setBrush(_badgeMuted
				? st::windowSubTextFg->c
				: st::activeButtonBg->c);
			p.drawEllipse(rect);
		}
		return;
	}
'''))
    path = S('window/window_filters_menu.h')
    edit(path,
        ('#include "ui/widgets/side_bar_button.h"\n', '#include "ui/abstract_button.h"\n#include "ui/userpic_view.h"\n#include "ui/widgets/side_bar_button.h"\n'),
        ('	Ui::SideBarButton _menu;\n', '	Ui::SideBarButton _menu;\n	Ui::AbstractButton _sandMe;\n	Ui::PeerUserpicView _sandMeView;\n	int _sandOthers = 0;\n'),
        ('	void setupMainMenuIcon();\n', '	void setupMainMenuIcon();\n	void setupSandMe();\n'))
    path = S('window/window_filters_menu.cpp')
    include(path, 'window/window_filters_menu.h', 'data/data_changes.h', 'data/data_peer.h')
    edit(path,
        (', _menu(&_outer, TextWithEntities(), st::windowFiltersMainMenu)\n', ', _menu(&_outer, TextWithEntities(), st::windowFiltersMainMenu)\n, _sandMe(&_outer)\n'),
        ('	setupMainMenuIcon();\n	_menu.setIsMenuButton(true);\n	_menu.setAccessibleName(tr::lng_main_menu(tr::now));\n',
         '	setupMainMenuIcon();\n	setupSandMe();\n	_menu.setShowText(false);\n	_menu.setAttribute(Qt::WA_OpaquePaintEvent, false);\n	_menu.setAccessibleName(tr::lng_menu_settings(tr::now));\n'),
        ('''		p.setPen(Qt::NoPen);
		p.setBrush(st::windowFiltersButton.textBg);
		p.drawRect(clip);
''', '''		p.fillRect(clip, Ui::Sand::Bg());
		Ui::Sand::PaintRail(p, QRect(
			st::sandRailLeft,
			st::sandRailTop,
			st::sandRailWidth,
			_outer.height() - st::sandRailTop - st::sandRailBottom));
'''),
        ('''		_menu.resizeToWidth(width);
		_menu.move(0, 0);
		_scroll.setGeometry(
			{ 0, _menu.height(), width, height - _menu.height() });
		_container->resizeToWidth(width);
''', '''		const auto circle = st::sandRailCircle;
		const auto left = st::sandRailLeft + st::sandRailPadding;
		const auto bottom = height - st::sandRailBottom - st::sandRailPadding;
		_menu.resizeToWidth(circle);
		_sandMe.setGeometry(left, bottom - circle, circle, circle);
		const auto menuTop = _sandMe.y() - _menu.height();
		_menu.move(left, menuTop);
		const auto top = st::sandRailTop
			+ st::sandRailPadding
			- (st::windowFiltersButtonIconsOnly.minHeight - circle) / 2;
		_scroll.setGeometry(
			{ left, top, circle, std::max(menuTop - top, 0) });
		_container->resizeToWidth(circle);
'''),
        ('	_menu.setClickedCallback([=] {\n		_session->widget()->showMainMenu();\n	});\n', '	_menu.setClickedCallback([=] {\n		_session->showSettings();\n	});\n'),
        ('''		_setup = prepareButton(
			_container,
			-1,
			{ TextWithEntities{ tr::lng_filters_setup(tr::now) } },
			Ui::FilterIcon::Edit);
		if (_favorite) {
''', '''		if (_favorite) {
'''),
        ('''		const auto icon = !state.count
			? nullptr
			: !state.allMuted
			? &st::windowFiltersMainMenuUnread
			: &st::windowFiltersMainMenuUnreadMuted;
		_menu.setIconOverride(icon, icon);
	}, _outer.lifetime());
}
''', '''		_sandOthers = state.count;
		_sandMe.update();
	}, _outer.lifetime());
}

void FiltersMenu::setupSandMe() {
	const auto user = _session->session().user();
	_sandMe.setAccessibleName(tr::lng_main_menu(tr::now));
	_sandMe.setClickedCallback([=] {
		_session->widget()->showMainMenu();
	});
	_sandMe.paintRequest(
	) | rpl::on_next([=] {
		auto p = QPainter(&_sandMe);
		user->paintUserpicLeft(
			p,
			_sandMeView,
			0,
			0,
			_sandMe.width(),
			_sandMe.width());
		if (_sandOthers > 0) {
			// Something new in another account.
			const auto dot = style::ConvertScale(13);
			const auto left = _sandMe.width() - dot;
			Ui::Sand::PaintCircle(
				p,
				QRect(left, 0, dot, dot),
				Ui::Sand::Rail());
			const auto ring = style::ConvertScale(2);
			Ui::Sand::PaintCircle(
				p,
				QRect(left, 0, dot, dot).marginsRemoved(
					{ ring, ring, ring, ring }),
				Ui::Sand::Accent());
		}
	}, _sandMe.lifetime());
	rpl::merge(
		_session->session().downloaderTaskFinished(),
		_session->session().changes().peerUpdates(
			user,
			Data::PeerUpdate::Flag::Photo | Data::PeerUpdate::Flag::Name
		) | rpl::to_empty
	) | rpl::on_next([=] {
		_sandMe.update();
	}, _sandMe.lifetime());
}
'''),
        ('	if (!filters->has() || _ignoreRefresh) {\n		return;\n	}\n', '	if (_ignoreRefresh) {\n		return;\n	}\n'),
        ('	_reorder->cancel();\n	_reorder->finishReordering();\n\n	_reorder->clearPinnedIntervals();\n',
         '''	if (filters->has()) {
		_setup = nullptr;
	} else if (!_setup) {
		_setup = prepareButton(
			_container,
			-1,
			{ TextWithEntities{ tr::lng_filters_setup(tr::now) } },
			Ui::FilterIcon::Edit);
	}
	_reorder->cancel();
	_reorder->finishReordering();

	_reorder->clearPinnedIntervals();
'''),
        ('	_container->resizeToWidth(_outer.width());\n', '	_container->resizeToWidth(st::sandRailCircle);\n'),
        ('''	_list->setAccessibleName(tr::lng_filters_title(tr::now));
	_setup = prepareButton(
		_container,
		-1,
		{ TextWithEntities{ tr::lng_filters_setup(tr::now) } },
		Ui::FilterIcon::Edit);
''', '	_list->setAccessibleName(tr::lng_filters_title(tr::now));\n'),
        ('			_container->count() - 1,\n', '			_container->count() - (_setup ? 1 : 0),\n'),
        ('	return Ui::VerticalChatsFiltersTabsMode(\n		Core::App().settings().chatFiltersTabsMode());\n', '	return Ui::ChatsFiltersTabsMode::IconsOnly;\n'),
        ('	const auto raw = button.get();\n	const auto nameText = id\n', '	const auto raw = button.get();\n	raw->setAttribute(Qt::WA_OpaquePaintEvent, false);\n	const auto nameText = id\n'))
    # The capsule is always there, even without own folders.
    edit(S('window/window_controller.cpp'),
        ('	if (_sessionController->session().settings().dialogsFiltersEnabled()\n		&& _sessionController->enoughSpaceForFilters()\n', '	if (_sessionController->enoughSpaceForFilters()\n'))
    edit(S('window/window_session_controller.cpp'),
        ('''		} else {
			content()->toggleFiltersMenu(false);
			toggleFiltersMenu(false);
		}
''', '''		} else {
			content()->toggleFiltersMenu(false);
			toggleFiltersMenu(enoughSpaceForFilters()
				&& !Core::App().settings().chatFiltersHorizontal());
		}
'''))

    # The chats list: a big title, a round pen button, white chosen chat.
    path = S('dialogs/dialogs_widget.h')
    edit(path,
        ('	object_ptr<Ui::IconButton> _savedMessages;\n', '	object_ptr<Ui::IconButton> _savedMessages;\n	object_ptr<Ui::IconButton> _sandCompose;\n	int _sandTitle = 0;\n'),
        ('	void updateControlsGeometry();\n', '	void updateControlsGeometry();\n	void paintSandTitle(QPainter &p);\n'))
    path = S('dialogs/dialogs_widget.cpp')
    edit(path,
        ('#include "ui/effects/sand.h"\n', '#include "ui/effects/sand.h"\n#include "boxes/contacts_box.h"\n#include "ui/effects/sand_words.h"\n'),
        (', _savedMessages(_searchControls, st::dialogsMenuToggle)\n', ', _savedMessages(_searchControls, st::dialogsMenuToggle)\n, _sandCompose(this, st::sandCompose)\n'),
        ('	_savedMessages->setVisible(_layout != Layout::Child);\n', '''	_savedMessages->hide();
	_sandCompose->setAccessibleName(tr::lng_menu_contacts(tr::now));
	_sandCompose->setClickedCallback([=] {
		controller->show(PrepareContactsBox(controller));
	});
	_sandCompose->hide();
	controller->activeChatsFilter(
	) | rpl::on_next([=] {
		update(0, 0, width(), st::sandTitleHeight);
	}, lifetime());
'''),
        ('	auto filterAreaTop = 0;\n', ''),
        ('	auto filterLeft = (controller()->filtersWidth()\n', '''	const auto sandTitleShown = (_layout == Layout::Main)
		&& !_subsectionTopBar;
	_sandTitle = sandTitleShown
		? int(st::sandTitleHeight * (1. - narrowRatio))
		: 0;
	const auto filterAreaTop = _sandTitle;
	_sandCompose->setVisible(_sandTitle == st::sandTitleHeight
		&& !_showAnimation);
	_sandCompose->moveToRight(
		st::sandTitleLeft,
		st::sandTitleTop);

	auto filterLeft = (controller()->filtersWidth()
'''),
        ('	_searchControls->hide();\n	if (_subsectionTopBar) {\n		_subsectionTopBar->hide();\n', '	_searchControls->hide();\n	_sandCompose->hide();\n	if (_subsectionTopBar) {\n		_subsectionTopBar->hide();\n'),
        ('	if (_moreChatsBar) {\n		_moreChatsBar->show();\n	}\n', '	_sandCompose->setVisible(!_subsectionTopBar\n		&& (_sandTitle == st::sandTitleHeight));\n	if (_moreChatsBar) {\n		_moreChatsBar->show();\n	}\n'),
        ('	const auto savedReserve = (_layout != Layout::Child)\n		? (_savedMessages->width() + st::dialogsFilterPadding.x())\n		: 0;\n', '	const auto savedReserve = 0;\n'),
        ('	_savedMessages->setVisible((_layout != Layout::Child) && (narrowRatio < 0.5));\n', ''),
        ('			{ storiesLeft, filterTop + added },\n', '			{ storiesLeft, filterAreaTop + filterTop + added },\n'),
        ('		p.fillRect(above.intersected(r), bg);\n', '		p.fillRect(above.intersected(r), bg);\n		paintSandTitle(p);\n'),
        ('void Widget::paintEvent(QPaintEvent *e) {\n', '''void Widget::paintSandTitle(QPainter &p) {
	if (_sandTitle < st::sandTitleHeight) {
		return;
	}
	auto text = SandWords::Chats();
	if (const auto id = controller()->activeChatsFilterCurrent()) {
		const auto &list = session().data().chatsFilters().list();
		const auto i = ranges::find(list, id, &Data::ChatFilter::id);
		if (i != end(list) && !i->title().text.text.isEmpty()) {
			text = i->title().text.text;
		}
	}
	const auto &font = st::sandTitleFont;
	const auto left = st::sandTitleLeft;
	p.setFont(font);
	p.setPen(st::windowBoldFg);
	p.drawText(
		left,
		(st::sandTitleTop
			+ (_sandCompose->height() - font->height) / 2
			+ font->ascent),
		font->elided(text, _sandCompose->x() - 2 * left));
	Ui::Sand::PaintCircle(p, _sandCompose->geometry());
}

void Widget::paintEvent(QPaintEvent *e) {
'''))
    with open(S('ui/effects/sand_words.h'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('''/*
Sandgram: a few own words of the interface.
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include "ui/effects/sand.h"

namespace SandWords {

[[nodiscard]] inline QString Chats() {
	return Ui::Sand::Word("Chats", "\\xD0\\xA7\\xD0\\xB0\\xD1\\x82\\xD1\\x8B");
}
[[nodiscard]] inline QString Read() {
	return Ui::Sand::Word("Read", "''' + esc('Прочитано') + '''");
}
[[nodiscard]] inline QString Sent() {
	return Ui::Sand::Word("Delivered", "''' + esc('Доставлено') + '''");
}
[[nodiscard]] inline QString Sending() {
	return Ui::Sand::Word("Sending...", "''' + esc('Отправляется...') + '''");
}
[[nodiscard]] inline QString Today() {
	return Ui::Sand::Word("Today", "''' + esc('Сегодня') + '''");
}
[[nodiscard]] inline QString Yesterday() {
	return Ui::Sand::Word("Yesterday", "''' + esc('Вчера') + '''");
}

} // namespace SandWords
''')
    for name in ('dialogs/dialogs_entry.cpp', 'dialogs/dialogs_row.cpp', 'dialogs/dialogs_inner_widget.cpp'):
        change(S(name), lambda text: text.replace('			st::semiboldTextStyle,\n', '			st::sandNameStyle,\n', 1))
    change(S('dialogs/ui/dialogs_layout.cpp'), lambda text: text.replace(
        '		namewidth,\n		st::semiboldFont->height);', '		namewidth,\n		st::sandNameStyle.font->height);'))

    # The header of a chat: the photo and the name in the middle, round buttons.
    path = S('history/view/history_view_top_bar_widget.h')
    edit(path,
        ('#include "ui/unread_badge.h"\n', '#include "ui/unread_badge.h"\n#include "ui/userpic_view.h"\n'),
        ('	Ui::Text::String _title;\n', '''	[[nodiscard]] bool sandBig() const;
	[[nodiscard]] int barHeight() const;
	void paintSandBar(QPainter &p);
	void paintSandButtons(QPainter &p);

	Ui::PeerUserpicView _sandUserpic;
	int _sandBadge = 0;
	Ui::Text::String _title;
'''),
        ('	object_ptr<Ui::IconButton> _groupCall;\n', '	object_ptr<Ui::IconButton> _groupCall;\n	object_ptr<Ui::IconButton> _sandVideo;\n'))
    path = S('history/view/history_view_top_bar_widget.cpp')
    include(path, 'history/view/history_view_top_bar_widget.h', 'ui/empty_userpic.h')
    change(path, lambda text: text
        .replace('st::topBarHeight', 'barHeight()')
        .replace('st::topBarMenuPosition.y()', '(st::topBarMenuPosition.y()\n						+ (sandBig()\n							? (st::sandTopBarTop + (st::sandTopBarPhoto - st::topBarHeight) / 2)\n							: 0))'))
    edit(path,
        (', _call(this, st::topBarCall)\n, _groupCall(this, st::topBarGroupCall)\n, _search(this, st::topBarSearch)\n',
         ', _call(this, st::sandTopBarCall)\n, _groupCall(this, st::topBarGroupCall)\n, _sandVideo(this, st::sandTopBarVideo)\n, _search(this, st::sandTopBarSearch)\n'),
        (', _menuToggle(this, st::topBarMenuToggle)\n', ', _menuToggle(this, st::sandTopBarMenu)\n'),
        ('	setAttribute(Qt::WA_OpaquePaintEvent);\n', '''	_sandVideo->setAccessibleName(tr::lng_call_start_video(tr::now));
	_sandVideo->setClickedCallback([=] {
		call({ .video = true, .isConfirmed = true });
	});
	controller->session().downloaderTaskFinished(
	) | rpl::filter([=] {
		return Ui::PeerUserpicLoading(_sandUserpic);
	}) | rpl::on_next([=] {
		update();
	}, lifetime());
'''),
        ('		UpdateFlag::HasCalls\n		| UpdateFlag::OnlineStatus\n', '		UpdateFlag::HasCalls\n		| UpdateFlag::Photo\n		| UpdateFlag::OnlineStatus\n'),
        ('				& (UpdateFlag::Name\n					| UpdateFlag::BarSettings\n', '				& (UpdateFlag::Name\n					| UpdateFlag::Photo\n					| UpdateFlag::BarSettings\n'),
        ('		setAttribute(Qt::WA_OpaquePaintEvent, !_animatingMode);\n', ''),
        ('	p.fillRect(QRect(0, 0, width(), barHeight()), st::topBarBg);\n', '''	if (!sandBig()) {
		p.fillRect(QRect(0, 0, width(), barHeight()), st::dialogsBg);
	} else {
		p.fillRect(QRect(0, 0, width(), barHeight()), Ui::Sand::Bg());
		paintSandButtons(p);
	}
'''),
        ('''		paintTopBar(p);
	}
}
''', '''		if (sandBig() && !_chooseForReportReason) {
			paintSandBar(p);
		} else {
			paintTopBar(p);
		}
	}
}

bool TopBarWidget::sandBig() const {
	return (_activeChat.section != Section::ChatsList);
}

int TopBarWidget::barHeight() const {
	return sandBig() ? st::sandTopBarHeight : st::topBarHeight;
}

void TopBarWidget::paintSandButtons(QPainter &p) {
	const auto circle = [&](QWidget *button) {
		if (!button->isHidden()) {
			Ui::Sand::PaintCircle(p, QRect(
				button->x(),
				button->y() + st::topBarSearch.rippleAreaPosition.y(),
				st::topBarSearch.rippleAreaSize,
				st::topBarSearch.rippleAreaSize));
		}
	};
	circle(_menuToggle.data());
	circle(_search.data());
	circle(_sandVideo.data());
	circle(_call.data());
	circle(_groupCall.data());
}

void TopBarWidget::paintSandBar(QPainter &p) {
	if (!_activeChat.key) {
		return;
	}
	const auto now = crl::now();
	const auto topic = _activeChat.key.topic();
	const auto owning = _activeChat.key.owningHistory();
	const auto peer = owning ? owning->peer.get() : nullptr;
	const auto namePeer = titleNamePeer();
	const auto sublist = (_activeChat.section == Section::SavedSublist);
	const auto simple = (_activeChat.section == Section::Scheduled)
		? ((peer && peer->isSelf())
			? tr::lng_reminder_messages(tr::now)
			: tr::lng_scheduled_messages(tr::now))
		: (_activeChat.section == Section::Pinned)
		? _customTitleText
		: (_activeChat.section == Section::WelcomeMessages)
		? tr::lng_welcome_messages_title(tr::now)
		: topic
		? topic->title()
		: (_activeChat.section == Section::Replies)
		? tr::lng_manage_discussion_group(tr::now)
		: (sublist || !peer)
		? QString()
		: peer->isSelf()
		? tr::lng_saved_messages(tr::now)
		: peer->isRepliesChat()
		? tr::lng_replies_messages(tr::now)
		: peer->isVerifyCodes()
		? tr::lng_verification_codes(tr::now)
		: QString();
	const auto photoPeer = namePeer ? namePeer : peer;

	// The photo in the middle with a ring of sand, the name is below.
	const auto size = st::sandTopBarPhoto;
	const auto center = width() / 2;
	const auto photo = QRect(
		center - size / 2,
		st::sandTopBarTop,
		size,
		size);
	const auto connecting = bool(_connecting);
	const auto withStatus = ((_activeChat.section == Section::History)
		|| (_activeChat.section == Section::Replies)
		|| sublist)
		&& !(peer && peer->isSelf() && !sublist);
	const auto person = photoPeer ? photoPeer->asUser() : nullptr;
	const auto online = person
		&& withStatus
		&& !connecting
		&& !person->isBot()
		&& Data::IsUserOnline(person, base::unixtime::now());
	if (_sandOnline != online) {
		const auto first = !_sandOnline.has_value();
		_sandOnline = online;
		if (first) {
			_sandLeft.stop();
		} else {
			Ui::Sand::WakeRing(this);
			_sandLeft.start(
				[=] { update(); },
				online ? 1. : 0.,
				online ? 0. : 1.,
				online ? 500 : 1300);
		}
	}
	Ui::Sand::PaintRing(
		p,
		this,
		photo,
		_sandLeft.value(online ? 0. : 1.));
	if (photoPeer && photoPeer->isSelf()) {
		Ui::EmptyUserpic::PaintSavedMessages(
			p,
			photo.x(),
			photo.y(),
			width(),
			size);
	} else if (photoPeer) {
		photoPeer->userpicPaintingPeer()->paintUserpicLeft(
			p,
			_sandUserpic,
			photo.x(),
			photo.y(),
			width(),
			size);
	}
	const auto &font = st::sandTopBarNameStyle.font;
	const auto useTitle = simple.isEmpty() && namePeer;
	if (useTitle && (_titleNameVersion < namePeer->nameVersion())) {
		_titleNameVersion = namePeer->nameVersion();
		_title.setText(
			st::sandTopBarNameStyle,
			TopBarNameText(namePeer, _activeChat),
			Ui::NameTextOptions());
	}
	const auto available = std::max(
		width() - 2 * style::ConvertScale(20),
		style::ConvertScale(40));
	const auto natural = useTitle
		? (_title.maxWidth() + _sandBadge)
		: font->width(simple);
	const auto nameWidth = std::min(natural, available);
	const auto nameLeft = center - nameWidth / 2;
	const auto nameTop = photo.y() + size + style::ConvertScale(7);
	const auto half = std::max(nameWidth, size) / 2 + style::ConvertScale(10);
	const auto capsule = QRect(
		center - half,
		photo.y(),
		2 * half,
		barHeight() - photo.y());
	if (_sandCapsule != capsule) {
		_sandCapsule = capsule;
		crl::on_main(this, [=] { updateMembersShowArea(); });
	}
	if (useTitle) {
		const auto history = _activeChat.key.history();
		const auto badge = _titleBadge.drawGetWidth(p, {
			.peer = namePeer,
			.rectForName = QRect(
				nameLeft,
				nameTop,
				nameWidth,
				font->height),
			.nameWidth = _title.maxWidth(),
			.outerWidth = width(),
			.verified = &st::dialogsVerifiedIcon,
			.premium = &st::dialogsPremiumIcon.icon,
			.scam = &st::attentionButtonFg,
			.direct = &st::windowSubTextFg,
			.premiumFg = &st::dialogsVerifiedIconBg,
			.customEmojiRepaint = [=] { update(); },
			.now = now,
			.bothVerifyAndStatus = true,
			.paused = _controller->isGifPausedAtLeastFor(
				Window::GifPauseReason::Any),
			.spam = (history
				&& (history->peer == namePeer)
				&& namePeer->isSpamMarked()),
		});
		if (_sandBadge != badge) {
			_sandBadge = badge;
			crl::on_main(this, [=] { update(); });
		}
		p.setPen(st::windowBoldFg);
		_title.draw(p, {
			.position = { nameLeft, nameTop },
			.availableWidth = std::max(nameWidth - badge, 1),
			.elisionLines = 1,
		});
	} else {
		p.setPen(st::windowBoldFg);
		p.setFont(font);
		p.drawText(
			nameLeft,
			nameTop + font->ascent,
			font->elided(simple, nameWidth));
	}
	if (!withStatus) {
		return;
	}
	const auto &tinyFont = st::dialogsTextFont;
	const auto custom = sublist || (_activeChat.section == Section::Replies);
	const auto acting = _sendAction && _sendAction->sandWidth();
	const auto statusWidth = std::min(connecting
		? (st::topBarConnectingPosition.x()
			+ st::topBarConnectingAnimation.size.width()
			+ st::topBarConnectingSkip
			+ tinyFont->width(tr::lng_status_connecting(tr::now)))
		: acting
		? _sendAction->sandWidth()
		: custom
		? tinyFont->width(_customTitleText)
		: _titlePeerText.maxWidth(), available);
	const auto left = center - statusWidth / 2;
	const auto top = nameTop + font->height + style::ConvertScale(1);
	p.setFont(tinyFont);
	if (!paintConnectingState(p, left, top, width())
		&& !paintSendAction(
			p,
			left,
			top,
			available,
			width(),
			st::historyStatusFgTyping,
			now)) {
		paintStatus(p, left, top, available, width());
	}
}
'''),
        ('	int membersTextLeft = _leftTaken;\n', '''	if (sandBig()) {
		return _sandCapsule;
	}
	int membersTextLeft = _leftTaken;
'''),
        ('	_activeChat = activeChat;\n	_titlePeerText.clear();\n', '	_activeChat = activeChat;\n	_sandUserpic = {};\n	_sandBadge = 0;\n	_titlePeerText.clear();\n'),
        ('''				const auto skip = st::topBarArrowPadding.bottom();
				update(
					_leftTaken,
					barHeight() - skip - st::dialogsTextFont->height,
					seen->animation.width(),
					st::dialogsTextFont->height);
''', '				update();\n'),
        ('		: (_controller->adaptive().isOneColumn() || !_primaryWindow);\n	_info->setVisible(', '		: (!sandBig()\n			&& (_controller->adaptive().isOneColumn() || !_primaryWindow));\n	_info->setVisible('),
        ('''	const auto otherButtonsTop = std::max(selectedButtonsTop, searchFieldTop)
		+ barHeight();
	const auto backButtonTop = selectedButtonsTop + barHeight();
''', '''	const auto sandShift = sandBig()
		? (st::sandTopBarTop + (st::sandTopBarPhoto - st::topBarHeight) / 2)
		: 0;
	const auto otherButtonsTop = std::max(selectedButtonsTop, searchFieldTop)
		+ barHeight()
		+ sandShift;
	const auto backButtonTop = selectedButtonsTop + barHeight() + sandShift;
'''),
        ('	_rightTaken = 0;\n	if (rootChatsListBar()', '''	_sandVideo->setVisible(sandBig() && !_call->isHidden());
	if (sandBig()) {
		_infoToggle->hide();
		_rightTaken = st::sandTopBarRight;
		const auto put = [&](not_null<Ui::IconButton*> button) {
			if (!button->isHidden()) {
				button->moveToRight(_rightTaken, otherButtonsTop);
				_rightTaken += st::sandTopBarStep;
			}
		};
		put(_menuToggle.data());
		put(_search.data());
		put(_groupCall.data());

		// Calls are on the left, the photo in the middle is never covered.
		auto left = _back->isHidden()
			? st::sandTopBarRight
			: (_back->x() + _back->width());
		const auto till = (width() - st::sandTopBarPhoto) / 2
			- style::ConvertScale(4);
		const auto putLeft = [&](not_null<Ui::IconButton*> button) {
			if (button->isHidden()) {
				return;
			} else if (left + button->width() > till) {
				button->hide();
				return;
			}
			button->moveToLeft(left, otherButtonsTop);
			left += st::sandTopBarStep;
		};
		putLeft(_call.data());
		putLeft(_sandVideo.data());
		updateMembersShowArea();
		update();
		return;
	}

	_rightTaken = 0;
	if (rootChatsListBar()'''))

    # Messages: round bubbles, the time stands between them.
    path = S('history/view/history_view_element.h')
    edit(path,
        ('	[[nodiscard]] bool hidesBottomInfo() const;\n', '	[[nodiscard]] bool hidesBottomInfo() const;\n	[[nodiscard]] bool sandHidesInfo() const;\n	[[nodiscard]] bool sandTimeShown() const {\n		return _sandTime;\n	}\n'),
        ('	int _y = 0;\n', '	int _y = 0;\n	bool _sandTime = false;\n'))
    path = S('history/view/history_view_element.cpp')
    include(path, 'history/view/history_view_element.h')
    edit(path,
        ('''		|| (data()->isFakeHistoryItem()
			&& context() == Context::MediaEditor);
}
''', '''		|| (data()->isFakeHistoryItem()
			&& context() == Context::MediaEditor)
		|| sandHidesInfo();
}

bool Element::sandHidesInfo() const {
	const auto item = data();
	return (_context == Context::History)
		&& (item->isRegular() || item->isSending())
		&& !item->hasFailed()
		&& !item->isPost()
		&& !item->isSponsored()
		&& !item->isScheduled()
		&& !item->isEphemeral()
		&& !item->effectId()
		&& !item->starsPaid()
		&& !item->Has<HistoryMessageViews>()
		&& !item->Has<HistoryMessageEdited>()
		&& !item->Has<HistoryMessageSigned>();
}
'''),
        ('''				|| (previous->dateTime().date() != dateTime().date());
		}
		return true;
	}());
}
''', '''				|| (previous->dateTime().date() != dateTime().date());
		}
		return true;
	}());

	const auto time = [&] {
		const auto item = data();
		if (_context != Context::History
			|| Has<DateBadge>()
			|| isHidden()
			|| item->isEmpty()
			|| item->isService()
			|| item->isSponsored()
			|| item->isPost()) {
			return false;
		}
		const auto previous = previousDisplayedInBlocks();
		return previous
			&& (std::abs(previous->data()->date() - item->date()) >= 900);
	}();
	if (_sandTime != time) {
		_sandTime = time;
		setPendingResize();
	}
}
'''),
        ('''	p.fillRect(
		0,
		y,
		w,
		height() - marginTop() - st::lineWidth,
		st->historyUnreadBarBg());
	p.fillRect(
		0,
		bottom - st::lineWidth,
		w,
		st::lineWidth,
		st->historyUnreadBarBorder());
''', ''),
        ('''	const auto skip = st::historyUnreadBarHeight
		- 2 * st::lineWidth
		- st::historyUnreadBarFont->height;
	p.drawText(
''', '''	const auto skip = st::historyUnreadBarHeight
		- 2 * st::lineWidth
		- st::historyUnreadBarFont->height;
	const auto pillPadding = st::msgServicePadding.left();
	::Ui::Sand::PaintPill(p, QRect(
		(w - width) / 2 - pillPadding,
		y,
		width + 2 * pillPadding,
		bottom - y));
	p.setFont(st::historyUnreadBarFont);
	p.setPen(st->historyUnreadBarFg());
	p.drawText(
'''))
    path = S('history/view/history_view_message.h')
    edit(path, ('	BottomInfo _bottomInfo;\n', '	BottomInfo _bottomInfo;\n	bool _sandHidden = false;\n'))
    path = S('history/view/history_view_message.cpp')
    include(path, 'history/view/history_view_message.h')
    edit(path,
        ('''			result += st::msgMargin.top();
		}
	}
	result += displayedDateHeight();
''', '''			result += st::msgMargin.top();
		}
		if (sandTimeShown()) {
			result += st::sandTimeHeight;
		}
	}
	result += displayedDateHeight();
'''),
        ('''		service->paint(p, context, g, delegate()->elementChatMode());
	}

	if (isHidden()) {
		return;
	}
''', '''		service->paint(p, context, g, delegate()->elementChatMode());
	}

	if (isHidden()) {
		return;
	}
	const auto sandTimeText = [&] {
		return QLocale().toString(dateTime().time(), QLocale::ShortFormat);
	};
	if (sandTimeShown()) {
		const auto text = sandTimeText();
		const auto area = QRect(
			0,
			marginTop() - st::msgMargin.top() - st::sandTimeHeight,
			width(),
			st::sandTimeHeight);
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
	}
'''),
        ('''		ensureSummarizeButton();
		if (const auto size = rightActionSize(); size || _summarize) {
			const auto rightActionWidth = size
''', '''		ensureSummarizeButton();
		if (sandHidesInfo()
			&& (Element::Moused() == this)
			&& !selectionTranslation
			&& !rightActionSize()
			&& !_summarize) {
			const auto text = sandTimeText();
			const auto textWidth = st::sandTimeFont->width(text);
			const auto skip = st::msgPadding.top();
			const auto timeLeft = hasRightLayout()
				? (g.left() - skip - textWidth)
				: (g.left() + g.width() + skip);
			if (timeLeft > 0 && timeLeft + textWidth < width()) {
				const auto side = st::sandTimeFont->height / 2;
				const auto pill = QRect(
					hasRightLayout() ? (timeLeft - side) : timeLeft,
					(g.top()
						+ (g.height() - st::sandTimeFont->height * 3 / 2) / 2),
					textWidth + st::sandTimeFont->height,
					st::sandTimeFont->height * 3 / 2);
				Ui::Sand::PaintPill(p, pill);
				p.setFont(st::sandTimeFont);
				p.setPen(Ui::Sand::Sub());
				p.drawText(pill, Qt::AlignCenter, text);
			}
		}
		if (const auto size = rightActionSize(); size || _summarize) {
			const auto rightActionWidth = size
'''),
        ('	const auto wasInfo = _bottomInfo.currentSize();\n	_bottomInfo.update(BottomInfoDataFromMessage(this), width());\n	return (_bottomInfo.currentSize() != wasInfo);\n',
         '	const auto wasInfo = _bottomInfo.currentSize();\n	const auto wasHidden = std::exchange(_sandHidden, hidesBottomInfo());\n	_bottomInfo.update(BottomInfoDataFromMessage(this), width());\n	return (_bottomInfo.currentSize() != wasInfo)\n		|| (wasHidden != _sandHidden);\n'),
        ('''		.topLeft = (smallTop && !right) ? Corner::Small : Corner::Large,
		.topRight = (smallTop && right) ? Corner::Small : Corner::Large,
		.bottomLeft = ((smallBottom && !right)
			? Corner::Small
			: (!skipTail && !right)
			? Corner::Tail
			: Corner::Large),
		.bottomRight = ((smallBottom && right)
			? Corner::Small
			: (!skipTail && right)
			? Corner::Tail
			: Corner::Large),
''', '''		.topLeft = Corner::Large,
		.topRight = Corner::Large,
		.bottomLeft = (!skipTail && !right) ? Corner::Small : Corner::Large,
		.bottomRight = (!skipTail && right) ? Corner::Small : Corner::Large,
'''))
    change(path, lambda text: re.sub(
        r'\n\tconst auto smallTop = [^;]+;', '', text, count=1))

    path = S('history/history_inner_widget.cpp')
    include(path, 'history/history_inner_widget.h', 'ui/effects/sand_words.h')
    edit(path, ('''				if (const auto date = view->Get<HistoryView::DateBadge>()) {
					date->paint(p, context.st, dateY, _contentWidth, _isChatWide);
''', '''				if (dateInPlace && !view->data()->isService()) {
					// The day and the time of the first message.
					const auto day = view->dateTime().date();
					const auto today = QDate::currentDate();
					const auto name = (day == today)
						? SandWords::Today()
						: (day.addDays(1) == today)
						? SandWords::Yesterday()
						: langDayOfMonthFull(day);
					const auto time = QLocale().toString(
						view->dateTime().time(),
						QLocale::ShortFormat);
					const auto text = name + ' ' + time;
					const auto area = QRect(
						0,
						dateY + st::msgServiceMargin.top(),
						_contentWidth,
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
					date->paint(p, context.st, dateY, _contentWidth, _isChatWide);
'''),
        ('	_replyButtonManager->paint(p, context);\n	_reactionsManager->paint(p, context);\n}\n', '''	if (_history->loadedAtBottom()
		&& !_history->blocks.empty()
		&& !_history->peer->isSelf()) {
		const auto view = _history->blocks.back()->messages.back().get();
		const auto item = view->data();
		const auto top = height() - _historyMarginBottom;
		if (item->out()
			&& !item->isService()
			&& view->hasRightLayout()
			&& view->hidesBottomInfo()
			&& (clip.top() + clip.height() > top)) {
			const auto text = item->isSending()
				? SandWords::Sending()
				: item->unread(_history)
				? SandWords::Sent()
				: SandWords::Read();
			p.setFont(st::sandTimeFont);
			p.setPen(Ui::Sand::Sub());
			p.drawText(
				QRect(
					0,
					top,
					width() - st::msgMargin.left() - st::msgPadding.top() / 2,
					st::sandTimeFont->height),
				Qt::AlignRight | Qt::AlignTop,
				text);
		}
	}

	_replyButtonManager->paint(p, context);
	_reactionsManager->paint(p, context);
}
'''))
    # Own messages are always on the right.
    edit(S('window/window_adaptive.cpp'),
        ('	) | rpl::map(rpl::mappers::_1 && rpl::mappers::_2);\n}\n\n} // namespace Window', '	) | rpl::map([](bool, bool) { return false; });\n}\n\n} // namespace Window'))

    # The field: a round plus on the left of it.
    edit(S('history/history_widget.cpp'), (', _attachToggle(this, st::historyAttach)\n', ', _attachToggle(this, st::sandAttach)\n'))
    path = S('history/view/controls/history_view_compose_search.cpp')
    change(path, lambda text: text
        .replace('		const auto height = st::topBarHeight;\n', '		const auto height = st::sandTopBarHeight;\n')
        .replace('	const auto height = st::topBarHeight\n', '	const auto height = st::sandTopBarHeight\n')
        .replace('parent->setGeometry(0, st::topBarHeight, width, height);', 'parent->setGeometry(0, st::sandTopBarHeight, width, height);'))
    edit(S('history/view/history_view_chat_section.cpp'),
        ('	_topBar->move(Ui::Sand::Gap(), Ui::Sand::Gap());\n	_topBar->resizeToWidth(width() - 2 * Ui::Sand::Gap());\n', '	_topBar->move(0, 0);\n	_topBar->resizeToWidth(width());\n'),
        ('	_topBar->resizeToWidth(contentWidth - 2 * gap);\n', '	_topBar->resizeToWidth(contentWidth);\n	Ui::Sand::Fade(_scroll.get());\n'))


def esc(text):
    return ''.join(f'\\x{b:02X}' if b > 127 else chr(b) for b in text.encode())
