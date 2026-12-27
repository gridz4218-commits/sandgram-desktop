"""Settings rail, grouped hover, preview and translated Sandgram labels."""
import json
import os
from pathlib import Path
import re


def apply(root, S, edit):
    lib = lambda name: os.path.join(root, 'lib_ui', 'ui', name)
    navigation(S, edit)
    appearance(S, edit)
    previews(S, edit)
    rows(S, lib, edit)
    language(S, edit)


def navigation(S, edit):
    edit(S('window/window_filters_menu.cpp'),
        ('#include "ui/effects/sand_menu.h"', '#include "ui/effects/sand_menu.h"\n#include "settings/sections/settings_main.h"'),
        ('		const auto menuTop = bottom;\n		_menu.hide();', '''		const auto menuTop = bottom - _menu.height();
		_menu.setVisible(menuTop >= _sandMe.geometry().bottom() + st::sandRailPadding);'''),
        ('	_menu.setAccessibleName(tr::lng_menu_settings(tr::now));', '	_menu.setAccessibleName(u"Sandgram"_q);'),
        ('	_menu.setClickedCallback([=] {\n		_session->showSettings();', '''	_menu.setClickedCallback([=] {
		_session->showSettings(::Settings::SandgramId());'''))
    edit(S('ui/effects/sand_menu.cpp'),
        ('raw->showSettings(::Settings::SandgramId());', 'raw->showSettings(::Settings::MainId());'))
    # Keep the regular entry as a fallback on windows without a folder rail.
    nav = S('ui/effects/sand_nav.cpp')
    entry = '''	{
		::Settings::SandgramId(),
		&st::menuIconPalette,
		u"Sandgram"_q,
	},
'''
    edit(nav, (entry, ''), ('		Word("Everything else", "Всё остальное"),\n	},\n',
        '		Word("Everything else", "Всё остальное"),\n	},\n' + entry))
    main = S('settings/sections/settings_main.cpp')
    edit(main,
        ('	const auto hidePhone = builder.addButton({', '''	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word(
		"Privacy on this device", "Приватность на этом устройстве")));
	const auto hidePhone = builder.addButton({'''),
        ('		u"Скрывает номер в вашем профиле на этом устройстве. Видимость номера для других людей задаётся в настройках конфиденциальности Telegram."_q));',
         '''		Ui::Sand::Word(
			"Only hides your number on this device. Visibility to others is controlled in Telegram privacy settings.",
			"Скрывает номер только на этом устройстве. Видимость для других задаётся в настройках конфиденциальности Telegram.")));'''),
        ('	if (SandBadges::Admin(builder.session())) {\n		builder.addSkip();\n		builder.addDivider();\n		builder.addSkip();',
         '	if (SandBadges::Admin(builder.session())) {\n		builder.addDivider();'),
        ('	builder.addSkip();\n	builder.addDividerText(rpl::single(Ui::Sand::Word("Sandgram 0.13',
         '	builder.addDividerText(rpl::single(Ui::Sand::Word("Sandgram 0.13'),
        ('	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word("Background shape", "Фигура на фоне")));',
         '''	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word(
		"Appearance and effects", "Оформление и эффекты")));'''))
    # A live sample above the scale controls, without an animation timer.
    edit(main, ('	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word("Interface size", "Размер интерфейса")));',
        '''	builder.add([](const WidgetContext &ctx) {
		auto banner = object_ptr<Ui::RpWidget>(ctx.container);
		const auto raw = banner.data();
		raw->resize(raw->width(), style::ConvertScale(78));
		raw->paintRequest() | rpl::on_next([=](QRect clip) {
			auto p = QPainter(raw);
			p.setClipRect(clip);
			const auto px = [](int n) { return style::ConvertScale(n); };
			const auto area = raw->rect().adjusted(px(12), px(4), -px(12), -px(4));
			Ui::Sand::PaintPanel(p, area, Ui::Sand::Bg(), px(14));
			Ui::Sand::PaintForm(p, QRect(area.right()-px(68), px(9), px(60), px(60)), 2);
			p.setPen(Ui::Sand::Fg());
			auto font = p.font();
			font.setPixelSize(px(20));
			font.setBold(true);
			p.setFont(font);
			p.drawText(area.adjusted(px(18), 0, -px(70), 0),
				Qt::AlignLeft | Qt::AlignVCenter, u"Sandgram"_q);
		}, raw->lifetime());
		return SectionBuilder::WidgetToAdd{ .widget = std::move(banner) };
	});
	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word("Interface size", "Размер интерфейса")));'''))


