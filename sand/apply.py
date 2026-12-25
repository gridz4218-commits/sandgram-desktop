"""Turns a Telegram Desktop checkout into Sandgram. Run: python apply.py <tdesktop folder>"""
import os, re, shutil, sys

import logo
import theme
import ui

here = os.path.dirname(os.path.abspath(__file__))
root = os.path.join(sys.argv[1], 'Telegram')
src = os.path.join(root, 'SourceFiles')

def edit(path, *pairs):
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read()
    crlf = '\r\n' in text
    text = text.replace('\r\n', '\n')
    for old, new in pairs:
        if text.count(old) < 1:
            sys.exit(f'Not found in {path}: {old[:70]!r}')
        text = text.replace(old, new, 1)
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(text.replace('\n', '\r\n') if crlf else text)

S = lambda name: os.path.join(src, *name.split('/'))
for name in ('sand.cpp', 'sand.h'):
    shutil.copy(os.path.join(here, name), S('ui/effects/' + name))
for name in ('demo.cpp', 'demo.h'):
    shutil.copy(os.path.join(here, name), S('ui/effects/sand_' + name))
edit(os.path.join(root, 'CMakeLists.txt'),
    ('    ui/effects/thanos_effect.cpp\n', '    ui/effects/sand.cpp\n    ui/effects/sand.h\n    ui/effects/sand_demo.cpp\n    ui/effects/sand_demo.h\n    ui/effects/thanos_effect.cpp\n'))

edit(S('core/version.h'),
    ('{53F49750-6209-4FBF-9CA8-7A333C87D1ED}', '{6B0D1E52-3C7A-4F0E-9A41-5A4E44475241}'),
    ('AppName = "Telegram Desktop"_cs', 'AppName = "Sandgram"_cs'),
    ('AppFile = "Telegram"_cs', 'AppFile = "Sandgram"_cs'))
edit(S('boxes/about_box.cpp'), ('auto result = QString::fromLatin1(AppVersionStr);', 'auto result = u"0.03"_q;'))
edit(os.path.join(root, 'Resources', 'winrc', 'Telegram.rc'),
    ('FILEVERSION 7,5,4,0', 'FILEVERSION 0,3,0,0'),
    ('PRODUCTVERSION 7,5,4,0', 'PRODUCTVERSION 0,3,0,0'),
    ('"CompanyName", "Telegram FZ-LLC"', '"CompanyName", "woyd"'),
    ('"FileDescription", "Telegram Desktop"', '"FileDescription", "Sandgram"'),
    ('"FileVersion", "7.5.4.0"', '"FileVersion", "0.03"'),
    ('"ProductName", "Telegram Desktop"', '"ProductName", "Sandgram"'),
    ('"ProductVersion", "7.5.4.0"', '"ProductVersion", "0.03"'))
edit(S('window/main_window.cpp'), ('u"Telegram"_q : user', 'u"Sandgram"_q : user'))
edit(S('window/window_main_menu.cpp'), ('u"Telegram Desktop"_q', 'u"Sandgram"_q'))

edit(S('core/application.cpp'),
    ('#include "core/application.h"\n', '#include "core/application.h"\n\n#include "ui/effects/sand.h"\n#include "ui/effects/sand_demo.h"\n'),
    ('	processCreatedWindow(_lastActivePrimaryWindow);\n', '	processCreatedWindow(_lastActivePrimaryWindow);\n	Ui::Sand::StartDemo();\n'),
    ('	Ui::StartCachedCorners();\n', '	Ui::StartCachedCorners();\n	Ui::Sand::Start();\n'))

edit(S('window/section_widget.cpp'),
    ('#include "ui/chat/chat_theme.h"\n', '#include "ui/chat/chat_theme.h"\n#include "ui/effects/sand.h"\n'),
    ('''	PaintBackground(
		theme,
		widget,
		controller->content()->height(),
''', '''	if (!theme->background().giftId) {
		const auto fromy = controller->content()->backgroundFromY();
		const auto peer = controller->activeChatCurrent().peer();
		auto p = QPainter(widget);
		p.translate(0, fromy);
		Ui::Sand::PaintBackground(
			p,
			widget,
			QSize(widget->width(), controller->content()->height()),
			clip.translated(0, -fromy),
			peer ? quint64(peer->id.value) : 0);
		return;
	}
	PaintBackground(
		theme,
		widget,
		controller->content()->height(),
'''))

