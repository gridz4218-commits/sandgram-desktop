"""Delivery marks and gift collection controls, by SKRTLY."""
from pathlib import Path
import shutil


def apply(root, S, edit):
    for ext in ('h', 'cpp'):
        shutil.copy(Path(__file__).with_suffix('.' + ext),
                    S('ui/effects/sand_archive.' + ext))
    edit(Path(root) / 'CMakeLists.txt', ('    ui/effects/sand_tools.cpp\n',
        '    ui/effects/sand_tools.cpp\n    ui/effects/sand_archive.cpp\n    ui/effects/sand_archive.h\n'))

    def patch(name, *pairs):
        header = f'#include "{name}.h"'
        edit(S(name + '.cpp'), (header, header + '\n#include "ui/effects/sand_archive.h"'), *pairs)

    patch('settings/sections/settings_main',
        ('		const auto time = std::make_shared<rpl::variable<QString>>(\n			SandTools::QuietText());', '''		const auto marks = std::make_shared<rpl::variable<QString>>(SandArchive::Marks());
		builder.addButton({
			.id = u"sandgram/receipts"_q,
			.title = rpl::single(Ui::Sand::Word("Read receipts", "Отметки прочтения")),
			.icon = { &st::menuIconChatBubble },
			.label = marks->value(),
			.onClick = [=, window = builder.controller()] {
				SandArchive::ChooseMarks(window, [=] {
					*marks = SandArchive::Marks();
				});
			},
			.keywords = { u"sandgram"_q, u"receipts"_q },
		});
		const auto time = std::make_shared<rpl::variable<QString>>(
			SandTools::QuietText());'''))
    patch('history/view/history_view_bottom_info',
        ('''		icon.paint(
			p,
			QPoint(right, firstLineBottom) + st::historySendStatePosition,
			outer(right + st::historySendStatePosition.x(), icon));''', '''		const auto pos = QPoint(right, firstLineBottom) + st::historySendStatePosition;
		if (_data.flags & Data::Flag::Sending) {
			icon.paint(p, pos, outer(pos.x(), icon));
		} else {
			const auto center = QPoint(right - style::ConvertScale(18),
				firstLineBottom - style::ConvertScale(9));
			SandArchive::Paint(p, leftToRight ? center : style::rtlpoint(center, outerWidth),
				unread, inverted ? st::historyIconFgInverted->c
				: context.selected() ? st::historyOutIconFgSelected->c : st::historyOutIconFg->c);
		}'''))
    edit(S('ui/chat/chat.style'), ('historySendStateSpace: 24px;', 'historySendStateSpace: 39px;'))
    patch('dialogs/ui/dialogs_layout',
        ('	const auto sendStateIcon = [&]() -> const style::icon* {', '''	auto sandState = -1;
	const auto sendStateIcon = [&]() -> const style::icon* {'''),
        (': item->unread(thread);\n				if (unread)', ''': item->unread(thread);
				sandState = unread ? 1 : 0;
				if (unread)'''),
        ('		rectForName.setWidth(rectForName.width() - st::dialogsSendStateSkip);',
         '''		const auto skip = (sandState < 0) ? st::dialogsSendStateSkip : style::ConvertScale(40);
		rectForName.setWidth(std::max(0, rectForName.width() - skip));'''),
        ('		sendStateIcon->paint(p, rectForName.topLeft() + QPoint(rectForName.width(), 0), context.width);', '''		const auto pos = rectForName.topLeft() + QPoint(rectForName.width(), 0);
		if (sandState < 0) {
			sendStateIcon->paint(p, pos, context.width);
		} else {
			const auto center = pos + QPoint(style::ConvertScale(20), style::ConvertScale(10));
			SandArchive::Paint(p, style::rtlpoint(center, context.width), sandState == 1,
				context.active ? st::dialogsSentIconFgActive->c
				: context.selected ? st::dialogsSentIconFgOver->c : st::dialogsSentIconFg->c);
		}'''))
    edit(S('info/info.style'),
        ('collectionEmptyButton: RoundButton(defaultActiveButton) {', '''collectionEmptyButton: RoundButton(defaultActiveButton) {
	textBg: windowBgOver;
	textBgOver: windowBgRipple;
	textFg: windowFg;
	textFgOver: windowFg;
	ripple: RippleAnimation(defaultRippleAnimation) { color: windowBgRipple; }'''),
        ('collectionAddIcon: IconEmoji {\n	icon: icon {{ "settings/plus", windowFgActive }};',
         'collectionAddIcon: IconEmoji {\n	icon: icon {{ "settings/plus", windowFg }};'),
        ('collectionEmptyTitleMargin:', '''collectionPanelButton: RoundButton(collectionEmptyButton) {
	height: 42px;
	textTop: 12px;
	width: -34px;
}
collectionEmptyTitleMargin:'''))
    edit(S('info/peer_gifts/info_peer_gifts_widget.cpp'),
        ('		button->setText(tr::lng_gift_collection_add_button(', '		button->setFullRadius(true);\n		button->setText(tr::lng_gift_collection_add_button('),
        ('		st::collectionEditBox.button);', '		st::collectionPanelButton);\n	button->setFullRadius(true);'),
        ('const auto buttonTop = st::boxRadius;', 'const auto buttonTop = style::ConvertScale(10);'),
        ('const auto normal = width - 2 * buttonTop;', 'const auto normal = std::max(1, width - 2 * st::boxRadius);'),
        ('bottom->resize(bottom->width(), st::boxRadius + height);', 'bottom->resize(bottom->width(), 2 * buttonTop + height);'))

    polish(S, edit)