def previews(S, edit):
    path = S('settings/sections/settings_notifications.cpp')
    src = Path(path).read_text(encoding='utf-8')
    a = src.index('	using ThemePtr =', src.index('NotifyViewCheckboxes SetupNotifyViewOptions('))
    b = src.index('	widget->widthValue(', a)
    c = src.index('		Window::SectionWidget::PaintBackground(', b)
    d = src.index('		view->paint(', c)
    edit(path,
        ('#include "settings/sections/settings_notifications.h"', '#include "settings/sections/settings_notifications.h"\n#include "ui/effects/sand.h"'),
        (src[a:b], ''), (src[c:d], '''		p.save();
		p.fillRect(rect, Ui::Sand::Bg());
		const auto side = widget->height() * 2;
		const auto form = Ui::Sand::ForcedForm();
		p.setOpacity(0.65);
		Ui::Sand::PaintForm(p, QRect(widget->width() - side * 2 / 3,
			(widget->height() - side) / 2, side, side), form < 0 ? 1 : form);
		p.restore();
'''))
    edit(S('info/stories/info_stories_inner_widget.cpp'),
        ('#include "info/stories/info_stories_inner_widget.h"', '#include "info/stories/info_stories_inner_widget.h"\n#include "ui/style/style_core_scale.h"'),
        ('	_top->add(object_ptr<Ui::BoxContentDivider>(_top));\n	_albumsWrap =',
         '''	const auto separator = _top->add(object_ptr<Ui::BoxContentDivider>(
		_top, style::ConvertScale(24)));
	separator->setProperty("sandStories", true);
	_albumsWrap ='''),
        ('	_sandCanAddAlbum = has;', '''	_sandCanAddAlbum = has;
	_albumsWrap->setVisible(!_albums.empty());'''))
    edit(S('info/media/info_media_list_widget.cpp'),
        ('#include "info/media/info_media_list_widget.h"', '#include "info/media/info_media_list_widget.h"\n#include <QtGui/QPainterPath>\n#include "ui/style/style_core_scale.h"\n#include "styles/palette.h"\n#include "ui/effects/sand.h"'),
        ('QMargins ListWidget::padding() const {\n	return st::infoMediaMargin;', '''QMargins ListWidget::padding() const {
	if (_controller->storiesPeer()) {
		return QMargins(0, 0, 0, st::infoMediaMargin.bottom());
	}
	return st::infoMediaMargin;'''),
        ('void ListWidget::paintEvent(QPaintEvent *e) {\n	auto p = QPainter(this);', '''void ListWidget::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	if (_controller->storiesPeer()) {
		p.fillRect(e->rect(), Ui::Sand::Bg());
		auto mask = QPainterPath();
		const auto radius = style::ConvertScale(14);
		mask.addRoundedRect(QRectF(rect()), radius, radius);
		p.setRenderHint(QPainter::Antialiasing);
		p.setClipPath(mask, Qt::IntersectClip);
		p.fillRect(e->rect(), st::windowBg->c);
	}'''))