path = S('history/history_widget.cpp')
edit(path,
    ('#include "history/history_widget.h"\n', '#include "history/history_widget.h"\n\n#include "ui/effects/sand.h"\n'),
    ('''void HistoryWidget::send(Api::SendOptions options, bool withAiStyle) {
''', '''void HistoryWidget::send(Api::SendOptions options, bool withAiStyle) {
	Ui::Sand::Pulse(this);
'''))

edit(S('intro/intro_start.cpp'),
    ('u"Telegram Desktop"_q', 'u"Sandgram"_q'),
    ('setDescriptionText(tr::lng_intro_about());', 'setDescriptionText(rpl::producer<QString>(rpl::single(\n		u"Unofficial Telegram client made of sand.\\nby woyd"_q)));'))
path = S('intro/intro_step.cpp')
with open(path, encoding='utf-8', newline='') as f:
    text = f.read().replace('\r\n', '\n')
start = text.index('void Step::paintCover(QPainter &p, int top) {')
end = text.index('int Step::contentLeft() const {')
text = text[:start] + '''void Step::paintCover(QPainter &p, int top) {
	if (top + st::introCoverHeight <= 0) {
		return;
	}
	const auto cover = QRect(0, 0, width(), st::introCoverHeight);
	p.save();
	p.translate(0, top);
	Ui::Sand::PaintBackground(p, parentWidget(), cover.size(), cover, 2);
	const auto fade = cover.height() / 4;
	auto gradient = QLinearGradient(
		0,
		cover.height() - fade,
		0,
		cover.height());
	auto transparent = st::windowBg->c;
	transparent.setAlpha(0);
	gradient.setColorAt(0., transparent);
	gradient.setColorAt(1., st::windowBg->c);
	p.fillRect(0, cover.height() - fade, width(), fade, gradient);
	p.restore();
}

''' + text[end:]
with open(path, 'w', encoding='utf-8', newline='') as f:
    f.write(text)
edit(path, ('#include "ui/effects/slide_animation.h"\n', '#include "ui/effects/sand.h"\n#include "ui/effects/slide_animation.h"\n'),
    ('#include "styles/style_window.h"\n', '#include "styles/style_window.h"\n\n#include <QtGui/QLinearGradient>\n'))
edit(S('intro/intro_qr.cpp'), ('return QColor(0x40, 0xA7, 0xE3);', 'return QColor(0x11, 0x11, 0x11);'))

# --- Sandgram: 1-click Saved Messages button next to the search bar ---
edit(S('dialogs/dialogs_widget.h'),
    ('\tobject_ptr<Ui::InputField> _search;\n',
     '\tobject_ptr<Ui::InputField> _search;\n\tobject_ptr<Ui::IconButton> _savedMessages;\n'))
