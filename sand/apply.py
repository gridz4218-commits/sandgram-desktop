"""Turns a Telegram Desktop checkout into Sandgram. Run: python apply.py <tdesktop folder>"""
import os, re, shutil, sys

import archive
import brand
import eight
import eleven
import nine
import ten
import thirteen
import fifteen
import sixteen
import fourteen
import twelve
import logo
import look
import more
import next as fresh
import rows
import retention
import theme
import tools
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
edit(S('boxes/about_box.cpp'), ('auto result = QString::fromLatin1(AppVersionStr);', 'auto result = u"0.16"_q;'))
edit(os.path.join(root, 'Resources', 'winrc', 'Telegram.rc'),
    ('FILEVERSION 7,5,4,0', 'FILEVERSION 0,8,0,0'),
    ('PRODUCTVERSION 7,5,4,0', 'PRODUCTVERSION 0,8,0,0'),
    ('"CompanyName", "Telegram FZ-LLC"', '"CompanyName", "woyd"'),
    ('"FileDescription", "Telegram Desktop"', '"FileDescription", "Sandgram"'),
    ('"FileVersion", "7.5.4.0"', '"FileVersion", "0.16"'),
    ('"ProductName", "Telegram Desktop"', '"ProductName", "Sandgram"'),
    ('"ProductVersion", "7.5.4.0"', '"ProductVersion", "0.16"'))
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

# Keep navigation, search previews and back handling in the native settings stack.
edit(os.path.join(root, 'Resources', 'langs', 'lang.strings'),
    ('"lng_settings_advanced" = "Advanced";',
     '"lng_settings_advanced" = "Advanced";\n"lng_settings_sandgram" = "Sandgram";'))

section = r"""
class SandgramSection final : public Section<SandgramSection> {
public:
	SandgramSection(QWidget *parent, not_null<Window::SessionController*> controller);

	rpl::producer<QString> title() override {
		return tr::lng_settings_sandgram();
	}
};

void BuildSandgram(SectionBuilder &builder) {
	builder.addSkip();
	const auto lines = builder.addButton({
		.id = u"sandgram/chat-list-view"_q,
		.title = rpl::single(u"Три строки в списке чатов"_q),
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
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(u"Песчаный фон"_q));
	const auto form = std::make_shared<rpl::variable<int>>(Ui::Sand::ForcedForm());
	builder.addButton({
		.id = u"sandgram/sand-form"_q,
		.title = rpl::single(u"Фигура"_q),
		.icon = { &st::menuIconPalette },
		.label = form->value() | rpl::map([](int value) {
			return Ui::Sand::FormName(value);
		}),
		.onClick = [=] {
			const auto next = Ui::Sand::ForcedForm() + 1;
			Ui::Sand::SetForcedForm(next < Ui::Sand::FormCount() ? next : -1);
			*form = Ui::Sand::ForcedForm();
		},
		.keywords = { u"sandgram"_q, u"sand"_q, u"background"_q, u"фон"_q },
	});
	const auto motion = builder.addButton({
		.id = u"sandgram/interactive-sand"_q,
		.title = rpl::single(u"Реакция на мышь и прокрутку"_q),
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
		.title = rpl::single(u"Искры при наборе текста"_q),
		.icon = { &st::menuIconEdit },
		.toggled = rpl::single(Ui::Sand::TypingSparks()),
		.keywords = { u"sandgram"_q, u"typing"_q, u"sparks"_q },
	});
	if (sparks) {
		sparks->toggledValue() | rpl::on_next([](bool on) {
			Ui::Sand::SetTypingSparks(on);
		}, sparks->lifetime());
	}
	builder.addDividerText(rpl::single(
		u"Нажмите «Фигура», чтобы сменить рисунок. В режиме «Авто» он зависит от чата."_q));
}

const auto kSandgramMeta = BuildHelper({
	.id = SandgramSection::Id(),
	.parentId = MainId(),
	.title = &tr::lng_settings_sandgram,
	.icon = &st::menuIconPalette,
}, BuildSandgram);

SandgramSection::SandgramSection(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kSandgramMeta.build);
	Ui::ResizeFitChild(this, content);
}

"""
anchor = 'void BuildSectionButtons(SectionBuilder &builder) {'
calls = '\tbuilder.addSectionButton({\n\t\t.title = tr::lng_settings_section_devices(),'
edit(S('settings/sections/settings_main.cpp'),
    ('#include "settings/sections/settings_main.h"\n',
     '#include "settings/sections/settings_main.h"\n#include "ui/effects/sand.h"\n#include "ui/widgets/buttons.h"\n'),
    (anchor, section + anchor),
    (calls, r"""	builder.addSectionButton({
		.title = tr::lng_settings_sandgram(),
		.targetSection = SandgramSection::Id(),
		.icon = { &st::menuIconPalette },
		.keywords = { u"sandgram"_q, u"sand"_q },
	});
""" + calls))

# Use the same track on hover. Keep the thumb distinct at both endpoints.
edit(S('info/info.style'),
    ('infoProfileToggle: Toggle(defaultToggle) {\n\tuntoggledFg: menuIconFg;',
     'infoProfileToggle: Toggle(defaultToggle) {\n\tuntoggledFg: sliderBgInactive;\n\tuntoggledBg: windowBg;\n\ttoggledBg: windowBg;\n\ttoggledFg: sliderBgActive;\n\tduration: 180;'),
    ('infoProfileToggleOver: Toggle(infoProfileToggle) {\n\tuntoggledFg: menuIconFgOver;',
     'infoProfileToggleOver: Toggle(infoProfileToggle) {\n\tuntoggledFg: sliderBgInactive;'))
edit(S('settings/settings.style'),
    ('settingsSlider: SettingsSlider(defaultSettingsSlider) {\n\tbarFg: windowBgOver;',
     'settingsSlider: SettingsSlider(defaultSettingsSlider) {\n\tbarFg: sliderBgInactive;'))
edit(os.path.join(root, 'lib_ui', 'ui', 'widgets', 'checkbox.cpp'),
    ('auto toggled = currentAnimationValue();\n\tauto fullWidth = _st->diameter + _st->width;',
     'const auto t = currentAnimationValue();\n\tconst auto toggled = t * t * (3. - 2. * t);\n\tauto fullWidth = _st->diameter + _st->width;'))

ui.apply(root, S, edit)
brand.apply(root, S, edit)
look.apply(root, S, edit)
fresh.apply(root, S, edit)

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
for name, scheme in theme.variants(colors).items():
    with open(os.path.join(themes, name + '.tdesktop-theme'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('// Sandgram\n' + ''.join(f'{k}: {v};\n' for k, v in scheme.items()))
more.apply(root, S, edit, colors)
tools.apply(root, S, edit)
eight.apply(root, S, edit)
nine.apply(root, S, edit)
ten.apply(root, S, edit)
eleven.apply(root, S, edit)
twelve.apply(S, edit)
thirteen.apply(root, S, edit)
fourteen.apply(root, S, edit)
archive.apply(root, S, edit)
fifteen.apply(root, S, edit)
sixteen.apply(root, S, edit)
rows.apply(root, S, edit)
retention.apply(root, S, edit)
print('Sandgram applied, colors:', len(used), 'of', len(colors))