def rows(S, lib, edit):
    # Keep hover and ripple inside the same contour, independent of dividers.
    edit(lib('widgets/sand_gap.h'),
        ('	if (rect.height() < 2 * radius + 4) {', '	if (rect.height() < 2 * radius + 4 && !widget->property("sandStories").toBool()) {'),
        ('#include <QtWidgets/QWidget>', '#include <QtWidgets/QWidget>\n#include <QtCore/QVariant>'),
        ('	if (below && !SandGapAtEdge(widget, false)) {',
         '	if (below && !widget->property("sandStories").toBool() && !SandGapAtEdge(widget, false)) {'))
    edit(S('settings/settings_builder.cpp'),
        ('		if (button && args.onClick) {', '''		if (button) {
			button->setProperty("sandSettingsRow", true);
		}
		if (button && args.onClick) {'''))
    edit(lib('widgets/buttons.cpp'),
        ('#include "ui/widgets/buttons.h"', '''#include "ui/widgets/buttons.h"
#include "ui/style/style_core_scale.h"
#include "styles/palette.h"
#include <QtGui/QPainterPath>'''),
        ('	paintBg(p, e->rect(), paintOver);\n\n	paintRipple(p, 0, 0);',
         '''	if (property("sandSettingsRow").toBool()) {
		p.fillRect(e->rect(), st::windowBg->c);
		p.save();
		p.setRenderHint(QPainter::Antialiasing);
		const auto pad = style::ConvertScale(6);
		const auto radius = style::ConvertScale(11);
		auto path = QPainterPath();
		path.addRoundedRect(QRectF(rect().adjusted(pad, 1, -pad, -1)), radius, radius);
		if (paintOver) {
			p.fillPath(path, st::windowBgOver->c);
		}
		p.setClipPath(path, Qt::IntersectClip);
		paintRipple(p, 0, 0);
		p.restore();
	} else {
		paintBg(p, e->rect(), paintOver);
		paintRipple(p, 0, 0);
	}'''))


def appearance(S, edit):
    edit(S('settings/sections/settings_main.cpp'),
        ('u"themes"_q, u"appearance"_q, u"stickers"_q', 'u"stickers"_q'))
    edit(S('ui/effects/sand_nav.cpp'),
        ('#include "ui/effects/sand_nav.h"', '#include "ui/effects/sand_nav.h"\n#include "lang/lang_keys.h"'),
        ('Word("Chats and themes", "Чаты и темы")', 'tr::lng_settings_section_chat_settings(tr::now)'))

    chat = S('settings/sections/settings_chat.cpp')
    src = Path(chat).read_text(encoding='utf-8')
    def span(first, after):
        start = src.index(first)
        return src[start:src.index(after, start)]
    edit(chat,
        ('	BuildThemeOptionsSection(builder);\n', ''),
        ('	BuildCloudThemesSection(builder);\n', ''),
        (span('void BuildThemeSettingsSection(', '	builder.add([controller](const WidgetContext'),
         '''void BuildThemeSettingsSection(SectionBuilder &builder) {
	const auto controller = builder.controller();
	builder.addSkip(st::settingsPrivacySkip);
'''),
        (span('	builder.add(nullptr, [] {\n		return SearchEntry{\n			.id = u"chat/auto-night-mode"',
              '	builder.add(nullptr, [] {\n		return SearchEntry{\n			.id = u"chat/font"'), ''),
        (span('	void fillTopBarMenu(', 'private:'), ''),
        (span('void Chat::fillTopBarMenu(', 'void Chat::setupContent()'), ''),
        (span('	const auto themeLifetime = container->', '	fontButton->setClickedCallback'), ''),
        (span('		// Not container->lifetime():', '		controller->show(\n			Box(Ui::ChooseFontBox'),
         '''		const auto generateBg = [] {
			const auto size = st::boxWidth;
			const auto ratio = style::DevicePixelRatio();
			auto result = QImage(QSize(size, size) * ratio,
				QImage::Format_ARGB32_Premultiplied);
			result.fill(Qt::transparent);
			auto p = QPainter(&result);
			p.scale(ratio, ratio);
			Ui::Sand::PaintDialogPreview(p, QRect(0, 0, size, size));
			p.end();
			return result;
		};
'''))

    # Change only the wallpaper pass. Preserve bubble colours and masks.
    for name, args in {
        'settings/sections/settings_chat': None,
        'boxes/album_order_box': 'p, panel->rect()',
        'boxes/peers/bot_intro_preview': 'p, rect()',
        'boxes/peers/edit_peer_color_box': 'p, rect()',
        'boxes/reactions_settings_box': 'q, QRect(QPoint(), island.size())',
        'inline_bots/inline_bot_confirm_prepared': 'p, rect()',
        'settings/business/settings_chat_intro': 'p, rect()',
        'settings/settings_privacy_controllers': 'p, widget->rect()',
        'settings/business/settings_shortcut_messages': 'p, outer->rect()',
    }.items():
        path = S(name + '.cpp')
        source = Path(path).read_text(encoding='utf-8')
        include = '#include "' + name + '.h"'
        edit(path, (include, include + '\n#include "ui/effects/sand_glass.h"'))
        if not args:
            continue
        start = source.index('Window::SectionWidget::PaintBackground(')
        end = source.index(';', start) + 1
        paint = f'Ui::Sand::PaintDialogPreview({args});'
        if name == 'settings/settings_privacy_controllers':
            end = source.index('auto p = QPainter(widget);', end) + len('auto p = QPainter(widget);')
            paint = 'auto p = QPainter(widget);\n		' + paint
        elif name == 'settings/business/settings_shortcut_messages':
            paint = 'auto p = QPainter(outer);\n	p.setClipRect(clip);\n	' + paint
        edit(path, (source[start:end], paint))