edit(S('dialogs/dialogs_widget.cpp'),
    ('#include "dialogs/dialogs_widget.h"\n',
     '#include "dialogs/dialogs_widget.h"\n\n#include "ui/effects/sand.h"\n#include "styles/style_menu_icons.h"\n'),
    (', _search(_searchControls, st::dialogsFilter, tr::lng_dlg_filter())\n',
     ', _search(_searchControls, st::dialogsFilter, tr::lng_dlg_filter())\n'
     ', _savedMessages(_searchControls, st::dialogsMenuToggle)\n'),
    ('\t_search->setMimeDataHook([=](\n',
     '\t_savedMessages->setIconOverride(&st::menuIconSavedMessages, &st::menuIconSavedMessages);\n'
     '\t_savedMessages->setAccessibleName(tr::lng_saved_messages(tr::now));\n'
     '\t_savedMessages->setClickedCallback([=] {\n'
     '\t\tcontroller->showPeerHistory(\n'
     '\t\t\tcontroller->session().user(),\n'
     '\t\t\tWindow::SectionShow::Way::ClearStack);\n'
     '\t});\n'
     '\t_savedMessages->setVisible(_layout != Layout::Child);\n'
     '\t_search->setMimeDataHook([=](\n'),
    ('\tconst auto filterRight = st::dialogsFilterSkip\n'
     '\t\t+ st::dialogsFilterPadding.x();\n'
     '\tconst auto filterWidth = std::max(ratiow, smallw)\n'
     '\t\t- filterLeft\n'
     '\t\t- filterRight;\n',
     '\tconst auto savedReserve = (_layout != Layout::Child)\n'
     '\t\t? (_savedMessages->width() + st::dialogsFilterPadding.x())\n'
     '\t\t: 0;\n'
     '\tconst auto filterRight = st::dialogsFilterSkip\n'
     '\t\t+ st::dialogsFilterPadding.x()\n'
     '\t\t+ savedReserve;\n'
     '\tconst auto filterWidth = std::max(ratiow, smallw)\n'
     '\t\t- filterLeft\n'
     '\t\t- filterRight;\n'),
    ('\t_search->setGeometryToLeft(\n'
     '\t\tfilterLeft,\n'
     '\t\tfilterTop,\n'
     '\t\tfilterWidth,\n'
     '\t\t_search->height());\n',
     '\t_search->setGeometryToLeft(\n'
     '\t\tfilterLeft,\n'
     '\t\tfilterTop,\n'
     '\t\tfilterWidth,\n'
     '\t\t_search->height());\n'
     '\t_savedMessages->moveToLeft(\n'
     '\t\tfilterLeft + filterWidth + st::dialogsFilterPadding.x(),\n'
     '\t\tfilterTop + (_search->height() - _savedMessages->height()) / 2);\n'
     '\t_savedMessages->setVisible((_layout != Layout::Child) && (narrowRatio < 0.5));\n'))

# --- Sandgram: Android-style 2/3-line chat list view ---
edit(S('dialogs/dialogs_row.cpp'),
    ('#include "dialogs/dialogs_row.h"\n',
     '#include "dialogs/dialogs_row.h"\n\n#include "ui/effects/sand.h"\n'),
    ('\t_height = ((&st == &st::defaultDialogRow) || !_id.history())\n'
     '\t\t? st::defaultDialogRow.height\n'
     '\t\t: anim::interpolate(\n'
     '\t\t\tst.height,\n'
     '\t\t\tst::defaultDialogRow.height,\n'
     '\t\t\tnarrowRatio);\n',
     '\tconst auto sandExtra = Ui::Sand::ThreeLineChatList()\n'
     '\t\t? st::dialogsTextFont->height\n'
     '\t\t: 0;\n'
     '\t_height = ((&st == &st::defaultDialogRow) || !_id.history())\n'
     '\t\t? (st::defaultDialogRow.height + sandExtra)\n'
     '\t\t: (anim::interpolate(\n'
     '\t\t\tst.height,\n'
     '\t\t\tst::defaultDialogRow.height,\n'
     '\t\t\tnarrowRatio) + sandExtra);\n'))
edit(S('dialogs/ui/dialogs_layout.cpp'),
    ('#include "dialogs/ui/dialogs_layout.h"\n',
     '#include "dialogs/ui/dialogs_layout.h"\n\n#include "ui/effects/sand.h"\n'),
    ('\t\tauto rect = QRect(\n'
     '\t\t\tnameleft,\n'
     '\t\t\ttexttop,\n'
     '\t\t\tavailableWidth,\n'
     '\t\t\tst::dialogsTextFont->height);\n',
     '\t\tauto rect = QRect(\n'
     '\t\t\tnameleft,\n'
     '\t\t\ttexttop,\n'
     '\t\t\tavailableWidth,\n'
     '\t\t\tst::dialogsTextFont->height\n'
     '\t\t\t\t* (Ui::Sand::ThreeLineChatList() ? 2 : 1));\n'),
    ('\t\tconst auto itemRect = QRect(\n'
     '\t\t\tnameleft,\n'
     '\t\t\ttexttop,\n'
     '\t\t\tavailableWidth,\n'
     '\t\t\tst::dialogsTextFont->height);\n',
     '\t\tconst auto itemRect = QRect(\n'
     '\t\t\tnameleft,\n'
     '\t\t\ttexttop,\n'
     '\t\t\tavailableWidth,\n'
     '\t\t\tst::dialogsTextFont->height\n'
     '\t\t\t\t* (Ui::Sand::ThreeLineChatList() ? 2 : 1));\n'))