def polish(S, edit):
    # The footer is outside the scroll area. Cover its boxBg with the same
    # colour as the collection grid, including the area behind the button.
    edit(S('info/peer_gifts/info_peer_gifts_widget.cpp'),
        ('	bottom->show();\n\n	const auto button = Ui::CreateChild<Ui::RoundButton>(',
         '''	bottom->paintRequest() | rpl::on_next([=](QRect clip) {
		auto p = QPainter(bottom);
		p.fillRect(clip, st::boxDividerBg->c);
	}, bottom->lifetime());
	bottom->show();

	const auto button = Ui::CreateChild<Ui::RoundButton>('''))

    # Shared by the store and collectible transfer dialogs.
    edit(S('boxes/star_gift_box.cpp'),
        ('#include "boxes/star_gift_box.h"', '#include "boxes/star_gift_box.h"\n#include "ui/effects/sand_glass.h"'),
        ('''		Window::SectionWidget::PaintBackground(
			p,
			_theme.get(),
			QSize(width(), window()->height()),
			clip);''', '		Ui::Sand::PaintDialogPreview(p, rect());'))

    # Match the bottom and top insets even when there is only one account.
    edit(S('settings/sections/settings_information.cpp'),
        ('	Ui::AddSkip(container);\n\n	auto events = SetupAccounts(container, controller);',
         '	auto events = SetupAccounts(container, controller);\n	Ui::AddSkip(container, st::settingsPrivacySkip);'),
        ('				tr::lng_menu_add_account(),\n				st::mainMenuAddAccountButton,',
         '				tr::lng_menu_add_account(),\n				st::settingsButton,'),
        ('	const auto button = result->entity();\n\n	using Environment = MTP::Environment;',
         '''	const auto button = result->entity();
	button->setProperty("sandSettingsRow", true);

	using Environment = MTP::Environment;'''))

    # Keep width calculation, painting and centring in sync.
    edit(S('info/profile/info_profile_top_bar.cpp'),
        ('''	const auto sandHeight = anim::interpolate(
		st::semiboldFont->height,
		_title->st().style.font->height * 4 / 5,
		progressCurrent);''',
         '''	const auto sandHeight = anim::interpolate(
		style::ConvertScale(13),
		style::ConvertScale(16),
		progressCurrent);'''))

    # A dedicated cover keeps the store and other promotional dialogs intact.
    style = S('ui/effects/premium.style')
    data = Path(style).read_text(encoding='utf-8')
    block = data[data.index('defaultPremiumCover: PremiumCover {'):data.index('userPremiumCoverAbout:')]
    cover = (block.replace('defaultPremiumCover:', 'sandSettingsCover:')
             .replace('linkFg: premiumButtonFg;', 'linkFg: windowBoldFg;')
             .replace('textFg: premiumButtonFg;', 'textFg: windowFg;')
             .replace('additionalShadowForDarkThemes: true;', 'additionalShadowForDarkThemes: false;'))
    edit(style, (block, block + cover))
    for section in ('business', 'premium', 'credits'):
        path = S(f'settings/sections/settings_{section}.cpp')
        if section != 'credits':
            edit(path,
                ('			st::defaultPremiumCover,', '			st::sandSettingsCover,'),
                ('				.about = std::move(about),\n				.use3d',
                 '				.about = std::move(about),\n				.light = true,\n				.use3d'))
        edit(path, ('		content->setRoundEdges(wrap == Info::Wrap::Layer);',
                    '''		content->setProperty("sandSettingsCover", true);
		content->setRoundEdges(wrap == Info::Wrap::Layer);'''))

    edit(S('ui/effects/premium_top_bar.cpp'),
        ('#include "ui/effects/premium_top_bar.h"', '''#include "ui/effects/premium_top_bar.h"
#include "ui/effects/sand.h"
#include "ui/style/style_core_scale.h"
#include "styles/palette.h"
#include <QtCore/QVariant>
#include <QtGui/QPainterPath>'''),
        ('			const auto shown = (minimumHeight() * 2 > size.height());',
         '			const auto shown = !property("sandSettingsCover").toBool()\n				&& (minimumHeight() * 2 > size.height());'),
        ('void TopBarAbstract::paintEdges(QPainter &p) const {\n	paintEdges(p, st().bg);',
         '''void TopBarAbstract::paintEdges(QPainter &p) const {
	if (property("sandSettingsCover").toBool()) {
		const auto side = Ui::Sand::CardSide();
		const auto gap = style::ConvertScale(6);
		const auto radius = style::ConvertScale(14);
		const auto area = rect().adjusted(side, 0, -side, -gap);
		p.fillRect(rect(), Ui::Sand::Bg());
		Ui::Sand::PaintPanel(p, area, st::windowBg->c, radius);
		auto outline = QPainterPath();
		outline.addRoundedRect(QRectF(area), radius, radius);
		p.setClipPath(outline, Qt::IntersectClip);
		return;
	}
	paintEdges(p, st().bg);'''))