def language(S, edit):
    edit(S('ui/effects/sand_badges.cpp'),
        ('u"Нужны права админа в канале @%1."_q.arg(loader->username)',
         'Ui::Sand::Word("Admin rights in @%1 are required.", "Нужны права админа в канале @%1.").arg(loader->username)'))
    catalog = json.loads(Path(__file__).with_name('uk.json').read_text(encoding='utf-8'))
    catalog.update({"d": ("д", ""), "h": ("г", "")})
    pairs = []
    for label, (uk, key) in catalog.items():
        if sorted(re.findall(r'%[0-9]+', label)) != sorted(re.findall(r'%[0-9]+', uk)):
            raise ValueError(label)
        if not key:
            key = 'lng_sandgram_' + re.sub('[^a-z0-9]+', '_', label.lower()).strip('_')
        quote = lambda x: json.dumps(x, ensure_ascii=False)
        pairs.append(f'		{{ QByteArrayLiteral({quote(label)}), {{ {quote(uk)}, {quote(key)} }} }},')
    path = S('ui/effects/sand.cpp')
    src = Path(path).read_text(encoding='utf-8')
    start = src.index('	// Some lists are filled before the application exists.')
    end = src.index('\n}', start)
    edit(path,
        ('#include "lang/lang_keys.h"', '#include "lang/lang_keys.h"\n#include "lang/lang_instance.h"\n#include <QtCore/QHash>'),
        (src[start:end], '''	if (!Core::IsAppLaunched()) {
		return QString::fromUtf8(english);
	}
	struct Label {
		const char *uk;
		const char *key;
	};
	static const QHash<QByteArray, Label> labels = {
''' + '\n'.join(pairs) + '''
	};
	const auto language = Lang::Id().toLower();
	const auto base = Lang::GetInstance().baseId().toLower();
	const auto matches = [&](const char *code) {
		const auto tag = QString::fromLatin1(code);
		return language == tag || language.startsWith(tag + QLatin1Char('-'))
			|| language.startsWith(tag + QLatin1Char('_'));
	};
	const auto russianPack = matches("ru");
	const auto ukrainian = matches("uk") || matches("ua")
		|| (!russianPack && base == QLatin1String("uk"));
	const auto i = labels.constFind(QByteArray(english));
	if (i != labels.cend()) {
		if (*i->key) {
			const auto translated = Lang::GetNonDefaultValue(QByteArray(i->key));
			if (!translated.isEmpty() && !translated.contains(QLatin1Char('{'))) {
				return translated;
			}
		}
		if (ukrainian) {
			return QString::fromUtf8(i->uk);
		}
	}
	return QString::fromUtf8((russianPack || base == QLatin1String("ru"))
		? russian : english);
#else
	return QString::fromUtf8(russian);
#endif'''))