edit(S('dialogs/dialogs_inner_widget.cpp'),
    ('#include "dialogs/dialogs_inner_widget.h"\n',
     '#include "dialogs/dialogs_inner_widget.h"\n\n#include "ui/effects/sand.h"\n'),
    ('\t_controller->activeChatChanges(\n',
     '\tUi::Sand::OnChatListLinesChanged(this, [=] {\n'
     '\t\t_shownList->updateHeights(_narrowRatio);\n'
     '\t\trefresh();\n'
     '\t\tupdate();\n'
     '\t});\n\n'
     '\t_controller->activeChatChanges(\n'))

# --- Sandgram: Settings panel inside Telegram Settings ---
edit(S('settings/sections/settings_main.cpp'),
    ('#include "settings/sections/settings_main.h"\n',
     '#include "settings/sections/settings_main.h"\n\n#include "ui/effects/sand.h"\n'),
    ('\tbuilder.addSectionButton({\n'
     '\t\t.title = tr::lng_settings_advanced(),\n'
     '\t\t.targetSection = AdvancedId(),\n'
     '\t\t.icon = { &st::menuIconManage },\n'
     '\t\t.keywords = { u"performance"_q, u"proxy"_q, u"experimental"_q },\n'
     '\t});\n',
     '\tbuilder.addSectionButton({\n'
     '\t\t.title = tr::lng_settings_advanced(),\n'
     '\t\t.targetSection = AdvancedId(),\n'
     '\t\t.icon = { &st::menuIconManage },\n'
     '\t\t.keywords = { u"performance"_q, u"proxy"_q, u"experimental"_q },\n'
     '\t});\n\n'
     '\tbuilder.addDivider();\n'
     '\tbuilder.addSkip();\n'
     '\tbuilder.addSubsectionTitle(rpl::single(u"Sandgram"_q));\n'
     '\t{\n'
     '\t\tconst auto threeLines = std::make_shared<rpl::variable<bool>>(\n'
     '\t\t\tUi::Sand::ThreeLineChatList());\n'
     '\t\tbuilder.addButton({\n'
     '\t\t\t.id = u"sandgram/chat-list-view"_q,\n'
     '\t\t\t.title = rpl::single(u"Вид списка чатов: 3 строки"_q),\n'
     '\t\t\t.icon = { &st::menuIconChatBubble },\n'
     '\t\t\t.toggled = threeLines->value(),\n'
     '\t\t\t.onClick = [=] {\n'
     '\t\t\t\tconst auto next = !Ui::Sand::ThreeLineChatList();\n'
     '\t\t\t\tUi::Sand::SetThreeLineChatList(next);\n'
     '\t\t\t\t*threeLines = next;\n'
     '\t\t\t},\n'
     '\t\t\t.keywords = { u"sandgram"_q, u"chat list"_q, u"android"_q, u"lines"_q },\n'
     '\t\t});\n'
     '\t\tconst auto forcedForm = std::make_shared<rpl::variable<int>>(\n'
     '\t\t\tUi::Sand::ForcedForm());\n'
     '\t\tbuilder.addButton({\n'
     '\t\t\t.id = u"sandgram/sand-form"_q,\n'
     '\t\t\t.title = rpl::single(u"Фигура песчаного фона"_q),\n'
     '\t\t\t.icon = { &st::menuIconPalette },\n'
     '\t\t\t.label = forcedForm->value() | rpl::map([](int form) {\n'
     '\t\t\t\treturn Ui::Sand::FormName(form);\n'
     '\t\t\t}),\n'
     '\t\t\t.onClick = [=] {\n'
     '\t\t\t\tconst auto cur = Ui::Sand::ForcedForm();\n'
     '\t\t\t\tconst auto next = (cur + 1 >= Ui::Sand::FormCount()) ? -1 : (cur + 1);\n'
     '\t\t\t\tUi::Sand::SetForcedForm(next);\n'
     '\t\t\t\t*forcedForm = next;\n'
     '\t\t\t},\n'
     '\t\t\t.keywords = { u"sandgram"_q, u"sand"_q, u"background"_q, u"form"_q },\n'
     '\t\t});\n'
     '\t\tconst auto interactive = std::make_shared<rpl::variable<bool>>(\n'
     '\t\t\tUi::Sand::InteractiveSand());\n'
     '\t\tbuilder.addButton({\n'
     '\t\t\t.id = u"sandgram/interactive-sand"_q,\n'
     '\t\t\t.title = rpl::single(u"Реакция песка на мышь и скролл"_q),\n'
     '\t\t\t.icon = { &st::menuIconManage },\n'
     '\t\t\t.toggled = interactive->value(),\n'
     '\t\t\t.onClick = [=] {\n'
     '\t\t\t\tconst auto next = !Ui::Sand::InteractiveSand();\n'
     '\t\t\t\tUi::Sand::SetInteractiveSand(next);\n'
     '\t\t\t\t*interactive = next;\n'
     '\t\t\t},\n'
     '\t\t\t.keywords = { u"sandgram"_q, u"sand"_q, u"mouse"_q, u"scroll"_q },\n'
     '\t\t});\n'
     '\t\tconst auto sparks = std::make_shared<rpl::variable<bool>>(\n'
     '\t\t\tUi::Sand::TypingSparks());\n'
     '\t\tbuilder.addButton({\n'
     '\t\t\t.id = u"sandgram/typing-sparks"_q,\n'
     '\t\t\t.title = rpl::single(u"Искры песка при печатании"_q),\n'
     '\t\t\t.icon = { &st::menuIconEdit },\n'
     '\t\t\t.toggled = sparks->value(),\n'
     '\t\t\t.onClick = [=] {\n'
     '\t\t\t\tconst auto next = !Ui::Sand::TypingSparks();\n'
     '\t\t\t\tUi::Sand::SetTypingSparks(next);\n'
     '\t\t\t\t*sparks = next;\n'
     '\t\t\t},\n'
     '\t\t\t.keywords = { u"sandgram"_q, u"sand"_q, u"typing"_q, u"sparks"_q },\n'
     '\t\t});\n'
     '\t}\n'
     '\tbuilder.addDividerText(rpl::single(\n'
     '\t\tu"Кликай «Фигура песчаного фона» чтобы переключать (Авто / 8 фигур). 3 строки — больше текста в списке чатов."_q));\n'))

ui.apply(root, S, edit)

path = S('window/themes/window_themes_embedded.cpp')
with open(path, encoding='utf-8', newline='') as f:
    text = f.read()
def gray(m):
    r, g, b = (int(m.group(1)[i:i + 2], 16) for i in (0, 2, 4))
    v = round(0.299 * r + 0.587 * g + 0.114 * b)
    return f'qColor("{v:02x}{v:02x}{v:02x}")'
text, count = re.subn(r'qColor\("([0-9a-f]{6})"\)', gray, text)
if count < 30:
    sys.exit(f'Only {count} theme colors found')
with open(path, 'w', encoding='utf-8', newline='') as f:
    f.write(text)
logo.save(os.path.join(root, 'Resources', 'art'))

palette = os.path.join(root, 'lib_ui', 'ui', 'colors.palette')
themes = os.path.join(root, 'Resources')
with open(palette, encoding='utf-8', newline='') as f:
    text = f.read()
with open(os.path.join(themes, 'night.tdesktop-theme'), 'rb') as f:
    colors = theme.build(text, f.read())
used = set()
def replace(m):
    name = m.group(2)
    if name not in colors:
        return m.group(0)
    used.add(name)
    return f'{m.group(1)}{name}: {colors[name]};'
text = re.sub(r'(?m)^([ \t]*)(\w+)[ \t]*:[ \t]*[^;\n]+;', replace, text)
with open(palette, 'w', encoding='utf-8', newline='') as f:
    f.write(text)
scheme = '// Sandgram\n' + ''.join(f'{k}: {v};\n' for k, v in colors.items())
for name in ('night', 'night-green', 'day-blue'):
    with open(os.path.join(themes, name + '.tdesktop-theme'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(scheme)
print('Sandgram applied, colors:', len(used), 'of', len(colors))
